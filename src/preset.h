// Hotspot Gaming Firewall
// Copyright (c) 2026 Dr0Rick

#pragma once

typedef struct _ITEM_PRESET
{
	PR_STRING path;
	LPCWSTR label; // static text, not owned
} ITEM_PRESET, *PITEM_PRESET;

_Ret_maybenull_
PR_LIST _app_preset_scanapex ();

ULONG_PTR _app_preset_add (
	_In_ HWND hwnd,
	_In_ PR_LIST list
);

PR_STRING _app_preset_format (
	_In_ PR_LIST list
);
