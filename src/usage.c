// Hotspot Gaming Firewall
// Copyright (c) 2026 Dr0Rick

#include "global.h"

// the figures come from the adapter counters, so they cover everything the PC sent and
// received over that adapter, not only the allowed apps

static R_QUEUED_LOCK lock_usage = PR_QUEUED_LOCK_INIT;

static struct
{
	NET_LUID luid;
	ULONG64 base_received;
	ULONG64 base_sent;
	ULONG64 received;
	ULONG64 sent;
	ULONG64 speed_received;
	ULONG64 speed_sent;
	ULONG64 started;
	ULONG64 stopped;
	ULONG64 sampled;
	BOOLEAN is_running;
	BOOLEAN is_known;
} usage = {0};

static BOOLEAN _app_usage_readcounters (
	_In_ PNET_LUID luid,
	_Out_ PULONG64 received,
	_Out_ PULONG64 sent
)
{
	MIB_IF_ROW2 row = {0};

	row.InterfaceLuid = *luid;

	if (GetIfEntry2 (&row) != NO_ERROR)
	{
		*received = 0;
		*sent = 0;

		return FALSE;
	}

	*received = row.InOctets;
	*sent = row.OutOctets;

	return TRUE;
}

// takes the counters as they are now, without touching the totals
static VOID _app_usage_rebase ()
{
	NET_LUID luid;

	if (!_app_netwatch_getluid (&luid))
	{
		usage.is_known = FALSE;

		return;
	}

	usage.luid = luid;
	usage.is_known = _app_usage_readcounters (&luid, &usage.base_received, &usage.base_sent);
}

VOID _app_usage_start ()
{
	_r_queuedlock_acquireexclusive (&lock_usage);

	// filters are reapplied whenever the allowlist changes; that is the same session
	if (usage.is_running)
	{
		_r_queuedlock_releaseexclusive (&lock_usage);

		return;
	}

	usage.received = 0;
	usage.sent = 0;
	usage.speed_received = 0;
	usage.speed_sent = 0;
	usage.started = _r_sys_gettickcount64 ();
	usage.stopped = 0;
	usage.sampled = usage.started;
	usage.is_running = TRUE;

	_app_usage_rebase ();

	_r_queuedlock_releaseexclusive (&lock_usage);
}

VOID _app_usage_sample ()
{
	NET_LUID luid;
	ULONG64 received;
	ULONG64 sent;
	ULONG64 now;
	ULONG64 elapsed;

	_r_queuedlock_acquireexclusive (&lock_usage);

	if (!usage.is_running)
	{
		_r_queuedlock_releaseexclusive (&lock_usage);

		return;
	}

	// a different adapter, or none: start counting again from the new one
	if (!_app_netwatch_getluid (&luid) || luid.Value != usage.luid.Value)
	{
		usage.speed_received = 0;
		usage.speed_sent = 0;

		_app_usage_rebase ();

		_r_queuedlock_releaseexclusive (&lock_usage);

		return;
	}

	if (!_app_usage_readcounters (&luid, &received, &sent))
	{
		usage.is_known = FALSE;

		_r_queuedlock_releaseexclusive (&lock_usage);

		return;
	}

	usage.is_known = TRUE;

	// the adapter counters restart when the interface does
	if (received < usage.base_received || sent < usage.base_sent)
	{
		usage.base_received = received;
		usage.base_sent = sent;

		_r_queuedlock_releaseexclusive (&lock_usage);

		return;
	}

	now = _r_sys_gettickcount64 ();
	elapsed = (now > usage.sampled) ? (now - usage.sampled) : 0;

	received -= usage.base_received;
	sent -= usage.base_sent;

	if (elapsed >= 500)
	{
		usage.speed_received = (received * 1000) / elapsed;
		usage.speed_sent = (sent * 1000) / elapsed;

		usage.sampled = now;
	}

	usage.received += received;
	usage.sent += sent;

	usage.base_received += received;
	usage.base_sent += sent;

	_r_queuedlock_releaseexclusive (&lock_usage);
}

VOID _app_usage_stop ()
{
	_app_usage_sample ();

	_r_queuedlock_acquireexclusive (&lock_usage);

	if (usage.is_running)
	{
		usage.is_running = FALSE;
		usage.stopped = _r_sys_gettickcount64 ();
		usage.speed_received = 0;
		usage.speed_sent = 0;
	}

	_r_queuedlock_releaseexclusive (&lock_usage);
}

VOID _app_usage_get (
	_Out_ PUSAGE_INFO info
)
{
	ULONG64 until;

	RtlZeroMemory (info, sizeof (USAGE_INFO));

	_r_queuedlock_acquireshared (&lock_usage);

	if (usage.started)
	{
		until = usage.is_running ? _r_sys_gettickcount64 () : usage.stopped;

		info->received = usage.received;
		info->sent = usage.sent;
		info->speed_received = usage.speed_received;
		info->speed_sent = usage.speed_sent;
		info->seconds = (LONG64)((until - usage.started) / 1000);
		info->is_running = usage.is_running;
		info->is_known = usage.is_known;
	}

	_r_queuedlock_releaseshared (&lock_usage);
}
