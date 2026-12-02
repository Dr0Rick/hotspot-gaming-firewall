// Hotspot Gaming Firewall
// Copyright (c) 2026 Dr0Rick

#include "global.h"

// sizes are in 96 dpi units
#define DASH_WIDTH 460
#define DASH_HEIGHT 712
#define DASH_MARGIN 16
#define DASH_GAP 12
#define DASH_ROW_HEIGHT 44
#define DASH_BUTTON_HEIGHT 32

// one second while the window is visible; the totals come from counters, not from polling
#define DASH_TIMER_USAGE 1
#define DASH_TIMER_USAGE_ELAPSE 1000

typedef struct _DASH_ROW
{
	PR_STRING name;
	PR_STRING path;
	HICON hicon;
	ULONG_PTR app_hash;
} DASH_ROW, *PDASH_ROW;

static HWND hdashboard = NULL;

static struct
{
	UI_THEME theme;
	UI_FONTS fonts;
	RECT rc_status;
	RECT rc_network;
	RECT rc_usage;
	RECT rc_apps;
	PR_STRING network;
	HBRUSH hbrush_card;
	HICON hicon;
	LONG dpi;
	INT hot_id;
	ENUM_MODE mode;
	BOOLEAN is_filtering;
	BOOLEAN is_applying;
	BOOLEAN is_hotspot;
} dash = {0};

FORCEINLINE LONG _dash_scale (
	_In_ LONG value
)
{
	return _r_dc_getdpi (value, dash.dpi);
}

static VOID _dash_freerows (
	_In_ HWND hlist
)
{
	PDASH_ROW row;
	LRESULT count;

	count = SendMessageW (hlist, LB_GETCOUNT, 0, 0);

	for (LRESULT i = 0; i < count; i++)
	{
		row = (PDASH_ROW)SendMessageW (hlist, LB_GETITEMDATA, (WPARAM)i, 0);

		if (!row || row == (PDASH_ROW)LB_ERR)
			continue;

		if (row->hicon)
			DestroyIcon (row->hicon);

		if (row->name)
			_r_obj_dereference (row->name);

		if (row->path)
			_r_obj_dereference (row->path);

		_r_mem_free (row);
	}

	SendMessageW (hlist, LB_RESETCONTENT, 0, 0);
}

static VOID _dash_loadapps (
	_In_ HWND hwnd
)
{
	PITEM_APP ptr_app = NULL;
	PR_ARRAY hashes;
	PR_STRING string;
	PDASH_ROW row;
	ULONG_PTR *hash;
	ULONG_PTR enum_key = 0;
	LRESULT index;
	HWND hlist;

	hlist = GetDlgItem (hwnd, IDC_DASH_APPS);

	SendMessageW (hlist, WM_SETREDRAW, FALSE, 0);

	_dash_freerows (hlist);

	// collect first, loading names and icons takes the same lock again
	hashes = _r_obj_createarray (sizeof (ULONG_PTR), 16, NULL);

	_r_queuedlock_acquireshared (&lock_apps);

	while (_r_obj_enumhashtablepointer (apps_table, &ptr_app, NULL, &enum_key))
	{
		if (ptr_app->is_enabled && ptr_app->app_hash != config.my_hash)
			_r_obj_addarrayitem (hashes, &ptr_app->app_hash, NULL);
	}

	_r_queuedlock_releaseshared (&lock_apps);

	for (ULONG_PTR i = 0; i < _r_obj_getarraysize (hashes); i++)
	{
		hash = _r_obj_getarrayitem (hashes, i);
		ptr_app = _app_getappitem (*hash);

		if (!ptr_app)
			continue;

		row = _r_mem_allocate (sizeof (DASH_ROW));

		RtlZeroMemory (row, sizeof (DASH_ROW));

		row->app_hash = *hash;

		string = ptr_app->display_name;

		if (_r_obj_isstringempty (string))
			string = ptr_app->short_name;

		if (_r_obj_isstringempty (string))
			string = ptr_app->original_path;

		row->name = _r_obj_referencesafe (string);

		string = ptr_app->real_path;

		if (_r_obj_isstringempty (string))
			string = ptr_app->original_path;

		row->path = _r_obj_referencesafe (string);

		_r_obj_dereference (ptr_app);

		row->hicon = _app_icons_getsafeapp_hicon (*hash);

		index = SendMessageW (hlist, LB_ADDSTRING, 0, (LPARAM)(row->name ? row->name->buffer : L""));

		if (index >= 0)
			SendMessageW (hlist, LB_SETITEMDATA, (WPARAM)index, (LPARAM)row);
	}

	_r_obj_dereference (hashes);

	// an empty list is replaced by a hint painted on the card
	ShowWindow (hlist, SendMessageW (hlist, LB_GETCOUNT, 0, 0) ? SW_SHOWNA : SW_HIDE);

	SendMessageW (hlist, WM_SETREDRAW, TRUE, 0);
}

static VOID _dash_refresh (
	_In_ HWND hwnd
)
{
	PR_STRING string = NULL;
	PR_LIST networks;
	HWND hctrl;

	networks = _app_netwatch_getnetworks ();

	if (_r_obj_getlistsize (networks))
		string = _r_obj_reference (_r_obj_getlistitem (networks, 0));

	_r_obj_movereference (&dash.network, string);

	_r_obj_dereference (networks);

	dash.is_hotspot = dash.network && _app_netprofile_ishotspot (dash.network);
	dash.mode = _app_netprofile_getmode ();
	dash.is_applying = _wfp_isfiltersapplying ();
	dash.is_filtering = _wfp_isfiltersinstalled ();

	EnableWindow (GetDlgItem (hwnd, IDM_TRAY_HOTSPOT_CHK), dash.network != NULL);

	// do not leave the keyboard focus on a button that just got disabled
	hctrl = GetDlgItem (hwnd, IDC_DASH_RESTORE);

	if (!dash.is_filtering && GetFocus () == hctrl)
		SetFocus (GetDlgItem (hwnd, IDM_TRAY_MODE_AUTO));

	EnableWindow (hctrl, dash.is_filtering);

	hctrl = GetDlgItem (hwnd, IDC_DASH_REMOVE);

	if (SendDlgItemMessageW (hwnd, IDC_DASH_APPS, LB_GETCURSEL, 0, 0) == LB_ERR)
	{
		if (GetFocus () == hctrl)
			SetFocus (GetDlgItem (hwnd, IDC_DASH_ADD));

		EnableWindow (hctrl, FALSE);
	}
	else
	{
		EnableWindow (hctrl, TRUE);
	}

	RedrawWindow (hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

static VOID _dash_layout (
	_In_ HWND hwnd
)
{
	RECT rc;
	LONG margin;
	LONG button_height;
	LONG width;
	LONG left;
	LONG top;

	if (!GetClientRect (hwnd, &rc))
		return;

	margin = _dash_scale (DASH_MARGIN);
	button_height = _dash_scale (DASH_BUTTON_HEIGHT);

	// status
	SetRect (&dash.rc_status, margin, margin, rc.right - margin, margin + _dash_scale (156));

	width = (dash.rc_status.right - dash.rc_status.left - (margin * 2) - (_dash_scale (4) * 2)) / 3;
	left = dash.rc_status.left + margin;
	top = dash.rc_status.bottom - margin - button_height;

	for (INT i = 0; i < 3; i++)
	{
		SetWindowPos (
			GetDlgItem (hwnd, IDM_TRAY_MODE_AUTO + i),
			NULL,
			left + (i * (width + _dash_scale (4))),
			top,
			width,
			button_height,
			SWP_NOZORDER | SWP_NOACTIVATE
		);
	}

	// network
	top = dash.rc_status.bottom + _dash_scale (DASH_GAP);

	SetRect (&dash.rc_network, margin, top, rc.right - margin, top + _dash_scale (68));

	width = _dash_scale (128);

	SetWindowPos (
		GetDlgItem (hwnd, IDM_TRAY_HOTSPOT_CHK),
		NULL,
		dash.rc_network.right - margin - width,
		dash.rc_network.top + ((dash.rc_network.bottom - dash.rc_network.top - button_height) / 2),
		width,
		button_height,
		SWP_NOZORDER | SWP_NOACTIVATE
	);

	// data used
	top = dash.rc_network.bottom + _dash_scale (DASH_GAP);

	SetRect (&dash.rc_usage, margin, top, rc.right - margin, top + _dash_scale (82));

	// allowed apps: heading with its buttons, then the list down to the footer
	top = dash.rc_usage.bottom + _dash_scale (20);

	width = _dash_scale (84);
	left = rc.right - margin - width;

	SetWindowPos (GetDlgItem (hwnd, IDC_DASH_REMOVE), NULL, left, top, width, button_height, SWP_NOZORDER | SWP_NOACTIVATE);

	width = _dash_scale (96);
	left -= width + _dash_scale (8);

	SetWindowPos (GetDlgItem (hwnd, IDC_DASH_ADD), NULL, left, top, width, button_height, SWP_NOZORDER | SWP_NOACTIVATE);

	top += _dash_scale (48);

	SetRect (&dash.rc_apps, margin, top, rc.right - margin, rc.bottom - margin - button_height - _dash_scale (DASH_GAP));

	SetWindowPos (
		GetDlgItem (hwnd, IDC_DASH_APPS),
		NULL,
		dash.rc_apps.left + 1,
		dash.rc_apps.top + _dash_scale (4),
		dash.rc_apps.right - dash.rc_apps.left - 2,
		dash.rc_apps.bottom - dash.rc_apps.top - (_dash_scale (4) * 2),
		SWP_NOZORDER | SWP_NOACTIVATE
	);

	// footer
	top = rc.bottom - margin - button_height;

	// three buttons share the footer: keep a gap between them whatever the scaling is
	width = (rc.right - (margin * 2) - (_dash_scale (8) * 2)) / 3;

	SetWindowPos (GetDlgItem (hwnd, IDC_DASH_ADVANCED), NULL, margin, top, width, button_height, SWP_NOZORDER | SWP_NOACTIVATE);

	SetWindowPos (
		GetDlgItem (hwnd, IDC_DASH_UPDATE),
		NULL,
		margin + width + _dash_scale (8),
		top,
		width,
		button_height,
		SWP_NOZORDER | SWP_NOACTIVATE
	);

	SetWindowPos (GetDlgItem (hwnd, IDC_DASH_RESTORE), NULL, rc.right - margin - width, top, width, button_height, SWP_NOZORDER | SWP_NOACTIVATE);
}

static VOID _dash_getstatus (
	_Out_ LPCWSTR *title,
	_Out_writes_z_ (buffer_length) LPWSTR buffer,
	_In_ ULONG_PTR buffer_length,
	_Out_ LPCOLORREF clr
)
{
	*clr = dash.theme.neutral;

	if (dash.is_applying)
	{
		*title = L"Applying\u2026";

		_r_str_copy (buffer, buffer_length, L"Changing what is allowed. This takes a moment.");
	}
	else if (dash.is_filtering)
	{
		*title = L"Filtering is on";
		*clr = dash.theme.good;

		if (dash.mode == MODE_GAMING)
		{
			_r_str_copy (buffer, buffer_length, L"Only the apps you allow can use the internet, on every network.");
		}
		else if (dash.is_hotspot)
		{
			_r_str_printf (buffer, buffer_length, L"Only the apps you allow can use the internet while you are on \u201C%s\u201D.", dash.network->buffer);
		}
		else
		{
			_r_str_copy (buffer, buffer_length, L"Only the apps you allow can use the internet.");
		}
	}
	else
	{
		*title = L"Filtering is off";

		if (dash.mode == MODE_GAMING)
		{
			_r_str_copy (buffer, buffer_length, L"Filtering could not be turned on. Open Advanced to see what went wrong.");

			*clr = dash.theme.warn;
		}
		else if (dash.mode == MODE_NORMAL && dash.is_hotspot)
		{
			_r_str_copy (buffer, buffer_length, L"Nothing is blocked, even though this network is a hotspot. Every app can use your data.");

			*clr = dash.theme.warn;
		}
		else if (dash.mode == MODE_NORMAL)
		{
			_r_str_copy (buffer, buffer_length, L"Nothing is blocked. Every app can use the internet.");
		}
		else if (dash.network)
		{
			_r_str_printf (buffer, buffer_length, L"Nothing is blocked. \u201C%s\u201D is not marked as a hotspot.", dash.network->buffer);
		}
		else
		{
			_r_str_copy (buffer, buffer_length, L"Nothing is blocked. Filtering starts when you join a Wi-Fi network you have marked as a hotspot.");
		}
	}
}

// the counters belong to the adapter, so this is everything the PC moved while filtering
// was on, not only the allowed apps
static VOID _dash_paintusage (
	_In_ HDC hdc,
	_In_ LONG margin
)
{
	WCHAR received[64];
	WCHAR sent[64];
	WCHAR speed[64];
	WCHAR caption_buffer[128];
	WCHAR total_buffer[128];
	WCHAR buffer[256];
	USAGE_INFO usage;
	PR_STRING interval;
	LPCWSTR caption;
	LPCWSTR total;
	RECT rc;
	LONG size;

	_app_usage_get (&usage);

	_app_ui_drawcard (hdc, &dash.rc_usage, _dash_scale (8), dash.theme.card, dash.theme.border);

	size = _dash_scale (24);

	SetRect (&rc, dash.rc_usage.left + margin, dash.rc_usage.top, dash.rc_usage.left + margin + size, dash.rc_usage.bottom);

	_app_ui_drawtext (
		hdc,
		dash.fonts.icon,
		usage.is_running ? dash.theme.text : dash.theme.neutral,
		UI_GLYPH_DATA,
		&rc,
		DT_CENTER | DT_VCENTER | DT_SINGLELINE
	);

	if (!usage.seconds && !usage.received && !usage.sent)
	{
		caption = L"Data used";
		total = L"Nothing yet";

		_r_str_copy (buffer, RTL_NUMBER_OF (buffer), L"Counting starts when filtering does.");
	}
	else
	{
		_r_format_bytesize64 (received, RTL_NUMBER_OF (received), usage.received);
		_r_format_bytesize64 (sent, RTL_NUMBER_OF (sent), usage.sent);

		// the elapsed time goes in the small line, the figures stay short enough to fit
		interval = _r_format_interval (usage.seconds, FALSE);

		_r_str_printf (
			caption_buffer,
			RTL_NUMBER_OF (caption_buffer),
			usage.is_running ? L"Data used in %s of filtering" : L"Data used in %s of filtering, now stopped",
			_r_obj_getstringordefault (interval, L"a moment")
		);

		caption = caption_buffer;

		if (interval)
			_r_obj_dereference (interval);

		// the total is what people ask about first, so it gets the big line
		_r_format_bytesize64 (total_buffer, RTL_NUMBER_OF (total_buffer), usage.received + usage.sent);

		total = total_buffer;

		if (usage.is_running && (usage.speed_received || usage.speed_sent))
		{
			_r_format_bytesize64 (speed, RTL_NUMBER_OF (speed), usage.speed_received + usage.speed_sent);

			_r_str_printf (buffer, RTL_NUMBER_OF (buffer), L"%s down, %s up, %s/s now", received, sent, speed);
		}
		else
		{
			_r_str_printf (buffer, RTL_NUMBER_OF (buffer), L"%s down, %s up", received, sent);
		}
	}

	// what it covers, then the total, then how it splits
	SetRect (
		&rc,
		rc.right + _dash_scale (12),
		dash.rc_usage.top + _dash_scale (10),
		dash.rc_usage.right - margin,
		dash.rc_usage.top + _dash_scale (26)
	);

	_app_ui_drawtext (hdc, dash.fonts.caption, dash.theme.text_secondary, caption, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

	rc.top = rc.bottom;
	rc.bottom = rc.top + _dash_scale (24);

	_app_ui_drawtext (
		hdc,
		dash.fonts.title,
		(usage.received || usage.sent) ? dash.theme.text : dash.theme.text_secondary,
		total,
		&rc,
		DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS
	);

	rc.top = rc.bottom + _dash_scale (2);
	rc.bottom = rc.top + _dash_scale (18);

	_app_ui_drawtext (hdc, dash.fonts.caption, dash.theme.text_secondary, buffer, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
}

static VOID _dash_paint (
	_In_ HWND hwnd,
	_In_ HDC hdc
)
{
	WCHAR buffer[256];
	LPCWSTR title;
	COLORREF clr;
	RECT rc_client;
	RECT rc;
	LONG margin;
	LONG size;

	GetClientRect (hwnd, &rc_client);

	_r_dc_fillrect (hdc, &rc_client, dash.theme.window);

	margin = _dash_scale (DASH_MARGIN);

	// status
	_app_ui_drawcard (hdc, &dash.rc_status, _dash_scale (8), dash.theme.card, dash.theme.border);

	_dash_getstatus (&title, buffer, RTL_NUMBER_OF (buffer), &clr);

	size = _dash_scale (40);

	SetRect (&rc, dash.rc_status.left + margin, dash.rc_status.top + margin, dash.rc_status.left + margin + size, dash.rc_status.top + margin + size);

	_app_ui_drawroundrect (hdc, &rc, size / 2, dash.theme.card, clr, clr);
	_app_ui_drawtext (hdc, dash.fonts.icon_large, dash.theme.card, dash.is_filtering ? UI_GLYPH_SHIELD : UI_GLYPH_GLOBE, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

	SetRect (&rc, rc.right + _dash_scale (12), dash.rc_status.top + _dash_scale (12), dash.rc_status.right - margin, dash.rc_status.top + _dash_scale (44));

	_app_ui_drawtext (hdc, dash.fonts.title, dash.theme.text, title, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

	rc.top = rc.bottom + _dash_scale (2);
	rc.bottom = dash.rc_status.bottom - margin - _dash_scale (DASH_BUTTON_HEIGHT) - _dash_scale (8);

	_app_ui_drawtext (hdc, dash.fonts.body, dash.theme.text_secondary, buffer, &rc, DT_LEFT | DT_WORDBREAK | DT_END_ELLIPSIS);

	// network
	_app_ui_drawcard (hdc, &dash.rc_network, _dash_scale (8), dash.theme.card, dash.theme.border);

	size = _dash_scale (24);

	SetRect (&rc, dash.rc_network.left + margin, dash.rc_network.top, dash.rc_network.left + margin + size, dash.rc_network.bottom);

	_app_ui_drawtext (hdc, dash.fonts.icon, dash.network ? dash.theme.text : dash.theme.neutral, UI_GLYPH_WIFI, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

	SetRect (
		&rc,
		rc.right + _dash_scale (12),
		dash.rc_network.top + _dash_scale (14),
		dash.rc_network.right - margin - _dash_scale (128) - _dash_scale (8),
		dash.rc_network.top + _dash_scale (32)
	);

	_app_ui_drawtext (hdc, dash.fonts.caption, dash.theme.text_secondary, L"Wi-Fi network", &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

	rc.top = rc.bottom;
	rc.bottom = rc.top + _dash_scale (22);

	_app_ui_drawtext (
		hdc,
		dash.fonts.strong,
		dash.network ? dash.theme.text : dash.theme.text_secondary,
		dash.network ? dash.network->buffer : L"Not connected",
		&rc,
		DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS
	);

	// data used
	_dash_paintusage (hdc, margin);

	// allowed apps
	SetRect (&rc, margin, dash.rc_apps.top - _dash_scale (48), rc_client.right - margin - _dash_scale (196), dash.rc_apps.top - _dash_scale (28));

	_app_ui_drawtext (hdc, dash.fonts.strong, dash.theme.text, L"Allowed apps", &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

	rc.top = rc.bottom;
	rc.bottom = rc.top + _dash_scale (18);

	_app_ui_drawtext (hdc, dash.fonts.caption, dash.theme.text_secondary, L"The only apps that stay online", &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

	_app_ui_drawcard (hdc, &dash.rc_apps, _dash_scale (8), dash.theme.card, dash.theme.border);

	if (!IsWindowVisible (GetDlgItem (hwnd, IDC_DASH_APPS)))
	{
		rc = dash.rc_apps;

		InflateRect (&rc, -_dash_scale (24), 0);

		rc.top += (rc.bottom - rc.top - _dash_scale (40)) / 2;
		rc.bottom = rc.top + _dash_scale (40);

		_app_ui_drawtext (
			hdc,
			dash.fonts.body,
			dash.theme.text_secondary,
			L"No apps are allowed yet. Add your game, its launcher and its anti-cheat.",
			&rc,
			DT_CENTER | DT_WORDBREAK
		);
	}
}

static VOID _dash_drawrow (
	_In_ LPDRAWITEMSTRUCT dis
)
{
	PDASH_ROW row;
	RECT rc;
	LONG icon_size;
	LONG left;

	if (dis->itemID == (UINT)-1)
		return;

	row = (PDASH_ROW)dis->itemData;

	_r_dc_fillrect (dis->hDC, &dis->rcItem, (dis->itemState & ODS_SELECTED) ? dash.theme.control_hot : dash.theme.card);

	if (!row)
		return;

	icon_size = _r_dc_getsystemmetrics (SM_CXSMICON, dash.dpi);
	left = dis->rcItem.left + _dash_scale (16);

	if (row->hicon)
		DrawIconEx (dis->hDC, left, dis->rcItem.top + ((dis->rcItem.bottom - dis->rcItem.top - icon_size) / 2), row->hicon, icon_size, icon_size, 0, NULL, DI_NORMAL);

	left += icon_size + _dash_scale (12);

	SetRect (&rc, left, dis->rcItem.top + _dash_scale (5), dis->rcItem.right - _dash_scale (12), dis->rcItem.top + _dash_scale (24));

	if (row->name)
		_app_ui_drawtext (dis->hDC, dash.fonts.body, dash.theme.text, row->name->buffer, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

	rc.top = rc.bottom;
	rc.bottom = dis->rcItem.bottom - _dash_scale (5);

	if (row->path)
		_app_ui_drawtext (dis->hDC, dash.fonts.caption, dash.theme.text_secondary, row->path->buffer, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_PATH_ELLIPSIS);

	if ((dis->itemState & ODS_FOCUS) && !(dis->itemState & ODS_NOFOCUSRECT))
	{
		rc = dis->rcItem;

		InflateRect (&rc, -_dash_scale (2), -_dash_scale (1));

		_app_ui_drawfocus (dis->hDC, &rc, _dash_scale (4), _dash_scale (2), dash.theme.text);
	}
}

static VOID _dash_drawbutton (
	_In_ LPDRAWITEMSTRUCT dis
)
{
	WCHAR text[128];
	COLORREF back;
	COLORREF fill;
	COLORREF border;
	COLORREF clr;
	HFONT hfont;
	RECT rc;
	LONG radius;
	BOOLEAN is_hot;
	BOOLEAN is_disabled;
	BOOLEAN is_current;

	is_hot = (dash.hot_id == (INT)dis->CtlID) || (dis->itemState & ODS_SELECTED);
	is_disabled = !!(dis->itemState & ODS_DISABLED);

	GetWindowTextW (dis->hwndItem, text, RTL_NUMBER_OF (text));

	rc = dis->rcItem;
	radius = _dash_scale (4);

	switch (dis->CtlID)
	{
		case IDM_TRAY_HOTSPOT_CHK:
		{
			// a label with a switch at its right
			back = dash.theme.card;

			_r_dc_fillrect (dis->hDC, &rc, back);

			rc.left = rc.right - _dash_scale (40) - _dash_scale (4);
			rc.right -= _dash_scale (4);
			rc.top += (rc.bottom - rc.top - _dash_scale (20)) / 2;
			rc.bottom = rc.top + _dash_scale (20);

			_app_ui_drawswitch (dis->hDC, &rc, back, &dash.theme, dash.is_hotspot, !is_disabled);

			SetRect (&rc, dis->rcItem.left, dis->rcItem.top, rc.left - _dash_scale (10), dis->rcItem.bottom);

			_app_ui_drawtext (
				dis->hDC,
				dash.fonts.body,
				is_disabled ? dash.theme.neutral : dash.theme.text,
				L"Hotspot",
				&rc,
				DT_RIGHT | DT_VCENTER | DT_SINGLELINE
			);

			rc = dis->rcItem;

			break;
		}

		case IDM_TRAY_MODE_AUTO:
		case IDM_TRAY_MODE_GAMING:
		case IDM_TRAY_MODE_NORMAL:
		{
			// one of three segments, the current mode is filled
			back = dash.theme.card;
			is_current = (dash.mode == (ENUM_MODE)(dis->CtlID - IDM_TRAY_MODE_AUTO));

			if (is_current)
			{
				fill = dash.theme.accent;
				border = dash.theme.accent;
				clr = dash.theme.accent_text;
				hfont = dash.fonts.strong;
			}
			else
			{
				fill = is_hot ? dash.theme.control_hot : dash.theme.control;
				border = dash.theme.border;
				clr = dash.theme.control_text;
				hfont = dash.fonts.body;
			}

			_app_ui_drawroundrect (dis->hDC, &rc, radius, back, fill, border);
			_app_ui_drawtext (dis->hDC, hfont, clr, text, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

			break;
		}

		default:
		{
			back = dash.theme.window;
			fill = (is_hot && !is_disabled) ? dash.theme.control_hot : dash.theme.control;

			_app_ui_drawroundrect (dis->hDC, &rc, radius, back, fill, dash.theme.border);

			_app_ui_drawtext (
				dis->hDC,
				dash.fonts.body,
				is_disabled ? dash.theme.neutral : dash.theme.control_text,
				text,
				&rc,
				DT_CENTER | DT_VCENTER | DT_SINGLELINE
			);

			break;
		}
	}

	if ((dis->itemState & ODS_FOCUS) && !(dis->itemState & ODS_NOFOCUSRECT))
		_app_ui_drawfocus (dis->hDC, &rc, radius, _dash_scale (2), dash.theme.text);
}

static LRESULT CALLBACK _dash_buttonproc (
	_In_ HWND hwnd,
	_In_ UINT msg,
	_In_ WPARAM wparam,
	_In_ LPARAM lparam,
	_In_ UINT_PTR id,
	_In_ DWORD_PTR ref
)
{
	TRACKMOUSEEVENT tme;

	UNREFERENCED_PARAMETER (ref);

	switch (msg)
	{
		case WM_MOUSEMOVE:
		{
			if (dash.hot_id != (INT)id)
			{
				dash.hot_id = (INT)id;

				tme.cbSize = sizeof (tme);
				tme.dwFlags = TME_LEAVE;
				tme.hwndTrack = hwnd;
				tme.dwHoverTime = 0;

				TrackMouseEvent (&tme);

				InvalidateRect (hwnd, NULL, FALSE);
			}

			break;
		}

		case WM_MOUSELEAVE:
		{
			if (dash.hot_id == (INT)id)
			{
				dash.hot_id = 0;

				InvalidateRect (hwnd, NULL, FALSE);
			}

			break;
		}

		case WM_ERASEBKGND:
		{
			return TRUE;
		}

		case WM_NCDESTROY:
		{
			RemoveWindowSubclass (hwnd, &_dash_buttonproc, id);
			break;
		}
	}

	return DefSubclassProc (hwnd, msg, wparam, lparam);
}

static VOID _dash_addbutton (
	_In_ HWND hwnd,
	_In_ INT id,
	_In_ LPCWSTR text,
	_In_ ULONG style
)
{
	HWND hctrl;

	hctrl = CreateWindowExW (
		0,
		WC_BUTTONW,
		text,
		WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW | style,
		0,
		0,
		0,
		0,
		hwnd,
		(HMENU)(INT_PTR)id,
		_r_sys_getimagebase (),
		NULL
	);

	if (hctrl)
		SetWindowSubclass (hctrl, &_dash_buttonproc, (UINT_PTR)id, 0);
}

static VOID _dash_applytheme (
	_In_ HWND hwnd
)
{
	BOOL is_dark;

	_app_ui_gettheme (&dash.theme);

	if (dash.hbrush_card)
		DeleteObject (dash.hbrush_card);

	dash.hbrush_card = CreateSolidBrush (dash.theme.card);

	is_dark = dash.theme.is_dark;

	// title bar in the colour of the page
	if (_r_sys_isosversiongreaterorequal (WINDOWS_10_RS5))
	{
		if (FAILED (DwmSetWindowAttribute (hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &is_dark, sizeof (is_dark))))
			DwmSetWindowAttribute (hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE - 1, &is_dark, sizeof (is_dark));
	}

	if (_r_sys_isosversiongreaterorequal (WINDOWS_11) && !dash.theme.is_contrast)
		DwmSetWindowAttribute (hwnd, DWMWA_CAPTION_COLOR, &dash.theme.window, sizeof (COLORREF));

	_r_theme_setdarkmode (GetDlgItem (hwnd, IDC_DASH_APPS), dash.theme.is_dark);
}

static VOID _dash_command_browse (
	_In_ HWND hwnd
)
{
	static COMDLG_FILTERSPEC filters[] = {
		L"Programs (*.exe)", L"*.exe",
		L"All files (*.*)", L"*.*",
	};

	R_FILE_DIALOG file_dialog;
	PR_STRING path;
	ULONG_PTR app_hash;
	HWND hmain;
	HRESULT status;

	status = _r_filedialog_initialize (&file_dialog, PR_FILEDIALOG_OPENFILE);

	if (FAILED (status))
		return;

	_r_filedialog_setfilter (&file_dialog, filters, RTL_NUMBER_OF (filters));

	status = _r_filedialog_show (hwnd, &file_dialog);

	if (SUCCEEDED (status))
	{
		status = _r_filedialog_getpath (&file_dialog, &path);

		if (SUCCEEDED (status))
		{
			hmain = _r_app_gethwnd ();
			app_hash = _app_addapplication (hmain, DATA_UNKNOWN, path, NULL, NULL);

			if (app_hash)
			{
				_app_setappinfobyhash (app_hash, INFO_IS_ENABLED, IntToPtr (TRUE));

				_app_listview_updateby_param (hmain, app_hash, PR_SETITEM_UPDATE, TRUE);

				_app_changefilters (hmain, TRUE, FALSE);
			}

			_r_obj_dereference (path);
		}
	}

	_r_filedialog_destroy (&file_dialog);

	_dash_loadapps (hwnd);
	_dash_refresh (hwnd);
}

static VOID _dash_command_preset (
	_In_ HWND hwnd
)
{
	PR_LIST list;
	PR_STRING found;
	PR_STRING content;
	HWND hmain;
	ULONG_PTR count;

	list = _app_preset_scanapex ();

	if (!list)
	{
		_r_show_message (
			hwnd,
			MB_OK | MB_ICONINFORMATION,
			L"Apex Legends",
			L"Apex Legends was not found on this PC.\r\n\r\nInstall the game first, or use \"Choose a program\" to pick the files yourself."
		);

		return;
	}

	found = _app_preset_format (list);

	// the launcher signs in and downloads over the same connection, so this cannot promise
	// that updates stay off the hotspot
	content = _r_format_string (
		L"Allow these on a hotspot?\r\n\r\n%s\r\nThe launcher also downloads game updates, and there is no way to allow the sign-in without allowing those downloads.",
		_r_obj_getstringordefault (found, L"")
	);

	if (_r_show_message (hwnd, MB_OKCANCEL | MB_ICONINFORMATION, L"Apex Legends", _r_obj_getstringordefault (content, L"")) == IDOK)
	{
		hmain = _r_app_gethwnd ();
		count = _app_preset_add (hmain, list);

		if (!count)
			_r_show_message (hwnd, MB_OK | MB_ICONINFORMATION, L"Apex Legends", L"Everything the preset found is already allowed.");
	}

	if (content)
		_r_obj_dereference (content);

	if (found)
		_r_obj_dereference (found);

	_r_obj_dereference (list);

	_dash_loadapps (hwnd);
	_dash_refresh (hwnd);
}

// the check runs on its own thread; the answer comes back as WM_UPDATE_RESULT
static VOID _dash_command_update (
	_In_ HWND hwnd
)
{
	if (_app_update_isbusy ())
		return;

	EnableWindow (GetDlgItem (hwnd, IDC_DASH_UPDATE), FALSE);

	SetDlgItemTextW (hwnd, IDC_DASH_UPDATE, L"Checking\u2026");

	_app_update_check (hwnd);
}

static VOID _dash_update_result (
	_In_ HWND hwnd,
	_In_ PUPDATE_INFO info
)
{
	WCHAR buffer[1024];
	LPCWSTR notes;

	SetDlgItemTextW (hwnd, IDC_DASH_UPDATE, L"Check for updates");
	EnableWindow (GetDlgItem (hwnd, IDC_DASH_UPDATE), TRUE);

	if (info->error_code || _r_obj_isstringempty (info->version))
	{
		_r_show_message (
			hwnd,
			MB_OK | MB_ICONWARNING,
			L"Update",
			L"Could not reach GitHub to ask about updates. Check your connection and try again."
		);
	}
	else if (!info->is_newer)
	{
		_r_str_printf (buffer, RTL_NUMBER_OF (buffer), L"You have the newest version (%s).", _r_app_getversion ());

		_r_show_message (hwnd, MB_OK | MB_ICONINFORMATION, L"Update", buffer);
	}
	else
	{
		notes = _r_obj_getstringordefault (info->notes, L"");

		_r_str_printf (
			buffer,
			RTL_NUMBER_OF (buffer),
			L"Version %s is out. You have %s.\r\n\r\n%.*s\r\n\r\nDownload it now?",
			info->version->buffer,
			_r_app_getversion (),
			UPDATE_NOTES_MAX,
			notes
		);

		if (_r_show_message (hwnd, MB_OKCANCEL | MB_ICONINFORMATION, L"Update", buffer) == IDOK)
		{
			if (!_r_obj_isstringempty (info->download_url))
			{
				if (_app_update_download (info))
				{
					// the worker owns the info now and answers with WM_UPDATE_DOWNLOADED
					EnableWindow (GetDlgItem (hwnd, IDC_DASH_UPDATE), FALSE);

					SetDlgItemTextW (hwnd, IDC_DASH_UPDATE, L"Downloading\u2026");

					return;
				}

				_r_show_message (hwnd, MB_OK | MB_ICONWARNING, L"Update", L"The download did not start.");
			}
			else if (!_r_obj_isstringempty (info->page_url))
			{
				// a release without a file to download: open its page instead
				_app_update_openpage (info);
			}
		}
	}

	_app_update_free (info);
}

static VOID _dash_update_downloaded (
	_In_ HWND hwnd,
	_In_ BOOLEAN is_success,
	_In_opt_ PR_STRING path
)
{
	SetDlgItemTextW (hwnd, IDC_DASH_UPDATE, L"Check for updates");
	EnableWindow (GetDlgItem (hwnd, IDC_DASH_UPDATE), TRUE);

	if (is_success && path)
	{
		_r_shell_showfile (&path->sr);
	}
	else
	{
		_r_show_message (hwnd, MB_OK | MB_ICONWARNING, L"Update", L"The download did not finish.");
	}

	if (path)
		_r_obj_dereference (path);
}

static VOID _dash_command_add (
	_In_ HWND hwnd
)
{
	RECT rc;
	POINT pt;
	HMENU hmenu;

	hmenu = CreatePopupMenu ();

	if (!hmenu)
		return;

	_r_menu_additem (hmenu, IDM_DASH_ADD_PRESET, L"Apex Legends and its launchers");
	_r_menu_additem (hmenu, IDM_DASH_ADD_BROWSE, L"Choose a program\u2026");

	if (GetWindowRect (GetDlgItem (hwnd, IDC_DASH_ADD), &rc))
	{
		pt.x = rc.left;
		pt.y = rc.bottom;
	}
	else
	{
		GetCursorPos (&pt);
	}

	// handled by the window, so the items can be reached without the menu
	_r_menu_popup (hmenu, hwnd, &pt, TRUE);

	DestroyMenu (hmenu);
}

static VOID _dash_command_remove (
	_In_ HWND hwnd
)
{
	PDASH_ROW row;
	LRESULT index;
	HWND hmain;

	index = SendDlgItemMessageW (hwnd, IDC_DASH_APPS, LB_GETCURSEL, 0, 0);

	if (index == LB_ERR)
		return;

	row = (PDASH_ROW)SendDlgItemMessageW (hwnd, IDC_DASH_APPS, LB_GETITEMDATA, (WPARAM)index, 0);

	if (!row || row == (PDASH_ROW)LB_ERR)
		return;

	hmain = _r_app_gethwnd ();

	// the app stays known, it just is not allowed anymore
	_app_setappinfobyhash (row->app_hash, INFO_IS_ENABLED, IntToPtr (FALSE));

	_app_listview_updateby_param (hmain, row->app_hash, PR_SETITEM_UPDATE, TRUE);

	_app_changefilters (hmain, TRUE, FALSE);

	_dash_loadapps (hwnd);
	_dash_refresh (hwnd);
}

static INT_PTR CALLBACK DashboardProc (
	_In_ HWND hwnd,
	_In_ UINT msg,
	_In_ WPARAM wparam,
	_In_ LPARAM lparam
)
{
	switch (msg)
	{
		case WM_INITDIALOG:
		{
			RECT rc;
			LONG icon_size;

			hdashboard = hwnd;

			dash.dpi = _r_dc_getwindowdpi (hwnd);
			dash.hot_id = 0;

			_app_ui_createfonts (&dash.fonts, dash.dpi);

			// creation order is the tab order
			_dash_addbutton (hwnd, IDM_TRAY_MODE_AUTO, L"Automatic", WS_GROUP);
			_dash_addbutton (hwnd, IDM_TRAY_MODE_GAMING, L"Always on", 0);
			_dash_addbutton (hwnd, IDM_TRAY_MODE_NORMAL, L"Off", 0);
			_dash_addbutton (hwnd, IDM_TRAY_HOTSPOT_CHK, L"This Wi-Fi network is a hotspot", WS_GROUP);
			_dash_addbutton (hwnd, IDC_DASH_ADD, L"Add app\u2026", WS_GROUP);
			_dash_addbutton (hwnd, IDC_DASH_REMOVE, L"Remove", 0);

			CreateWindowExW (
				0,
				WC_LISTBOXW,
				NULL,
				WS_CHILD | WS_TABSTOP | WS_VSCROLL | WS_GROUP | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_SORT | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
				0,
				0,
				0,
				0,
				hwnd,
				(HMENU)(INT_PTR)IDC_DASH_APPS,
				_r_sys_getimagebase (),
				NULL
			);

			_dash_addbutton (hwnd, IDC_DASH_ADVANCED, L"Advanced\u2026", WS_GROUP);
			_dash_addbutton (hwnd, IDC_DASH_UPDATE, L"Check for updates", 0);
			_dash_addbutton (hwnd, IDC_DASH_RESTORE, L"Restore access", 0);

			_dash_applytheme (hwnd);

			icon_size = _r_dc_getsystemmetrics (SM_CXSMICON, dash.dpi);

			_r_sys_loadicon (_r_sys_getimagebase (), MAKEINTRESOURCE (_app_getstateicon (INSTALL_ENABLED)), icon_size, &dash.hicon);

			if (dash.hicon)
				SendMessageW (hwnd, WM_SETICON, ICON_SMALL, (LPARAM)dash.hicon);

			SetRect (&rc, 0, 0, _dash_scale (DASH_WIDTH), _dash_scale (DASH_HEIGHT));

			AdjustWindowRectExForDpi (&rc, (ULONG)GetWindowLongPtrW (hwnd, GWL_STYLE), FALSE, (ULONG)GetWindowLongPtrW (hwnd, GWL_EXSTYLE), dash.dpi);

			SetWindowPos (hwnd, NULL, 0, 0, rc.right - rc.left, rc.bottom - rc.top, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);

			_r_wnd_center (hwnd, NULL);

			_dash_layout (hwnd);
			_dash_loadapps (hwnd);
			_dash_refresh (hwnd);

			SetTimer (hwnd, DASH_TIMER_USAGE, DASH_TIMER_USAGE_ELAPSE, NULL);

			return TRUE;
		}

		case WM_TIMER:
		{
			if (wparam != DASH_TIMER_USAGE)
				break;

			// only while something is on screen to show it on
			if (!IsWindowVisible (hwnd) || _r_wnd_isminimized (hwnd))
				break;

			_app_usage_sample ();

			InvalidateRect (hwnd, &dash.rc_usage, FALSE);

			break;
		}

		case WM_DESTROY:
		{
			KillTimer (hwnd, DASH_TIMER_USAGE);

			_dash_freerows (GetDlgItem (hwnd, IDC_DASH_APPS));

			_app_ui_destroyfonts (&dash.fonts);

			if (dash.hbrush_card)
			{
				DeleteObject (dash.hbrush_card);

				dash.hbrush_card = NULL;
			}

			if (dash.hicon)
			{
				DestroyIcon (dash.hicon);

				dash.hicon = NULL;
			}

			_r_obj_clearreference (&dash.network);

			hdashboard = NULL;

			break;
		}

		case WM_CLOSE:
		{
			DestroyWindow (hwnd);
			return TRUE;
		}

		case WM_SIZE:
		{
			_dash_layout (hwnd);

			RedrawWindow (hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);

			break;
		}

		case WM_GETMINMAXINFO:
		{
			LPMINMAXINFO info = (LPMINMAXINFO)lparam;
			RECT rc;

			if (!dash.dpi)
				break;

			SetRect (&rc, 0, 0, _dash_scale (DASH_WIDTH - 40), _dash_scale (DASH_HEIGHT - 120));

			AdjustWindowRectExForDpi (&rc, (ULONG)GetWindowLongPtrW (hwnd, GWL_STYLE), FALSE, (ULONG)GetWindowLongPtrW (hwnd, GWL_EXSTYLE), dash.dpi);

			info->ptMinTrackSize.x = rc.right - rc.left;
			info->ptMinTrackSize.y = rc.bottom - rc.top;

			return TRUE;
		}

		case WM_DPICHANGED:
		{
			LPCRECT rc = (LPCRECT)lparam;

			dash.dpi = HIWORD (wparam);

			_app_ui_destroyfonts (&dash.fonts);
			_app_ui_createfonts (&dash.fonts, dash.dpi);

			SendDlgItemMessageW (hwnd, IDC_DASH_APPS, LB_SETITEMHEIGHT, 0, _dash_scale (DASH_ROW_HEIGHT));

			SetWindowPos (hwnd, NULL, rc->left, rc->top, rc->right - rc->left, rc->bottom - rc->top, SWP_NOZORDER | SWP_NOACTIVATE);

			_dash_layout (hwnd);
			_dash_loadapps (hwnd);

			RedrawWindow (hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);

			break;
		}

		case WM_SETTINGCHANGE:
		case WM_SYSCOLORCHANGE:
		case WM_THEMECHANGED:
		{
			_dash_applytheme (hwnd);

			RedrawWindow (hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN);

			break;
		}

		case WM_ACTIVATE:
		{
			// allowed apps can also be changed in the advanced window
			if (LOWORD (wparam) != WA_INACTIVE)
			{
				_dash_loadapps (hwnd);
				_dash_refresh (hwnd);
			}

			break;
		}

		case WM_DASHBOARD_UPDATE:
		{
			_dash_refresh (hwnd);
			return TRUE;
		}

		case WM_UPDATE_RESULT:
		{
			_dash_update_result (hwnd, (PUPDATE_INFO)lparam);
			return TRUE;
		}

		case WM_UPDATE_DOWNLOADED:
		{
			_dash_update_downloaded (hwnd, !!wparam, (PR_STRING)lparam);
			return TRUE;
		}

		case WM_ERASEBKGND:
		{
			SetWindowLongPtrW (hwnd, DWLP_MSGRESULT, TRUE);
			return TRUE;
		}

		case WM_PAINT:
		{
			PAINTSTRUCT ps;
			HPAINTBUFFER hbuffer;
			HDC hdc_buffer;
			HDC hdc;
			RECT rc;

			hdc = BeginPaint (hwnd, &ps);

			if (!hdc)
				break;

			GetClientRect (hwnd, &rc);

			hbuffer = BeginBufferedPaint (hdc, &rc, BPBF_COMPATIBLEBITMAP, NULL, &hdc_buffer);

			if (hbuffer)
			{
				_dash_paint (hwnd, hdc_buffer);

				EndBufferedPaint (hbuffer, TRUE);
			}
			else
			{
				_dash_paint (hwnd, hdc);
			}

			EndPaint (hwnd, &ps);

			return TRUE;
		}

		case WM_MEASUREITEM:
		{
			LPMEASUREITEMSTRUCT mis = (LPMEASUREITEMSTRUCT)lparam;

			if (mis->CtlType != ODT_LISTBOX)
				break;

			mis->itemHeight = _dash_scale (DASH_ROW_HEIGHT);

			return TRUE;
		}

		case WM_DRAWITEM:
		{
			LPDRAWITEMSTRUCT dis = (LPDRAWITEMSTRUCT)lparam;

			if (dis->CtlType == ODT_LISTBOX)
			{
				_dash_drawrow (dis);
			}
			else
			{
				_dash_drawbutton (dis);
			}

			return TRUE;
		}

		case WM_CTLCOLORLISTBOX:
		{
			return (INT_PTR)dash.hbrush_card;
		}

		case WM_COMMAND:
		{
			INT ctrl_id = LOWORD (wparam);

			switch (ctrl_id)
			{
				case IDCANCEL:
				{
					DestroyWindow (hwnd);
					break;
				}

				case IDOK:
				{
					HWND hfocus;

					// enter presses the focused button, like space does
					hfocus = GetFocus ();

					if (hfocus && GetParent (hfocus) == hwnd && hfocus != GetDlgItem (hwnd, IDC_DASH_APPS))
						SendMessageW (hfocus, BM_CLICK, 0, 0);

					break;
				}

				// these are handled by the main window, like the same items of the tray menu
				case IDM_TRAY_MODE_AUTO:
				case IDM_TRAY_MODE_GAMING:
				case IDM_TRAY_MODE_NORMAL:
				case IDM_TRAY_HOTSPOT_CHK:
				{
					SendMessageW (_r_app_gethwnd (), WM_COMMAND, MAKEWPARAM (ctrl_id, 0), 0);

					_dash_refresh (hwnd);

					break;
				}

				case IDC_DASH_RESTORE:
				{
					SendMessageW (_r_app_gethwnd (), WM_COMMAND, MAKEWPARAM (IDM_TRAY_MODE_NORMAL, 0), 0);

					_dash_refresh (hwnd);

					break;
				}

				case IDC_DASH_ADVANCED:
				{
					SendMessageW (_r_app_gethwnd (), WM_COMMAND, MAKEWPARAM (IDM_TRAY_ADVANCED, 0), 0);
					break;
				}

				case IDC_DASH_UPDATE:
				{
					_dash_command_update (hwnd);
					break;
				}

				case IDC_DASH_ADD:
				{
					_dash_command_add (hwnd);
					break;
				}

				case IDM_DASH_ADD_PRESET:
				{
					_dash_command_preset (hwnd);
					break;
				}

				case IDM_DASH_ADD_BROWSE:
				{
					_dash_command_browse (hwnd);
					break;
				}

				case IDC_DASH_REMOVE:
				{
					_dash_command_remove (hwnd);
					break;
				}

				case IDC_DASH_APPS:
				{
					if (HIWORD (wparam) == LBN_SELCHANGE || HIWORD (wparam) == LBN_SELCANCEL)
						EnableWindow (GetDlgItem (hwnd, IDC_DASH_REMOVE), SendDlgItemMessageW (hwnd, IDC_DASH_APPS, LB_GETCURSEL, 0, 0) != LB_ERR);

					break;
				}
			}

			return TRUE;
		}
	}

	return FALSE;
}

VOID _app_dashboard_show ()
{
	if (!hdashboard)
	{
		_r_wnd_createwindow (_r_sys_getimagebase (), MAKEINTRESOURCE (IDD_DASHBOARD), NULL, &DashboardProc, NULL);

		if (!hdashboard)
			return;
	}

	ShowWindow (hdashboard, _r_wnd_isminimized (hdashboard) ? SW_RESTORE : SW_SHOW);

	SetForegroundWindow (hdashboard);
}

VOID _app_dashboard_update ()
{
	HWND hwnd;

	hwnd = hdashboard;

	// may be called from the filters thread
	if (hwnd)
		PostMessageW (hwnd, WM_DASHBOARD_UPDATE, 0, 0);
}

VOID _app_dashboard_destroy ()
{
	if (hdashboard)
		DestroyWindow (hdashboard);
}
