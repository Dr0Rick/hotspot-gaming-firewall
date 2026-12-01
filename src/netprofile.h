// Hotspot Gaming Firewall
// Copyright (c) 2026 Dr0Rick

#pragma once

typedef enum _ENUM_MODE
{
	MODE_AUTO = 0,
	MODE_GAMING,
	MODE_NORMAL,
} ENUM_MODE;

// main.c
BOOLEAN _app_changefilters (
	_In_ HWND hwnd,
	_In_ BOOLEAN is_install,
	_In_ BOOLEAN is_forced
);

ENUM_MODE _app_netprofile_getmode ();

VOID _app_netprofile_setmode (
	_In_ HWND hwnd,
	_In_ ENUM_MODE mode
);

BOOLEAN _app_netprofile_ishotspot (
	_In_ PR_STRING name
);

VOID _app_netprofile_sethotspot (
	_In_ PR_STRING name,
	_In_ BOOLEAN is_enable
);

VOID _app_netprofile_apply (
	_In_ HWND hwnd
);

VOID _app_netprofile_onapplied (
	_In_ HWND hwnd
);
