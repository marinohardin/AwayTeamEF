/*
===========================================================================
Launcher core: the update checker (GitHub releases). Spec:
launcher-data-coop.md §8, §10.7. Owner: core-a.

This file is part of VoyagerSP (GPLv2 or later, like the rest of the engine).
===========================================================================
*/

#ifndef LC_UPDATE_H
#define LC_UPDATE_H

#include "lc_common.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
	char name[256];			/* the download this platform takes, e.g. "...-x86_64.AppImage" */
	char url[512];			/* its browser_download_url ("" if GitHub gave none) */
	char sha256[65];		/* lowercase hex from GitHub's "digest", "" if GitHub gave none */
	long long size;			/* bytes; -1 unknown */
} lc_update_asset;

typedef struct {
	int ok;					/* 0: couldn't check (problem filled) */
	char version[64];		/* "" = no release */
	char url[512];			/* release page (or the releases list) */
	char problem[256];
	lc_update_asset asset;	/* the newest release's download (not under the test hook unless
							   VOYAGERSP_TEST_UPDATE_ASSET names a file) */
} lc_update_result;

/* blocking fetch + parse (VOYAGERSP_TEST_UPDATE honoured): the newest release tagged
   LC_UPDATE_TAG_PREFIX (or LC_UPDATE_LEGACY_TAG_PREFIX) that has one of this platform's
   LC_UPDATE_ASSET_SUFFIXES downloads; url is its release page */
void lc_update_fetch( const char *appVersion, lc_update_result *out );
/* parse the releases JSON: 1 version found, 0 none, -1 not a JSON array. A release counts
   when its tag starts with one of tagPrefixes (NULL-terminated; version = the rest) and,
   unless assetSuffixes is NULL, one of its assets' names ends with one of assetSuffixes
   (NULL-terminated, case-insensitive). asset = that asset's name, the earliest suffix first. */
int lc_update_parse( const char *json, size_t len, const char *const *tagPrefixes,
	const char *const *assetSuffixes, const char *repo,
	char *version, size_t vSize, char *url, size_t uSize, char *asset, size_t aSize );
/* lc_update_parse, and the chosen release's download into info (may be NULL) */
int lc_update_parse_asset( const char *json, size_t len, const char *const *tagPrefixes,
	const char *const *assetSuffixes, const char *repo,
	char *version, size_t vSize, char *url, size_t uSize, char *asset, size_t aSize, lc_update_asset *info );
int lc_version_compare( const char *a, const char *b );		/* NSNumericSearch semantics */
int lc_version_is_newer( const char *v, const char *appVersion );
int lc_update_due( long long lastCheck, long long now );
/* automatic check state from the store: returns 1 when a fetch is due; fills the
   stored latest (badge shown at once) */
int lc_update_auto_state( lc_store *s, char *storedVersion, size_t vSize, char *storedUrl, size_t uSize );
/* after a successful fetch: save timestamp + latest (not under the test hook); logs */
void lc_update_save( lc_store *s, const lc_update_result *r, const char *appVersion );
/* the alert texts of Check for Updates… (platform-worded: "Elite Force for Windows/Linux") */
void lc_update_alert_texts( const lc_update_result *r, const char *appVersion,
	char *message, size_t mSize, char *info, size_t iSize, int *newer );

/* ---- Update Now (the Linux AppImage replaces itself) ---- */
/* the AppImage this copy runs from ($APPIMAGE), when it and its folder are writable; 0 on
   other platforms, outside an AppImage, or read-only */
int lc_update_self_target( char *path, size_t size );
/* r names an AppImage download from this repo's releases, with GitHub's SHA-256 digest, that Update Now can install */
int lc_update_can_install( const lc_update_result *r );
/* download r's AppImage next to target (target.part), check its size, GitHub's SHA-256 and the
   AppImage header, then rename it over target. 1 installed, 0 failed (err; target untouched),
   -1 cancelled by progress. Blocking: run it off the UI thread. */
int lc_update_install( const lc_update_result *r, const char *target,
	lc_http_progress_fn progress, void *user, char *err, size_t errSize );
/* SHA-256 of a file as lowercase hex; *size its length (may be NULL). 1 ok */
int lc_sha256_file( const char *path, char hex[65], long long *size );

#ifdef __cplusplus
}
#endif

#endif
