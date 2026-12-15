/* version compare, release JSON parsing, the daily throttle, stored state, alert texts */
#include "lc_update.h"
#include "lc_settings.h"
#include "lc_test.h"
#include "lc_test_util.h"
#include <stdlib.h>

#ifdef _WIN32
#	define P	"Windows"
#	define TAG	"windows-v"		/* LC_UPDATE_LEGACY_TAG_PREFIX */
#	define MINE	"-setup.exe"			/* the preferred download (asset name tail) */
#	define MINE2	"-windows-x64.zip"
#	define OTHER	"-x86_64.AppImage"
#	define BEST	MINE					/* of 1.5.0's MINE2 then MINE: the earlier suffix */
#else
#	define P	"Linux"
#	define TAG	"linux-v"
#	define MINE	"-x86_64.AppImage"
#	define MINE2	"-x86_64.appimage"		/* names match case-insensitively */
#	define OTHER	"-windows-x64.zip"
#	define BEST	MINE2					/* the same suffix: the first listed */
#endif

static const char *const prefixes[] = { LC_UPDATE_TAG_PREFIX, LC_UPDATE_LEGACY_TAG_PREFIX, NULL };
static const char *const suffixes[] = { LC_UPDATE_ASSET_SUFFIXES, NULL };
static const char *const macOnly[] = { "macos-v", NULL };

static const char *sample =
	"[\n"
	"  {\"url\": \"https://api.github.com/repos/x/y/releases/1\", \"tag_name\": \"macos-v1.3.0\", \"draft\": false, \"prerelease\": false,\n"
	"   \"html_url\": \"https://github.com/x/y/releases/tag/macos-v1.3.0\", \"assets\": [{\"name\": \"a.zip\", \"download_count\": 12, \"uploader\": {\"login\": \"m\", \"site_admin\": false}}]},\n"
	"  {\"tag_name\": \"" TAG "1.4.0\", \"draft\": false, \"prerelease\": false, \"html_url\": \"https://github.com/x/y/releases/tag/" TAG "1.4.0\",\n"
	"   \"body\": \"Notes with \\\"quotes\\\", a \\\\ backslash, \\u00e9 and a } brace\", \"author\": {\"id\": 5, \"type\": \"User\"}},\n"
	"  {\"tag_name\": \"" TAG "1.10.0\", \"draft\": false, \"prerelease\": false, \"html_url\": \"https://github.com/x/y/releases/tag/" TAG "1.10.0\", \"id\": 9.5e3},\n"
	"  {\"tag_name\": \"" TAG "1.9.9\", \"draft\": false, \"prerelease\": false, \"html_url\": \"https://github.com/x/y/releases/tag/" TAG "1.9.9\"},\n"
	"  {\"tag_name\": \"" TAG "2.0.0\", \"draft\": false, \"prerelease\": true, \"html_url\": \"https://github.com/x/y/releases/tag/" TAG "2.0.0\"},\n"
	"  {\"tag_name\": \"" TAG "3.0.0\", \"draft\": true, \"prerelease\": false, \"html_url\": \"https://github.com/x/y/releases/tag/" TAG "3.0.0\"},\n"
	"  {\"tag_name\": null, \"draft\": false, \"prerelease\": false},\n"
	"  {\"tag_name\": \"v1.99\", \"draft\": false, \"prerelease\": false, \"html_url\": \"https://example.com/v\"}\n"
	"]";

static const char *legacyPrefix[] = { TAG, NULL };

static void TestCompare( void )
{
	CHECK( lc_version_compare( "1.2", "1.10" ) < 0 );			/* numeric, not lexicographic */
	CHECK( lc_version_compare( "1.10", "1.9.9" ) > 0 );
	CHECK( lc_version_compare( "1.3", "1.3.0" ) < 0 );			/* a prefix is smaller */
	CHECK( lc_version_compare( "1.3.0", "1.3" ) > 0 );
	CHECK( lc_version_compare( "1.3.0", "1.3.0" ) == 0 );
	CHECK( lc_version_compare( "", "" ) == 0 );
	CHECK( lc_version_compare( "", "1" ) < 0 );
	CHECK( lc_version_compare( "007", "7" ) == 0 );
	CHECK( lc_version_compare( "1.4.0-beta", "1.4.0" ) > 0 );
	CHECK( lc_version_compare( "1a", "1b" ) < 0 );
	CHECK( lc_version_compare( "2", "10" ) < 0 );
	CHECK( lc_version_compare( "99999999999999999999", "100000000000000000000" ) < 0 );

	CHECK( lc_version_is_newer( "1.4.0", "1.3.0" ) );
	CHECK( !lc_version_is_newer( "1.3.0", "1.3.0" ) );
	CHECK( !lc_version_is_newer( "1.2.0", "1.3.0" ) );
	CHECK( !lc_version_is_newer( "", "1.3.0" ) );
	CHECK( !lc_version_is_newer( "1.4", "" ) );
	CHECK( !lc_version_is_newer( NULL, "1.3.0" ) );
}

static void TestParse( void )
{
	char v[64], u[512], a[256];

	CHECK( lc_update_parse( sample, strlen( sample ), legacyPrefix, NULL, "x/y", v, sizeof( v ), u, sizeof( u ), a, sizeof( a ) ) == 1 );
	CHECK_STR( v, "1.10.0" );
	CHECK_STR( u, "https://github.com/x/y/releases/tag/" TAG "1.10.0" );

	CHECK( lc_update_parse( sample, strlen( sample ), macOnly, NULL, "x/y", v, sizeof( v ), u, sizeof( u ), a, sizeof( a ) ) == 1 );
	CHECK_STR( v, "1.3.0" );

	/* no release with that prefix: none, and the releases page */
	{
		static const char *nope[] = { "nope-v", NULL };
		CHECK( lc_update_parse( sample, strlen( sample ), nope, NULL, "x/y", v, sizeof( v ), u, sizeof( u ), a, sizeof( a ) ) == 0 );
	}
	CHECK_STR( v, "" );
	CHECK_STR( u, "https://github.com/x/y/releases" );
	CHECK( lc_update_parse( "[]", 2, legacyPrefix, NULL, "x/y", v, sizeof( v ), u, sizeof( u ), a, sizeof( a ) ) == 0 );
	CHECK_STR( u, "https://github.com/x/y/releases" );
	CHECK( lc_update_parse( " [ ] ", 5, legacyPrefix, NULL, "x/y", v, sizeof( v ), u, sizeof( u ), a, sizeof( a ) ) == 0 );

	/* not an array, or damaged */
	CHECK( lc_update_parse( "{\"message\": \"Not Found\"}", 24, legacyPrefix, NULL, "x/y", v, sizeof( v ), u, sizeof( u ), a, sizeof( a ) ) == -1 );
	CHECK( lc_update_parse( "", 0, legacyPrefix, NULL, "x/y", v, sizeof( v ), u, sizeof( u ), a, sizeof( a ) ) == -1 );
	{
		const char *bad = "[{\"tag_name\": \"" TAG "1.0\"";
		CHECK( lc_update_parse( bad, strlen( bad ), legacyPrefix, NULL, "x/y", v, sizeof( v ), u, sizeof( u ), a, sizeof( a ) ) == -1 );
	}

	/* a missing html_url falls back to the releases page */
	{
		const char *j = "[{\"tag_name\":\"" TAG "2.5\",\"draft\":false,\"prerelease\":false}]";
		CHECK( lc_update_parse( j, strlen( j ), legacyPrefix, NULL, "x/y", v, sizeof( v ), u, sizeof( u ), a, sizeof( a ) ) == 1 );
		CHECK_STR( v, "2.5" );
		CHECK_STR( u, "https://github.com/x/y/releases" );
	}
	/* the first of equal versions wins */
	{
		const char *j = "[{\"tag_name\":\"" TAG "2.5\",\"html_url\":\"A\"},{\"tag_name\":\"" TAG "2.5\",\"html_url\":\"B\"}]";
		lc_update_parse( j, strlen( j ), legacyPrefix, NULL, "x/y", v, sizeof( v ), u, sizeof( u ), a, sizeof( a ) );
		CHECK_STR( u, "A" );
	}
}

/* one release per version, tagged macos-v, with every platform's downloads */
static void TestCombined( void )
{
	char v[64], u[512], a[256];
	const char *j =
		"[{\"tag_name\": \"macos-v1.6.0\", \"draft\": false, \"prerelease\": false, \"html_url\": \"https://github.com/x/y/releases/tag/macos-v1.6.0\",\n"
		"  \"assets\": [{\"name\": \"EliteForce-MacOS-Marino-1.6.0-arm64.dmg\"}, {\"name\": \"EliteForce-Marino-1.6.0" OTHER "\"}]},\n"
		" {\"tag_name\": \"macos-v1.5.1\", \"draft\": true, \"prerelease\": false, \"assets\": [{\"name\": \"EliteForce-Marino-1.5.1" MINE "\"}]},\n"
		" {\"tag_name\": \"macos-v1.5.0\", \"draft\": false, \"prerelease\": false, \"html_url\": \"https://github.com/x/y/releases/tag/macos-v1.5.0\",\n"
		"  \"assets\": [{\"url\": \"https://api.github.com/a/1\", \"name\": \"EliteForce-MacOS-Marino-1.5.0-arm64.zip\", \"uploader\": {\"login\": \"m\"}, \"size\": 5},\n"
		"             {\"name\": \"EliteForce-Marino-1.5.0" MINE2 "\", \"label\": null},\n"
		"             {\"name\": \"EliteForce-Marino-1.5.0" MINE "\", \"browser_download_url\": \"https://github.com/x/y/releases/download/macos-v1.5.0/f\"},\n"
		"             {\"name\": \"EliteForce-Marino-1.5.0" OTHER "\"}]},\n"
		" {\"tag_name\": \"" TAG "1.4.0\", \"draft\": false, \"prerelease\": false, \"html_url\": \"https://github.com/x/y/releases/tag/" TAG "1.4.0\",\n"
		"  \"assets\": [{\"name\": \"EliteForce-Marino-1.4.0" MINE "\"}]},\n"
		" {\"tag_name\": \"macos-v1.3.0\", \"draft\": false, \"prerelease\": false, \"assets\": [{\"name\": \"EliteForce-MacOS-Marino-1.3.0-arm64.dmg\"}]}]";

	/* 1.6.0 has no download for this platform and 1.5.1 is a draft: 1.5.0 */
	CHECK( lc_update_parse( j, strlen( j ), prefixes, suffixes, "x/y", v, sizeof( v ), u, sizeof( u ), a, sizeof( a ) ) == 1 );
	CHECK_STR( v, "1.5.0" );
	CHECK_STR( u, "https://github.com/x/y/releases/tag/macos-v1.5.0" );
	CHECK_STR( a, "EliteForce-Marino-1.5.0" BEST );

	/* only the old per-platform release has this platform's download */
	{
		const char *k =
			"[{\"tag_name\": \"macos-v1.4.0\", \"assets\": [{\"name\": \"EliteForce-MacOS-Marino-1.4.0-arm64.dmg\"}]},\n"
			" {\"tag_name\": \"" TAG "1.4.0\", \"html_url\": \"L\", \"assets\": [{\"name\": \"EliteForce-Marino-1.4.0" MINE2 "\"}]}]";

		CHECK( lc_update_parse( k, strlen( k ), prefixes, suffixes, "x/y", v, sizeof( v ), u, sizeof( u ), a, sizeof( a ) ) == 1 );
		CHECK_STR( v, "1.4.0" );
		CHECK_STR( u, "L" );
		CHECK_STR( a, "EliteForce-Marino-1.4.0" MINE2 );
	}
	/* a Mac-only release, no assets, empty assets, a near-miss name: none */
	{
		const char *k =
			"[{\"tag_name\": \"macos-v1.3.0\", \"assets\": [{\"name\": \"EliteForce-MacOS-Marino-1.3.0-arm64.dmg\"}, {}]},\n"
			" {\"tag_name\": \"macos-v1.4.0\"}, {\"tag_name\": \"macos-v1.5.0\", \"assets\": []},\n"
			" {\"tag_name\": \"macos-v1.6.0\", \"assets\": [{\"name\": \"x" MINE ".sig\"}]}]";

		CHECK( lc_update_parse( k, strlen( k ), prefixes, suffixes, "x/y", v, sizeof( v ), u, sizeof( u ), a, sizeof( a ) ) == 0 );
		CHECK_STR( v, "" );
		CHECK_STR( u, "https://github.com/x/y/releases" );
		CHECK_STR( a, "" );
	}
	/* a damaged assets array */
	{
		const char *k = "[{\"tag_name\": \"macos-v1.5.0\", \"assets\": [{\"name\": \"a\" \"b\"}]}]";

		CHECK( lc_update_parse( k, strlen( k ), prefixes, suffixes, "x/y", v, sizeof( v ), u, sizeof( u ), a, sizeof( a ) ) == -1 );
	}
}

static void TestDue( void )
{
	CHECK( lc_update_due( 0, 1000000 ) );
	CHECK( !lc_update_due( 1000, 1000 ) );
	CHECK( !lc_update_due( 1000, 1000 + 86399 ) );
	CHECK( lc_update_due( 1000, 1000 + 86400 ) );
	CHECK( lc_update_due( 5000, 1000 ) );			/* a date in the future re-checks */
}

static void TestState( void )
{
	const char *dir = tu_dir( "update-state" );
	lc_store *s = lc_store_load( tu_path( dir, "store.cfg" ) );
	char v[64], u[512];
	lc_update_result r;

	putenv( (char *)"VOYAGERSP_TEST_UPDATE=" );
	/* nothing stored: a fetch is due, no badge */
	CHECK( lc_update_auto_state( s, v, sizeof( v ), u, sizeof( u ) ) == 1 );
	CHECK_STR( v, "" );
	/* disabled: nothing at all */
	lc_store_set( s, LC_KEY_CHECK_UPDATES, "0" );
	CHECK( lc_update_auto_state( s, v, sizeof( v ), u, sizeof( u ) ) == 0 );
	lc_store_remove( s, LC_KEY_CHECK_UPDATES );

	/* a successful fetch is saved */
	memset( &r, 0, sizeof( r ) );
	r.ok = 1;
	strcpy( r.version, "1.9.0" );
	strcpy( r.url, "https://example.com/rel" );
	lc_update_save( s, &r, "1.3.0" );
	CHECK( lc_store_get_int64( s, LC_KEY_UPDATE_LAST, 0 ) > 1000000000LL );
	CHECK_STR( lc_store_get( s, LC_KEY_UPDATE_VERSION ), "1.9.0" );
	CHECK( lc_update_auto_state( s, v, sizeof( v ), u, sizeof( u ) ) == 0 );	/* throttled for a day */
	CHECK_STR( v, "1.9.0" );
	CHECK_STR( u, "https://example.com/rel" );
	/* ... a stale timestamp makes it due again, the stored latest is still shown */
	lc_store_set_int64( s, LC_KEY_UPDATE_LAST, lc_time( ) - 90000 );
	CHECK( lc_update_auto_state( s, v, sizeof( v ), u, sizeof( u ) ) == 1 );
	CHECK_STR( v, "1.9.0" );
	/* no release found: the stored latest goes */
	r.version[0] = 0;
	lc_update_save( s, &r, "1.3.0" );
	CHECK( lc_store_get( s, LC_KEY_UPDATE_VERSION ) == NULL );
	/* a failed check saves nothing */
	lc_store_set_int64( s, LC_KEY_UPDATE_LAST, 5 );
	r.ok = 0;
	lc_update_save( s, &r, "1.3.0" );
	CHECK( lc_store_get_int64( s, LC_KEY_UPDATE_LAST, 0 ) == 5 );

	/* the test hook answers at once, bypasses the throttle and saves nothing */
	putenv( (char *)"VOYAGERSP_TEST_UPDATE=9.9" );
	lc_store_set_int64( s, LC_KEY_UPDATE_LAST, lc_time( ) );
	CHECK( lc_update_auto_state( s, v, sizeof( v ), u, sizeof( u ) ) == 1 );
	lc_update_fetch( "1.3.0", &r );
	CHECK( r.ok && !strcmp( r.version, "9.9" ) );
	CHECK_STR( r.url, "https://github.com/" LC_GITHUB_REPO "/releases/tag/macos-v9.9" );
	lc_store_remove( s, LC_KEY_UPDATE_VERSION );
	lc_store_set_int64( s, LC_KEY_UPDATE_LAST, 7 );
	lc_update_save( s, &r, "1.3.0" );
	CHECK( lc_store_get( s, LC_KEY_UPDATE_VERSION ) == NULL && lc_store_get_int64( s, LC_KEY_UPDATE_LAST, 0 ) == 7 );
	putenv( (char *)"VOYAGERSP_TEST_UPDATE=none" );
	lc_update_fetch( "1.3.0", &r );
	CHECK( r.ok && r.version[0] == 0 );
	CHECK_STR( r.url, "https://github.com/" LC_GITHUB_REPO "/releases" );
	putenv( (char *)"VOYAGERSP_TEST_UPDATE=" );
	lc_store_free( s );
}

static void TestAlerts( void )
{
	lc_update_result r;
	char m[256], i[512];
	int newer = 7;

	memset( &r, 0, sizeof( r ) );
	r.ok = 0;
	strcpy( r.problem, "GitHub answered 403." );
	lc_update_alert_texts( &r, "1.3.0", m, sizeof( m ), i, sizeof( i ), &newer );
	CHECK_STR( m, "Couldn't check for updates." );
	CHECK_STR( i, "GitHub answered 403. Check your internet connection and try again." );
	CHECK( newer == 0 );

	r.ok = 1;
	strcpy( r.version, "1.4.0" );
	lc_update_alert_texts( &r, "1.3.0", m, sizeof( m ), i, sizeof( i ), &newer );
	CHECK_STR( m, "Elite Force for " P " 1.4.0 is available." );
	CHECK( strncmp( i, "You have version 1.3.0. Download the new version from its release page on GitHub, then ", 87 ) == 0 );
	CHECK( strstr( i, "Your settings and saves are kept." ) != NULL );
	CHECK( strstr( i, "Applications" ) == NULL && strstr( i, "Mac" ) == NULL );
	CHECK( newer == 1 );

	strcpy( r.version, "1.3.0" );
	lc_update_alert_texts( &r, "1.3.0", m, sizeof( m ), i, sizeof( i ), &newer );
	CHECK_STR( m, "You're up to date." );
	CHECK_STR( i, "Elite Force for " P " 1.3.0 is the newest version." );
	CHECK( newer == 0 );
	r.version[0] = 0;
	lc_update_alert_texts( &r, "1.3.0", m, sizeof( m ), i, sizeof( i ), &newer );
	CHECK_STR( m, "You're up to date." );
}

/* the download Update Now takes: URL, size and GitHub's SHA-256 of the chosen asset */
static void TestAsset( void )
{
	static const char *j =
		"[{\"tag_name\": \"" TAG "1.6.0\", \"draft\": false, \"prerelease\": false, \"html_url\": \"H\",\n"
		"  \"assets\": [{\"name\": \"EliteForce-Marino-1.6.0" OTHER "\", \"size\": 5, \"browser_download_url\": \"https://o\"},\n"
		"             {\"name\": \"EliteForce-Marino-1.6.0" MINE "\", \"size\": 61234567, \"uploader\": {\"id\": 1},\n"
		"              \"digest\": \"sha256:BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD\",\n"
		"              \"browser_download_url\": \"https://github.com/" LC_GITHUB_REPO "/releases/download/" TAG "1.6.0/EliteForce-Marino-1.6.0" MINE "\"}]},\n"
		" {\"tag_name\": \"" TAG "1.5.0\", \"draft\": false, \"prerelease\": false,\n"
		"  \"assets\": [{\"name\": \"EliteForce-Marino-1.5.0" MINE "\", \"size\": 7, \"digest\": \"md5:x\"}]}]";
	char v[64], u[512], a[256], hex[65];
	lc_update_asset info;
	lc_update_result r;
	long long size = 0;
	FILE *f;

	CHECK( lc_update_parse_asset( j, strlen( j ), prefixes, suffixes, LC_GITHUB_REPO, v, sizeof( v ), u, sizeof( u ),
		a, sizeof( a ), &info ) == 1 );
	CHECK_STR( v, "1.6.0" );
	CHECK_STR( info.name, "EliteForce-Marino-1.6.0" MINE );
	CHECK_STR( info.url, "https://github.com/" LC_GITHUB_REPO "/releases/download/" TAG "1.6.0/EliteForce-Marino-1.6.0" MINE );
	CHECK_STR( info.sha256, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" );
	CHECK( info.size == 61234567 );

	/* SHA-256 of "abc" (FIPS 180-2's example), and of an empty file */
	f = fopen( "sha-test.bin", "wb" );
	CHECK( f != NULL );
	if ( f ) {
		fputs( "abc", f );
		fclose( f );
	}
	CHECK( lc_sha256_file( "sha-test.bin", hex, &size ) == 1 );
	CHECK_STR( hex, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" );
	CHECK( size == 3 );
	f = fopen( "sha-test.bin", "wb" );
	if ( f )
		fclose( f );
	CHECK( lc_sha256_file( "sha-test.bin", hex, &size ) == 1 );
	CHECK_STR( hex, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855" );
	remove( "sha-test.bin" );

	/* only an AppImage from this repo's release downloads can be installed */
	memset( &r, 0, sizeof( r ) );
	r.ok = 1;
	strcpy( r.version, "1.6.0" );
	r.asset = info;
	CHECK( lc_update_can_install( &r ) == ( strstr( MINE, "AppImage" ) != NULL ) );
	strcpy( r.asset.url, "https://example.com/releases/download/x" MINE );
	CHECK( lc_update_can_install( &r ) == 0 );
	r.asset = info;
	r.asset.size = -1;
	CHECK( lc_update_can_install( &r ) == 0 );
	/* no SHA-256 digest (or a broken one): no Update Now */
	r.asset = info;
	r.asset.sha256[0] = 0;
	CHECK( lc_update_can_install( &r ) == 0 );
	r.asset = info;
	r.asset.sha256[10] = 'G';
	CHECK( lc_update_can_install( &r ) == 0 );
}

#if defined( __linux__ )
#include <unistd.h>
/* Update Now end to end with a local "release": installs over the AppImage, refuses a bad checksum */
static void WriteFakeAppImage( const char *path, const char *tail )
{
	static const unsigned char head[16] = { 0x7f, 'E', 'L', 'F', 2, 1, 1, 0, 'A', 'I', 2, 0, 0, 0, 0, 0 };
	FILE *f = fopen( path, "wb" );
	if ( f ) {
		fwrite( head, 1, sizeof( head ), f );
		fputs( tail, f );
		fclose( f );
	}
}

static char *Slurp( const char *path )
{
	static char buf[256];
	size_t n;
	FILE *f = fopen( path, "rb" );
	buf[0] = 0;
	if ( f ) {
		n = fread( buf, 1, sizeof( buf ) - 1, f );
		buf[n] = 0;
		fclose( f );
	}
	return buf + 16;
}

static int Progress( void *user, long long got, long long total )
{
	(void)got;
	(void)total;
	++*(int *)user;
	return 0;
}

static void TestInstall( void )
{
	char cwd[512], target[600], fresh[600], got[600], err[256];
	lc_update_result r;
	int calls = 0;

	CHECK( getcwd( cwd, sizeof( cwd ) ) != NULL );
	snprintf( target, sizeof( target ), "%s/Old-x86_64.AppImage", cwd );
	snprintf( fresh, sizeof( fresh ), "%s/EliteForce-Marino-9.9.9-x86_64.AppImage", cwd );
	WriteFakeAppImage( target, "old" );
	WriteFakeAppImage( fresh, "new release" );
	setenv( "APPIMAGE", target, 1 );
	setenv( "VOYAGERSP_TEST_UPDATE", "9.9.9", 1 );
	setenv( "VOYAGERSP_TEST_UPDATE_ASSET", fresh, 1 );
	CHECK( lc_update_self_target( got, sizeof( got ) ) == 1 );
	CHECK_STR( got, target );

	/* no checksum from GitHub: refused before anything is downloaded */
	setenv( "VOYAGERSP_TEST_UPDATE_NOSUM", "1", 1 );
	lc_update_fetch( "1.5.2", &r );
	CHECK( lc_update_can_install( &r ) == 0 );
	CHECK( lc_update_install( &r, target, NULL, NULL, err, sizeof( err ) ) == 0 );
	CHECK( strstr( err, "no checksum" ) != NULL );
	CHECK_STR( Slurp( target ), "old" );
	CHECK( access( "Old-x86_64.AppImage.part", F_OK ) != 0 );
	unsetenv( "VOYAGERSP_TEST_UPDATE_NOSUM" );

	/* a checksum that doesn't match leaves the old one */
	setenv( "VOYAGERSP_TEST_UPDATE_BADSUM", "1", 1 );
	lc_update_fetch( "1.5.2", &r );
	CHECK( lc_update_can_install( &r ) == 1 );
	CHECK( lc_update_install( &r, target, NULL, NULL, err, sizeof( err ) ) == 0 );
	CHECK( strstr( err, "Nothing was changed" ) != NULL );
	CHECK_STR( Slurp( target ), "old" );
	CHECK( access( "Old-x86_64.AppImage.part", F_OK ) != 0 );
	unsetenv( "VOYAGERSP_TEST_UPDATE_BADSUM" );

	/* a good one replaces it, executable */
	lc_update_fetch( "1.5.2", &r );
	CHECK( lc_update_install( &r, target, Progress, &calls, err, sizeof( err ) ) == 1 );
	CHECK_STR( Slurp( target ), "new release" );
	CHECK( access( target, X_OK ) == 0 );
	CHECK( calls > 0 );

	/* not an AppImage: refused */
	{
		FILE *f = fopen( fresh, "wb" );
		if ( f ) {
			fputs( "<html>not found</html>", f );
			fclose( f );
		}
	}
	lc_update_fetch( "1.5.2", &r );
	CHECK( lc_update_install( &r, target, NULL, NULL, err, sizeof( err ) ) == 0 );
	CHECK( strstr( err, "isn't an AppImage" ) != NULL );
	CHECK_STR( Slurp( target ), "new release" );
	remove( target );
	remove( fresh );
	unsetenv( "APPIMAGE" );
	unsetenv( "VOYAGERSP_TEST_UPDATE" );
	unsetenv( "VOYAGERSP_TEST_UPDATE_ASSET" );
}
#endif

int main( void )
{
	TestCompare( );
	TestParse( );
	TestCombined( );
	TestDue( );
	TestState( );
	TestAlerts( );
	TestAsset( );
#if defined( __linux__ )
	TestInstall( );
#endif
	return TEST_DONE( );
}
