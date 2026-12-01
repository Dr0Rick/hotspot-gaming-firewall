// Hotspot Gaming Firewall
// Copyright (c) 2026 Dr0Rick

#pragma once

VOID _app_netwatch_initialize (
	_In_ HWND hwnd
);

VOID _app_netwatch_destroy ();

PR_LIST _app_netwatch_getnetworks ();

BOOLEAN _app_netwatch_getluid (
	_Out_ PNET_LUID luid
);

VOID _app_netwatch_refresh ();

_Ret_maybenull_
PR_STRING _app_netwatch_getname ();
