// Hotspot Gaming Firewall
// Copyright (c) 2026 Dr0Rick

#include "global.h"

static volatile LONG is_busy = 0; // a filters change is queued or running
static volatile LONG is_pending = 0; // something changed while busy

static VOID _app_netprofile_getkey (
	_Out_writes_ (buffer_length) LPWSTR buffer,
	_In_ ULONG_PTR buffer_length,
	_In_ LONG index
)
{
	_r_str_printf (buffer, buffer_length, L"Hotspot%d", index);
}

// a network name is whatever the access point sends, so it is never written
// to the ini as text
static PR_STRING _app_netprofile_encode (
	_In_ PR_STRING name
)
{
	return _r_str_fromhex ((PUCHAR)name->buffer, name->length, FALSE);
}

static LONG _app_netprofile_findhotspot (
	_In_ PR_STRING name
)
{
	WCHAR key[32];
	PR_STRING encoded;
	PR_STRING string;
	LONG count;
	LONG index = -1;

	encoded = _app_netprofile_encode (name);
	count = _r_config_getlong (L"HotspotCount", 0);

	for (LONG i = 0; i < count; i++)
	{
		_app_netprofile_getkey (key, RTL_NUMBER_OF (key), i);

		string = _r_config_getstring (key, NULL);

		if (!string)
			continue;

		if (_r_str_isequal (&string->sr, &encoded->sr, TRUE))
			index = i;

		_r_obj_dereference (string);

		if (index != -1)
			break;
	}

	_r_obj_dereference (encoded);

	return index;
}

static BOOLEAN _app_netprofile_ishotspotconnected ()
{
	PR_LIST list;
	BOOLEAN is_found = FALSE;

	list = _app_netwatch_getnetworks ();

	for (ULONG_PTR i = 0; i < _r_obj_getlistsize (list); i++)
	{
		if (_app_netprofile_ishotspot (_r_obj_getlistitem (list, i)))
		{
			is_found = TRUE;

			break;
		}
	}

	_r_obj_dereference (list);

	return is_found;
}

ENUM_MODE _app_netprofile_getmode ()
{
	return _r_calc_clamp (_r_config_getlong (L"Mode", MODE_AUTO), MODE_AUTO, MODE_NORMAL);
}

VOID _app_netprofile_setmode (
	_In_ HWND hwnd,
	_In_ ENUM_MODE mode
)
{
	_r_config_setlong (L"Mode", mode);

	_app_netprofile_apply (hwnd);

	_app_dashboard_update ();
}

BOOLEAN _app_netprofile_ishotspot (
	_In_ PR_STRING name
)
{
	return _app_netprofile_findhotspot (name) != -1;
}

VOID _app_netprofile_sethotspot (
	_In_ PR_STRING name,
	_In_ BOOLEAN is_enable
)
{
	WCHAR key[32];
	PR_STRING encoded;
	PR_STRING last;
	LONG count;
	LONG index;

	count = _r_config_getlong (L"HotspotCount", 0);
	index = _app_netprofile_findhotspot (name);

	if (is_enable)
	{
		if (index != -1)
			return;

		_app_netprofile_getkey (key, RTL_NUMBER_OF (key), count);

		encoded = _app_netprofile_encode (name);

		_r_config_setstring (key, encoded->buffer);
		_r_config_setlong (L"HotspotCount", count + 1);

		_r_obj_dereference (encoded);
	}
	else
	{
		if (index == -1)
			return;

		// move the last entry into the freed slot
		_app_netprofile_getkey (key, RTL_NUMBER_OF (key), count - 1);

		last = _r_config_getstring (key, NULL);

		_r_config_setstring (key, NULL);

		if (last)
		{
			if (index != count - 1)
			{
				_app_netprofile_getkey (key, RTL_NUMBER_OF (key), index);

				_r_config_setstring (key, last->buffer);
			}

			_r_obj_dereference (last);
		}

		_r_config_setlong (L"HotspotCount", count - 1);
	}
}

VOID _app_netprofile_apply (
	_In_ HWND hwnd
)
{
	ENUM_MODE mode;
	BOOLEAN is_restrict;

	if (_wfp_isfiltersapplying () || _InterlockedCompareExchange (&is_busy, 1, 0) != 0)
	{
		_InterlockedExchange (&is_pending, 1);

		return;
	}

	mode = _app_netprofile_getmode ();

	if (mode == MODE_AUTO)
	{
		is_restrict = _app_netprofile_ishotspotconnected ();
	}
	else
	{
		is_restrict = (mode == MODE_GAMING);
	}

	if (is_restrict != (_wfp_isfiltersinstalled () != INSTALL_DISABLED))
	{
		_app_changefilters (hwnd, is_restrict, TRUE);
	}
	else
	{
		_InterlockedExchange (&is_busy, 0);
	}
}

// called by the filters thread when it has finished
VOID _app_netprofile_onapplied (
	_In_ HWND hwnd
)
{
	_InterlockedExchange (&is_busy, 0);

	if (_InterlockedExchange (&is_pending, 0))
		PostMessageW (hwnd, WM_NETWORKCHANGED, 0, 0);

	// a usage session is one stretch of filtering
	if (_wfp_isfiltersinstalled ())
	{
		_app_usage_start ();
	}
	else
	{
		_app_usage_stop ();
	}

	_app_dashboard_update ();
}
