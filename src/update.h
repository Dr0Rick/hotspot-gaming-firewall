// Hotspot Gaming Firewall
// Copyright (c) 2026 Dr0Rick

#pragma once

// how much of the release notes the dialog shows
#define UPDATE_NOTES_MAX 600

typedef struct _UPDATE_INFO
{
	PR_STRING version;
	PR_STRING notes;
	PR_STRING download_url; // the release asset, empty when the release has none
	PR_STRING page_url;
	ULONG error_code;
	BOOLEAN is_newer;
} UPDATE_INFO, *PUPDATE_INFO;

// asks github about the latest release on a worker thread; the answer arrives as
// WM_UPDATE_RESULT with a PUPDATE_INFO the window has to free
VOID _app_update_check (
	_In_ HWND hwnd
);

VOID _app_update_free (
	_In_ PUPDATE_INFO info
);

// downloads the release asset next to the downloads folder and shows it; blocking
_Success_ (return)
BOOLEAN _app_update_download (
	_In_ HWND hwnd,
	_In_ PUPDATE_INFO info
);

BOOLEAN _app_update_isbusy ();
