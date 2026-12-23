/*
===========================================================================
Launcher core: the update checker (lc_update.h). Spec: launcher-data-coop.md
§8, §10.7.

This file is part of VoyagerSP (GPLv2 or later, like the rest of the engine).
===========================================================================
*/

#include "lc_update.h"
#include "lc_settings.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#	define LC_PLATFORM_NAME	"Windows"
#	define LC_UPDATE_HOW	"Download the new version from its release page on GitHub, then run its installer, or replace the files you unzipped."
#else
#	define LC_PLATFORM_NAME	"Linux"
#	define LC_UPDATE_HOW	"Download the new version from its release page on GitHub, then replace this app with it."
#endif

/* ===================================================================== */
/* versions                                                              */

/* NSNumericSearch: digit runs compare as numbers, anything else by character code;
   a string that is a prefix of the other is the smaller */
int lc_version_compare( const char *a, const char *b )
{
	if ( !a )
		a = "";
	if ( !b )
		b = "";
	while ( *a && *b ) {
		if ( isdigit( (unsigned char)*a ) && isdigit( (unsigned char)*b ) ) {
			const char *ea = a, *eb = b;
			size_t la, lb;
			int c;

			while ( *a == '0' && isdigit( (unsigned char)a[1] ) )
				a++;
			while ( *b == '0' && isdigit( (unsigned char)b[1] ) )
				b++;
			ea = a;
			eb = b;
			while ( isdigit( (unsigned char)*ea ) )
				ea++;
			while ( isdigit( (unsigned char)*eb ) )
				eb++;
			la = (size_t)( ea - a );
			lb = (size_t)( eb - b );
			if ( la != lb )
				return la < lb ? -1 : 1;
			c = memcmp( a, b, la );
			if ( c )
				return c < 0 ? -1 : 1;
			a = ea;
			b = eb;
			continue;
		}
		if ( (unsigned char)*a != (unsigned char)*b )
			return (unsigned char)*a < (unsigned char)*b ? -1 : 1;
		a++;
		b++;
	}
	if ( *a )
		return 1;
	if ( *b )
		return -1;
	return 0;
}

int lc_version_is_newer( const char *v, const char *appVersion )
{
	return v && *v && appVersion && *appVersion && lc_version_compare( v, appVersion ) > 0;
}

int lc_update_due( long long lastCheck, long long now )
{
	long long d = now - lastCheck;
	return !( d >= 0 && d < 86400 );
}

/* ===================================================================== */
/* a small JSON scanner: an array of objects with tag_name, draft, prerelease, html_url,
   assets[].name */

typedef struct {
	const char *p, *end;
} json;

static void Ws( json *j )
{
	while ( j->p < j->end && ( *j->p == ' ' || *j->p == '\t' || *j->p == '\n' || *j->p == '\r' ) )
		j->p++;
}

/* a string at p (p on the opening quote) into out (truncated); advances; 0 on error */
static int Str( json *j, char *out, size_t size )
{
	size_t o = 0;

	if ( j->p >= j->end || *j->p != '"' )
		return 0;
	j->p++;
	while ( j->p < j->end && *j->p != '"' ) {
		unsigned char c = (unsigned char)*j->p++;

		if ( c == '\\' ) {
			if ( j->p >= j->end )
				return 0;
			c = (unsigned char)*j->p++;
			switch ( c ) {
			case 'n': c = '\n'; break;
			case 't': c = '\t'; break;
			case 'r': c = '\r'; break;
			case 'b': c = '\b'; break;
			case 'f': c = '\f'; break;
			case 'u': {
				unsigned cp = 0;
				int i;

				if ( j->end - j->p < 4 )
					return 0;
				for ( i = 0; i < 4; i++ ) {
					int h = j->p[i];
					cp <<= 4;
					cp |= (unsigned)( h >= '0' && h <= '9' ? h - '0' : ( h | 32 ) >= 'a' && ( h | 32 ) <= 'f' ? ( h | 32 ) - 'a' + 10 : 0 );
				}
				j->p += 4;
				if ( out && size ) {
					char enc[4];
					int n = 0, k;

					if ( cp < 0x80 )
						enc[n++] = (char)cp;
					else if ( cp < 0x800 ) {
						enc[n++] = (char)( 0xC0 | ( cp >> 6 ) );
						enc[n++] = (char)( 0x80 | ( cp & 0x3F ) );
					} else {
						enc[n++] = (char)( 0xE0 | ( cp >> 12 ) );
						enc[n++] = (char)( 0x80 | ( ( cp >> 6 ) & 0x3F ) );
						enc[n++] = (char)( 0x80 | ( cp & 0x3F ) );
					}
					for ( k = 0; k < n && o + 1 < size; k++ )
						out[o++] = enc[k];
				}
				continue;
			}
			default: break;		/* \" \\ \/ */
			}
		}
		if ( out && size && o + 1 < size )
			out[o++] = (char)c;
	}
	if ( j->p >= j->end )
		return 0;
	j->p++;
	if ( out && size )
		out[o] = 0;
	return 1;
}

static int Skip( json *j, int depth );

static int SkipContainer( json *j, int depth, char close )
{
	if ( depth > 64 )
		return 0;
	j->p++;
	Ws( j );
	if ( j->p < j->end && *j->p == close ) {
		j->p++;
		return 1;
	}
	for ( ;; ) {
		Ws( j );
		if ( close == '}' ) {
			if ( !Str( j, NULL, 0 ) )
				return 0;
			Ws( j );
			if ( j->p >= j->end || *j->p != ':' )
				return 0;
			j->p++;
		}
		if ( !Skip( j, depth + 1 ) )
			return 0;
		Ws( j );
		if ( j->p >= j->end )
			return 0;
		if ( *j->p == ',' ) {
			j->p++;
			continue;
		}
		if ( *j->p == close ) {
			j->p++;
			return 1;
		}
		return 0;
	}
}

/* skip one value */
static int Skip( json *j, int depth )
{
	Ws( j );
	if ( j->p >= j->end )
		return 0;
	if ( *j->p == '"' )
		return Str( j, NULL, 0 );
	if ( *j->p == '{' )
		return SkipContainer( j, depth, '}' );
	if ( *j->p == '[' )
		return SkipContainer( j, depth, ']' );
	if ( *j->p == '-' || isdigit( (unsigned char)*j->p ) || isalpha( (unsigned char)*j->p ) ) {
		while ( j->p < j->end && ( isalnum( (unsigned char)*j->p ) || *j->p == '-' || *j->p == '+' || *j->p == '.' ) )
			j->p++;
		return 1;
	}
	return 0;
}

typedef struct {
	char tag[128], url[512], asset[256];
	char assetUrl[512], assetDigest[80];
	long long assetSize;
	int draft, prerelease, haveTag;
	int assetRank;			/* index in the suffix list of asset; -1 none */
} release;

/* the index of the first suffix name ends with (case-insensitive), or -1 */
static int SuffixRank( const char *name, const char *const *suffixes )
{
	size_t n = strlen( name );
	int i;

	for ( i = 0; suffixes && suffixes[i]; i++ ) {
		size_t k = strlen( suffixes[i] );

		if ( n > k && !lc_stricmp( name + n - k, suffixes[i] ) )
			return i;
	}
	return -1;
}

/* an "assets" array at p: the best-ranked asset name into r; 0 on a syntax error */
static int Assets( json *j, release *r, const char *const *suffixes )
{
	j->p++;				/* [ */
	Ws( j );
	if ( j->p < j->end && *j->p == ']' ) {
		j->p++;
		return 1;
	}
	for ( ;; ) {
		Ws( j );
		if ( j->p >= j->end )
			return 0;
		if ( *j->p == '{' ) {
			j->p++;
			Ws( j );
			char name[256] = "", dl[512] = "", digest[80] = "";
			long long size = -1;
			int rank;

			if ( j->p < j->end && *j->p == '}' )
				j->p++;
			else for ( ;; ) {
				char key[64];

				Ws( j );
				if ( !Str( j, key, sizeof( key ) ) )
					return 0;
				Ws( j );
				if ( j->p >= j->end || *j->p != ':' )
					return 0;
				j->p++;
				Ws( j );
				if ( !strcmp( key, "name" ) && j->p < j->end && *j->p == '"' ) {
					if ( !Str( j, name, sizeof( name ) ) )
						return 0;
				} else if ( !strcmp( key, "browser_download_url" ) && j->p < j->end && *j->p == '"' ) {
					if ( !Str( j, dl, sizeof( dl ) ) )
						return 0;
				} else if ( !strcmp( key, "digest" ) && j->p < j->end && *j->p == '"' ) {
					if ( !Str( j, digest, sizeof( digest ) ) )
						return 0;
				} else if ( !strcmp( key, "size" ) && j->p < j->end && *j->p >= '0' && *j->p <= '9' ) {
					char num[24];
					size_t k = 0;

					while ( j->p < j->end && *j->p >= '0' && *j->p <= '9' && k + 1 < sizeof( num ) )
						num[k++] = *j->p++;
					num[k] = 0;
					size = strtoll( num, NULL, 10 );
				} else if ( !Skip( j, 2 ) )
					return 0;
				Ws( j );
				if ( j->p >= j->end )
					return 0;
				if ( *j->p == ',' ) {
					j->p++;
					continue;
				}
				if ( *j->p == '}' ) {
					j->p++;
					break;
				}
				return 0;
			}
			rank = name[0] ? SuffixRank( name, suffixes ) : -1;
			if ( rank >= 0 && ( r->assetRank < 0 || rank < r->assetRank ) ) {
				r->assetRank = rank;
				lc_strlcpy( r->asset, name, sizeof( r->asset ) );
				lc_strlcpy( r->assetUrl, dl, sizeof( r->assetUrl ) );
				lc_strlcpy( r->assetDigest, digest, sizeof( r->assetDigest ) );
				r->assetSize = size;
			}
		} else if ( !Skip( j, 2 ) )
			return 0;
		Ws( j );
		if ( j->p >= j->end )
			return 0;
		if ( *j->p == ',' ) {
			j->p++;
			continue;
		}
		if ( *j->p == ']' ) {
			j->p++;
			return 1;
		}
		return 0;
	}
}

/* an object at p; fills r; 0 on a syntax error */
static int Release( json *j, release *r, const char *const *suffixes )
{
	memset( r, 0, sizeof( *r ) );
	r->assetRank = -1;
	j->p++;				/* { */
	Ws( j );
	if ( j->p < j->end && *j->p == '}' ) {
		j->p++;
		return 1;
	}
	for ( ;; ) {
		char key[64];

		Ws( j );
		if ( !Str( j, key, sizeof( key ) ) )
			return 0;
		Ws( j );
		if ( j->p >= j->end || *j->p != ':' )
			return 0;
		j->p++;
		Ws( j );
		if ( j->p >= j->end )
			return 0;
		if ( !strcmp( key, "tag_name" ) && *j->p == '"' ) {
			if ( !Str( j, r->tag, sizeof( r->tag ) ) )
				return 0;
			r->haveTag = 1;
		} else if ( !strcmp( key, "html_url" ) && *j->p == '"' ) {
			if ( !Str( j, r->url, sizeof( r->url ) ) )
				return 0;
		} else if ( !strcmp( key, "assets" ) && *j->p == '[' ) {
			if ( !Assets( j, r, suffixes ) )
				return 0;
		} else if ( ( !strcmp( key, "draft" ) || !strcmp( key, "prerelease" ) ) && ( *j->p == 't' || *j->p == 'f' ) ) {
			int v = *j->p == 't';

			if ( !Skip( j, 0 ) )
				return 0;
			if ( !strcmp( key, "draft" ) )
				r->draft = v;
			else
				r->prerelease = v;
		} else if ( !Skip( j, 1 ) )
			return 0;
		Ws( j );
		if ( j->p >= j->end )
			return 0;
		if ( *j->p == ',' ) {
			j->p++;
			continue;
		}
		if ( *j->p == '}' ) {
			j->p++;
			return 1;
		}
		return 0;
	}
}

/* the prefix of tag among prefixes (with a version after it), or NULL */
static const char *TagPrefix( const char *tag, const char *const *prefixes )
{
	int i;

	for ( i = 0; prefixes && prefixes[i]; i++ ) {
		size_t n = strlen( prefixes[i] );

		if ( !strncmp( tag, prefixes[i], n ) && tag[n] )
			return prefixes[i];
	}
	return NULL;
}

int lc_update_parse( const char *text, size_t len, const char *const *tagPrefixes,
	const char *const *assetSuffixes, const char *repo,
	char *version, size_t vSize, char *url, size_t uSize, char *asset, size_t aSize )
{
	return lc_update_parse_asset( text, len, tagPrefixes, assetSuffixes, repo, version, vSize,
		url, uSize, asset, aSize, NULL );
}

/* "sha256:<64 hex>" -> the lowercase hex, or "" */
static void Sha256FromDigest( const char *digest, char *out, size_t size )
{
	size_t i;

	if ( size )
		out[0] = 0;
	if ( size < 65 || lc_strnicmp( digest, "sha256:", 7 ) || strlen( digest + 7 ) != 64 )
		return;
	for ( i = 0; i < 64; i++ ) {
		int ch = tolower( (unsigned char)digest[7 + i] );

		if ( !isxdigit( ch ) ) {
			out[0] = 0;
			return;
		}
		out[i] = (char)ch;
	}
	out[64] = 0;
}

int lc_update_parse_asset( const char *text, size_t len, const char *const *tagPrefixes,
	const char *const *assetSuffixes, const char *repo,
	char *version, size_t vSize, char *url, size_t uSize, char *asset, size_t aSize, lc_update_asset *info )
{
	json j;
	char best[128] = "", bestUrl[512] = "", bestAsset[256] = "", releases[256];
	release bestRel;
	int found = 0;

	j.p = text;
	j.end = text + len;
	lc_snprintf( releases, sizeof( releases ), "https://github.com/%s/releases", repo );
	if ( version && vSize )
		version[0] = 0;
	if ( url && uSize )
		lc_strlcpy( url, releases, uSize );
	if ( asset && aSize )
		asset[0] = 0;
	if ( info )
		memset( info, 0, sizeof( *info ) );
	memset( &bestRel, 0, sizeof( bestRel ) );
	Ws( &j );
	if ( j.p >= j.end || *j.p != '[' )
		return -1;
	j.p++;
	Ws( &j );
	if ( j.p < j.end && *j.p == ']' )
		return 0;
	for ( ;; ) {
		Ws( &j );
		if ( j.p >= j.end )
			return -1;
		if ( *j.p == '{' ) {
			release r;
			const char *prefix;

			if ( !Release( &j, &r, assetSuffixes ) )
				return -1;
			if ( r.haveTag && !r.draft && !r.prerelease && ( prefix = TagPrefix( r.tag, tagPrefixes ) ) != NULL
				&& ( !assetSuffixes || r.assetRank >= 0 ) ) {
				const char *v = r.tag + strlen( prefix );

				if ( !found || lc_version_compare( v, best ) > 0 ) {
					lc_strlcpy( best, v, sizeof( best ) );
					lc_strlcpy( bestUrl, r.url[0] ? r.url : releases, sizeof( bestUrl ) );
					lc_strlcpy( bestAsset, r.asset, sizeof( bestAsset ) );
					bestRel = r;
					found = 1;
				}
			}
		} else if ( !Skip( &j, 1 ) )
			return -1;
		Ws( &j );
		if ( j.p >= j.end )
			return -1;
		if ( *j.p == ',' ) {
			j.p++;
			continue;
		}
		if ( *j.p == ']' )
			break;
		return -1;
	}
	if ( !found )
		return 0;
	if ( version && vSize )
		lc_strlcpy( version, best, vSize );
	if ( url && uSize )
		lc_strlcpy( url, bestUrl, uSize );
	if ( asset && aSize )
		lc_strlcpy( asset, bestAsset, aSize );
	if ( info ) {
		lc_strlcpy( info->name, bestRel.asset, sizeof( info->name ) );
		lc_strlcpy( info->url, bestRel.assetUrl, sizeof( info->url ) );
		Sha256FromDigest( bestRel.assetDigest, info->sha256, sizeof( info->sha256 ) );
		info->size = bestRel.assetSize;
	}
	return 1;
}

/* ===================================================================== */
/* fetch                                                                 */

static void Fail( lc_update_result *out, const char *problem )
{
	char p[256];
	size_t n;

	lc_strlcpy( p, problem, sizeof( p ) );
	n = strlen( p );
	if ( n && p[n - 1] != '.' && p[n - 1] != '!' && p[n - 1] != '?' )
		lc_strlcat( p, ".", sizeof( p ) );
	out->ok = 0;
	out->version[0] = 0;
	lc_strlcpy( out->problem, p, sizeof( out->problem ) );
	lc_log( "Updates: couldn't check (%s)", out->problem );
}

int lc_sha256_file( const char *path, char hex[65], long long *size );

/* VOYAGERSP_TEST_UPDATE_ASSET=<local file>: the test release's download is that file */
static void TestAsset( lc_update_result *out )
{
	const char *path = lc_env( "VOYAGERSP_TEST_UPDATE_ASSET" );
	const char *base;

	out->asset.size = -1;
	if ( !path )
		return;
	base = strrchr( path, '/' );
	lc_strlcpy( out->asset.name, base ? base + 1 : path, sizeof( out->asset.name ) );
	if ( lc_env( "VOYAGERSP_TEST_UPDATE_ASSET_URL" ) )		/* the same file served over HTTP */
		lc_strlcpy( out->asset.url, lc_env( "VOYAGERSP_TEST_UPDATE_ASSET_URL" ), sizeof( out->asset.url ) );
	else
		lc_snprintf( out->asset.url, sizeof( out->asset.url ), "file://%s", path );
	if ( !lc_sha256_file( path, out->asset.sha256, &out->asset.size ) )
		out->asset.size = -1;
	if ( lc_env( "VOYAGERSP_TEST_UPDATE_BADSUM" ) )
		out->asset.sha256[0] = out->asset.sha256[0] == '0' ? '1' : '0';
	if ( lc_env( "VOYAGERSP_TEST_UPDATE_NOSUM" ) )
		out->asset.sha256[0] = 0;			/* a release whose JSON has no digest */
}

void lc_update_fetch( const char *appVersion, lc_update_result *out )
{
	const char *test = lc_env( "VOYAGERSP_TEST_UPDATE" );
	char url[256], ua[128], err[256], *body = NULL;
	const char *headers[3];
	size_t len = 0;
	long status = 0;
	int r;

	memset( out, 0, sizeof( *out ) );
	if ( test ) {
		out->ok = 1;
		if ( !lc_stricmp( test, "none" ) ) {
			lc_snprintf( out->url, sizeof( out->url ), "https://github.com/%s/releases", LC_GITHUB_REPO );
		} else {
			lc_strlcpy( out->version, test, sizeof( out->version ) );
			lc_snprintf( out->url, sizeof( out->url ), "https://github.com/%s/releases/tag/%s%s",
				LC_GITHUB_REPO, LC_UPDATE_TAG_PREFIX, test );
			TestAsset( out );
		}
		return;
	}
	lc_snprintf( url, sizeof( url ), "https://api.github.com/repos/%s/releases?per_page=100", LC_GITHUB_REPO );
	lc_snprintf( ua, sizeof( ua ), "User-Agent: EliteForce-Marino/%s", appVersion ? appVersion : "" );
	headers[0] = "Accept: application/vnd.github+json";
	headers[1] = ua;
	headers[2] = NULL;
	err[0] = 0;
	r = lc_http_get( url, headers, 15, &body, &len, &status, err, sizeof( err ) );
	if ( r == LC_HTTP_UNAVAILABLE ) {
		Fail( out, "This computer can't make secure connections (libcurl isn't available)" );
	} else if ( r != LC_HTTP_OK ) {
		Fail( out, err[0] ? err : "GitHub couldn't be reached" );
	} else if ( status != 200 ) {
		char p[64];

		lc_snprintf( p, sizeof( p ), "GitHub answered %ld.", status );
		Fail( out, p );
	} else {
		static const char *const prefixes[] = { LC_UPDATE_TAG_PREFIX, LC_UPDATE_LEGACY_TAG_PREFIX, NULL };
		static const char *const suffixes[] = { LC_UPDATE_ASSET_SUFFIXES, NULL };
		char version[64], asset[256];
		int n = lc_update_parse_asset( body ? body : "", len, prefixes, suffixes, LC_GITHUB_REPO,
			version, sizeof( version ), out->url, sizeof( out->url ), asset, sizeof( asset ), &out->asset );

		if ( n < 0 )
			Fail( out, "GitHub's answer wasn't a list of releases" );
		else {
			out->ok = 1;
			if ( n > 0 ) {
				lc_strlcpy( out->version, version, sizeof( out->version ) );
				lc_log( "Updates: release %s has %s", version, asset );
			}
		}
	}
	free( body );
}

/* ===================================================================== */
/* state                                                                 */

int lc_update_auto_state( lc_store *s, char *storedVersion, size_t vSize, char *storedUrl, size_t uSize )
{
	const char *v, *u;
	long long last;

	if ( storedVersion && vSize )
		storedVersion[0] = 0;
	if ( storedUrl && uSize )
		storedUrl[0] = 0;
	if ( !lc_store_get_bool( s, LC_KEY_CHECK_UPDATES, 1 ) )
		return 0;
	v = lc_store_get( s, LC_KEY_UPDATE_VERSION );
	u = lc_store_get( s, LC_KEY_UPDATE_URL );
	if ( v && *v ) {
		if ( storedVersion )
			lc_strlcpy( storedVersion, v, vSize );
		if ( storedUrl )
			lc_strlcpy( storedUrl, u ? u : "", uSize );
	}
	if ( lc_env( "VOYAGERSP_TEST_UPDATE" ) )
		return 1;				/* bypasses the throttle */
	if ( !lc_store_has( s, LC_KEY_UPDATE_LAST ) )
		return 1;
	last = lc_store_get_int64( s, LC_KEY_UPDATE_LAST, 0 );
	return lc_update_due( last, lc_time( ) );
}

void lc_update_save( lc_store *s, const lc_update_result *r, const char *appVersion )
{
	if ( !r->ok )
		return;
	lc_log( "Updates: latest release %s, this is %s", r->version[0] ? r->version : "(none)", appVersion ? appVersion : "" );
	if ( lc_env( "VOYAGERSP_TEST_UPDATE" ) )
		return;					/* nothing is saved under the test hook */
	lc_store_set_int64( s, LC_KEY_UPDATE_LAST, lc_time( ) );
	if ( r->version[0] ) {
		lc_store_set( s, LC_KEY_UPDATE_VERSION, r->version );
		lc_store_set( s, LC_KEY_UPDATE_URL, r->url );
	} else {
		lc_store_remove( s, LC_KEY_UPDATE_VERSION );
		lc_store_remove( s, LC_KEY_UPDATE_URL );
	}
	lc_store_save( s );
}

void lc_update_alert_texts( const lc_update_result *r, const char *appVersion,
	char *message, size_t mSize, char *info, size_t iSize, int *newer )
{
	if ( newer )
		*newer = 0;
	if ( !r->ok ) {
		lc_strlcpy( message, "Couldn't check for updates.", mSize );
		lc_snprintf( info, iSize, "%s Check your internet connection and try again.", r->problem );
	} else if ( lc_version_is_newer( r->version, appVersion ) ) {
		lc_snprintf( message, mSize, "Elite Force for " LC_PLATFORM_NAME " %s is available.", r->version );
		lc_snprintf( info, iSize, "You have version %s. " LC_UPDATE_HOW " Your settings and saves are kept.", appVersion );
		if ( newer )
			*newer = 1;
	} else {
		lc_strlcpy( message, "You're up to date.", mSize );
		lc_snprintf( info, iSize, "Elite Force for " LC_PLATFORM_NAME " %s is the newest version.", appVersion ? appVersion : "" );
	}
}

/* ===================================================================== */
/* Update Now (Linux AppImage): download, check, replace                 */

typedef struct {
	unsigned int h[8];
	unsigned char buf[64];
	unsigned long long len;
	size_t n;
} sha256_t;

static const unsigned int K256[64] = {
	0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
	0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
	0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
	0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
	0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
	0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
	0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
	0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };

#define ROR32( x, n ) ( ( (x) >> (n) ) | ( (x) << ( 32 - (n) ) ) )

static void Sha256Block( sha256_t *s, const unsigned char *p )
{
	unsigned int w[64], a, b, c, d, e, f, g, h, t1, t2;
	int i;

	for ( i = 0; i < 16; i++ )
		w[i] = (unsigned int)p[i * 4] << 24 | (unsigned int)p[i * 4 + 1] << 16 | (unsigned int)p[i * 4 + 2] << 8 | p[i * 4 + 3];
	for ( ; i < 64; i++ ) {
		unsigned int s0 = ROR32( w[i - 15], 7 ) ^ ROR32( w[i - 15], 18 ) ^ ( w[i - 15] >> 3 );
		unsigned int s1 = ROR32( w[i - 2], 17 ) ^ ROR32( w[i - 2], 19 ) ^ ( w[i - 2] >> 10 );
		w[i] = w[i - 16] + s0 + w[i - 7] + s1;
	}
	a = s->h[0]; b = s->h[1]; c = s->h[2]; d = s->h[3];
	e = s->h[4]; f = s->h[5]; g = s->h[6]; h = s->h[7];
	for ( i = 0; i < 64; i++ ) {
		t1 = h + ( ROR32( e, 6 ) ^ ROR32( e, 11 ) ^ ROR32( e, 25 ) ) + ( ( e & f ) ^ ( ~e & g ) ) + K256[i] + w[i];
		t2 = ( ROR32( a, 2 ) ^ ROR32( a, 13 ) ^ ROR32( a, 22 ) ) + ( ( a & b ) ^ ( a & c ) ^ ( b & c ) );
		h = g; g = f; f = e; e = d + t1;
		d = c; c = b; b = a; a = t1 + t2;
	}
	s->h[0] += a; s->h[1] += b; s->h[2] += c; s->h[3] += d;
	s->h[4] += e; s->h[5] += f; s->h[6] += g; s->h[7] += h;
}

static void Sha256Init( sha256_t *s )
{
	static const unsigned int h0[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
		0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
	memcpy( s->h, h0, sizeof( h0 ) );
	s->len = 0;
	s->n = 0;
}

static void Sha256Update( sha256_t *s, const unsigned char *p, size_t n )
{
	s->len += n;
	while ( n ) {
		size_t k = 64 - s->n;

		if ( k > n )
			k = n;
		memcpy( s->buf + s->n, p, k );
		s->n += k;
		p += k;
		n -= k;
		if ( s->n == 64 ) {
			Sha256Block( s, s->buf );
			s->n = 0;
		}
	}
}

static void Sha256Hex( sha256_t *s, char hex[65] )
{
	static const char digits[] = "0123456789abcdef";
	unsigned long long bits = s->len * 8;
	unsigned char pad = 0x80, len[8];
	int i;

	Sha256Update( s, &pad, 1 );
	pad = 0;
	while ( s->n != 56 )
		Sha256Update( s, &pad, 1 );
	for ( i = 0; i < 8; i++ )
		len[i] = (unsigned char)( bits >> ( 56 - 8 * i ) );
	Sha256Update( s, len, 8 );
	for ( i = 0; i < 32; i++ ) {
		unsigned char byte = (unsigned char)( s->h[i / 4] >> ( 24 - 8 * ( i % 4 ) ) );

		hex[i * 2] = digits[byte >> 4];
		hex[i * 2 + 1] = digits[byte & 15];
	}
	hex[64] = 0;
}

int lc_sha256_file( const char *path, char hex[65], long long *size )
{
	unsigned char buf[65536];
	sha256_t s;
	size_t n;
	FILE *f = lc_fopen( path, "rb" );

	hex[0] = 0;
	if ( size )
		*size = 0;
	if ( !f )
		return 0;
	Sha256Init( &s );
	while ( ( n = fread( buf, 1, sizeof( buf ), f ) ) > 0 ) {
		Sha256Update( &s, buf, n );
		if ( size )
			*size += (long long)n;
	}
	if ( ferror( f ) ) {
		fclose( f );
		return 0;
	}
	fclose( f );
	Sha256Hex( &s, hex );
	return 1;
}

#ifdef EF_APP_VERSION
#define LC_UA_VERSION EF_APP_VERSION
#else
#define LC_UA_VERSION ""
#endif

#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#endif

int lc_update_self_target( char *path, size_t size )
{
#if defined( _WIN32 ) || defined( __APPLE__ )
	(void)path;
	(void)size;
	return 0;
#else
	const char *a = lc_env( "APPIMAGE" );
	char dir[LC_MAX_PATH], *slash;
	struct stat st;

	if ( size )
		path[0] = 0;
	if ( !a || a[0] != '/' || strlen( a ) + 8 >= size || stat( a, &st ) != 0 || !S_ISREG( st.st_mode ) )
		return 0;
	lc_strlcpy( dir, a, sizeof( dir ) );
	slash = strrchr( dir, '/' );
	if ( !slash )
		return 0;
	if ( slash == dir )
		slash[1] = 0;
	else
		*slash = 0;
	if ( access( dir, W_OK ) != 0 || access( a, W_OK ) != 0 )
		return 0;
	lc_strlcpy( path, a, size );
	return 1;
#endif
}

/* 64 lowercase hex digits: what Sha256FromDigest gives for a usable "sha256:..." digest */
static int ValidSha256( const char *hex )
{
	int i;

	for ( i = 0; i < 64; i++ )
		if ( !( ( hex[i] >= '0' && hex[i] <= '9' ) || ( hex[i] >= 'a' && hex[i] <= 'f' ) ) )
			return 0;
	return hex[64] == 0;
}

/* Update Now is offered only for a download it can verify: GitHub's SHA-256 digest is required
   (no digest, no install; the release page's Download button is the way then) */
int lc_update_can_install( const lc_update_result *r )
{
	char prefix[256];
	size_t n;

	if ( !r || !r->ok || !r->version[0] || !r->asset.url[0] || r->asset.size <= 0 )
		return 0;
	if ( !ValidSha256( r->asset.sha256 ) )
		return 0;
	n = strlen( r->asset.name );
	if ( n < 9 || lc_stricmp( r->asset.name + n - 9, ".AppImage" ) )
		return 0;
	if ( lc_test_env( "VOYAGERSP_TEST_UPDATE_ASSET" ) && ( !strncmp( r->asset.url, "file://", 7 )
		|| !strncmp( r->asset.url, "http://127.0.0.1:", 17 ) ) )
		return 1;
	lc_snprintf( prefix, sizeof( prefix ), "https://github.com/%s/releases/download/", LC_GITHUB_REPO );
	return !strncmp( r->asset.url, prefix, strlen( prefix ) );
}

int lc_update_install( const lc_update_result *r, const char *target,
	lc_http_progress_fn progress, void *user, char *err, size_t errSize )
{
#if defined( _WIN32 ) || defined( __APPLE__ )
	(void)r;
	(void)target;
	(void)progress;
	(void)user;
	lc_snprintf( err, errSize, "Updating in place works for the Linux AppImage only" );
	return 0;
#else
	char part[LC_MAX_PATH], hex[65], ua[128], e[256] = "";
	const char *headers[2];
	unsigned char head[11];
	long long got = 0;
	long status = 0;
	struct stat st;
	FILE *f;
	int rc;

	/* fail closed: never replace the AppImage with a download that can't be checked */
	if ( r && r->ok && r->asset.url[0] && !ValidSha256( r->asset.sha256 ) ) {
		lc_snprintf( err, errSize, "GitHub gave no checksum for this download, so it can't be checked. Nothing was changed" );
		lc_log( "Updates: %s", err );
		return 0;
	}
	if ( !lc_update_can_install( r ) ) {
		lc_snprintf( err, errSize, "This release has no AppImage to install" );
		return 0;
	}
	lc_snprintf( part, sizeof( part ), "%s.part", target );
	remove( part );
	lc_snprintf( ua, sizeof( ua ), "User-Agent: EliteForce-Marino/%s", LC_UA_VERSION );
	headers[0] = ua;
	headers[1] = NULL;
	lc_log( "Updates: downloading %s to %s", r->asset.url, part );
	rc = lc_http_download( r->asset.url, headers, part, 30, progress, user, &status, e, sizeof( e ) );
	if ( rc == LC_HTTP_CANCELLED ) {
		remove( part );
		lc_log( "Updates: download cancelled" );
		return -1;
	}
	if ( rc != LC_HTTP_OK ) {
		remove( part );
		lc_snprintf( err, errSize, "The download failed: %s", e[0] ? e : "unknown error" );
		lc_log( "Updates: %s", err );
		return 0;
	}
	if ( !lc_sha256_file( part, hex, &got ) || got != r->asset.size || strcmp( hex, r->asset.sha256 ) ) {
		remove( part );
		lc_snprintf( err, errSize, "The download didn't match the release (%lld of %lld bytes%s). Nothing was changed",
			got, r->asset.size, got == r->asset.size ? ", checksum differs" : "" );
		lc_log( "Updates: %s", err );
		return 0;
	}
	/* an AppImage (type 2) is an ELF with "AI\2" at byte 8 */
	f = lc_fopen( part, "rb" );
	if ( !f || fread( head, 1, sizeof( head ), f ) != sizeof( head ) || memcmp( head, "\177ELF", 4 )
		|| memcmp( head + 8, "AI\002", 3 ) ) {
		if ( f )
			fclose( f );
		remove( part );
		lc_snprintf( err, errSize, "The download isn't an AppImage. Nothing was changed" );
		lc_log( "Updates: %s", err );
		return 0;
	}
	fclose( f );
	if ( stat( target, &st ) != 0 )
		st.st_mode = 0755;
	if ( chmod( part, ( st.st_mode & 07777 ) | 0755 ) != 0 || rename( part, target ) != 0 ) {
		lc_snprintf( err, errSize, "Couldn't replace %s (%s). Nothing was changed", target, strerror( errno ) );
		remove( part );
		lc_log( "Updates: %s", err );
		return 0;
	}
	lc_log( "Updates: installed %s (%s, %lld bytes, sha256 checked)", r->version, r->asset.name, got );
	return 1;
#endif
}
