// Hotspot Gaming Firewall
// Copyright (c) 2026 Dr0Rick

#pragma once

typedef struct _USAGE_INFO
{
	ULONG64 received;
	ULONG64 sent;
	ULONG64 speed_received;
	ULONG64 speed_sent;
	LONG64 seconds;
	BOOLEAN is_running;
	BOOLEAN is_known;
} USAGE_INFO, *PUSAGE_INFO;

// called when the filters go on and off; a session is one stretch of filtering
VOID _app_usage_start ();

VOID _app_usage_stop ();

// reads the adapter counters; call it to refresh the speed, the totals do not need it
VOID _app_usage_sample ();

VOID _app_usage_get (
	_Out_ PUSAGE_INFO info
);
