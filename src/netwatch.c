// Hotspot Gaming Firewall
// Copyright (c) 2026 Dr0Rick

#include "global.h"

static HANDLE hwlan = NULL;

static R_QUEUED_LOCK lock_name = PR_QUEUED_LOCK_INIT;
static PR_STRING network_name = NULL;

static VOID WINAPI _app_netwatch_callback (
	_In_ PWLAN_NOTIFICATION_DATA data,
	_In_opt_ PVOID context
)
{
	if (data->NotificationSource != WLAN_NOTIFICATION_SOURCE_ACM)
		return;

	switch (data->NotificationCode)
	{
		case wlan_notification_acm_connection_complete:
		case wlan_notification_acm_disconnected:
		case wlan_notification_acm_interface_removal:
		{
			PostMessageW ((HWND)context, WM_NETWORKCHANGED, 0, 0);
			break;
		}
	}
}

VOID _app_netwatch_initialize (
	_In_ HWND hwnd
)
{
	ULONG version;
	ULONG status;

	if (hwlan)
		return;

	status = WlanOpenHandle (2, NULL, &version, &hwlan);

	if (status != ERROR_SUCCESS)
	{
		hwlan = NULL;

		// the service is not running on machines without a wi-fi adapter
		if (status != ERROR_SERVICE_NOT_ACTIVE)
			_r_log (LOG_LEVEL_WARNING, NULL, L"WlanOpenHandle", status, NULL);

		return;
	}

	status = WlanRegisterNotification (hwlan, WLAN_NOTIFICATION_SOURCE_ACM, TRUE, &_app_netwatch_callback, hwnd, NULL, NULL);

	if (status != ERROR_SUCCESS)
		_r_log (LOG_LEVEL_WARNING, NULL, L"WlanRegisterNotification", status, NULL);
}

VOID _app_netwatch_destroy ()
{
	HANDLE handle;

	handle = _InterlockedExchangePointer (&hwlan, NULL);

	if (handle)
		WlanCloseHandle (handle, NULL);

	_r_queuedlock_acquireexclusive (&lock_name);
	_r_obj_clearreference (&network_name);
	_r_queuedlock_releaseexclusive (&lock_name);
}

PR_LIST _app_netwatch_getnetworks ()
{
	WCHAR buffer[DOT11_SSID_MAX_LENGTH + 1];
	PWLAN_INTERFACE_INFO_LIST interfaces = NULL;
	PWLAN_CONNECTION_ATTRIBUTES attributes;
	PDOT11_SSID ssid;
	PR_LIST list;
	ULONG size;
	ULONG status;
	INT length;

	list = _r_obj_createlist (2, &_r_obj_dereference);

	if (!hwlan)
		return list;

	status = WlanEnumInterfaces (hwlan, NULL, &interfaces);

	if (status != ERROR_SUCCESS)
	{
		_r_log (LOG_LEVEL_WARNING, NULL, L"WlanEnumInterfaces", status, NULL);

		return list;
	}

	for (ULONG i = 0; i < interfaces->dwNumberOfItems; i++)
	{
		if (interfaces->InterfaceInfo[i].isState != wlan_interface_state_connected)
			continue;

		attributes = NULL;

		status = WlanQueryInterface (
			hwlan,
			&interfaces->InterfaceInfo[i].InterfaceGuid,
			wlan_intf_opcode_current_connection,
			NULL,
			&size,
			&attributes,
			NULL
		);

		if (status != ERROR_SUCCESS)
		{
			// access denied means location access is turned off (win11 24h2+)
			_r_log (LOG_LEVEL_WARNING, NULL, L"WlanQueryInterface", status, NULL);

			continue;
		}

		ssid = &attributes->wlanAssociationAttributes.dot11Ssid;

		length = MultiByteToWideChar (CP_UTF8, 0, (LPCCH)ssid->ucSSID, (INT)ssid->uSSIDLength, buffer, RTL_NUMBER_OF (buffer) - 1);

		if (length > 0)
			_r_obj_addlistitem (list, _r_obj_createstring_ex (buffer, length * sizeof (WCHAR)));

		WlanFreeMemory (attributes);
	}

	WlanFreeMemory (interfaces);

	return list;
}

// the interface behind the connected network, for the adapter counters
BOOLEAN _app_netwatch_getluid (
	_Out_ PNET_LUID luid
)
{
	PWLAN_INTERFACE_INFO_LIST interfaces = NULL;
	ULONG status;
	BOOLEAN is_found = FALSE;

	RtlZeroMemory (luid, sizeof (NET_LUID));

	if (!hwlan)
		return FALSE;

	status = WlanEnumInterfaces (hwlan, NULL, &interfaces);

	if (status != ERROR_SUCCESS)
		return FALSE;

	for (ULONG i = 0; i < interfaces->dwNumberOfItems; i++)
	{
		if (interfaces->InterfaceInfo[i].isState != wlan_interface_state_connected)
			continue;

		if (ConvertInterfaceGuidToLuid (&interfaces->InterfaceInfo[i].InterfaceGuid, luid) != NO_ERROR)
			continue;

		is_found = TRUE;

		break;
	}

	WlanFreeMemory (interfaces);

	return is_found;
}

VOID _app_netwatch_refresh ()
{
	R_STRINGBUILDER sb;
	PR_STRING new_name = NULL;
	PR_STRING string;
	PR_LIST list;
	ULONG_PTR count;

	list = _app_netwatch_getnetworks ();
	count = _r_obj_getlistsize (list);

	if (count)
	{
		_r_obj_initializestringbuilder (&sb, 64);

		for (ULONG_PTR i = 0; i < count; i++)
		{
			string = _r_obj_getlistitem (list, i);

			if (i)
				_r_obj_appendstringbuilder (&sb, L", ");

			_r_obj_appendstringbuilder2 (&sb, &string->sr);
		}

		new_name = _r_obj_finalstringbuilder (&sb);
	}

	_r_queuedlock_acquireexclusive (&lock_name);
	_r_obj_movereference (&network_name, new_name);
	_r_queuedlock_releaseexclusive (&lock_name);

	_r_obj_dereference (list);
}

// the tray icon is also updated from the filters thread, so hand out a reference
_Ret_maybenull_
PR_STRING _app_netwatch_getname ()
{
	PR_STRING string;

	_r_queuedlock_acquireshared (&lock_name);
	string = _r_obj_referencesafe (network_name);
	_r_queuedlock_releaseshared (&lock_name);

	return string;
}
