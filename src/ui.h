// Hotspot Gaming Firewall
// Copyright (c) 2026 Dr0Rick

#pragma once

typedef struct _UI_THEME
{
	COLORREF window;
	COLORREF card;
	COLORREF border;
	COLORREF text;
	COLORREF text_secondary;
	COLORREF accent;
	COLORREF accent_text;
	COLORREF good;
	COLORREF warn;
	COLORREF neutral;
	COLORREF control;
	COLORREF control_hot;
	COLORREF control_text;

	BOOLEAN is_dark;
	BOOLEAN is_contrast;
} UI_THEME, *PUI_THEME;

typedef struct _UI_FONTS
{
	HFONT caption;
	HFONT body;
	HFONT strong;
	HFONT title;
	HFONT icon;
	HFONT icon_large;
} UI_FONTS, *PUI_FONTS;

// segoe mdl2 assets
#define UI_GLYPH_SHIELD L"\uE83D"
#define UI_GLYPH_WIFI L"\uE701"
#define UI_GLYPH_GLOBE L"\uE774"
#define UI_GLYPH_DATA L"\uE9D9"

VOID _app_ui_gettheme (
	_Out_ PUI_THEME theme
);

VOID _app_ui_createfonts (
	_Out_ PUI_FONTS fonts,
	_In_ LONG dpi_value
);

VOID _app_ui_destroyfonts (
	_Inout_ PUI_FONTS fonts
);

VOID _app_ui_drawtext (
	_In_ HDC hdc,
	_In_ HFONT hfont,
	_In_ COLORREF clr,
	_In_ LPCWSTR text,
	_Inout_ LPRECT rect,
	_In_ ULONG format
);

VOID _app_ui_drawcard (
	_In_ HDC hdc,
	_In_ LPCRECT rect,
	_In_ LONG radius,
	_In_ COLORREF fill,
	_In_ COLORREF border
);

VOID _app_ui_drawroundrect (
	_In_ HDC hdc,
	_In_ LPCRECT rect,
	_In_ LONG radius,
	_In_ COLORREF back,
	_In_ COLORREF fill,
	_In_ COLORREF border
);

VOID _app_ui_drawswitch (
	_In_ HDC hdc,
	_In_ LPCRECT rect,
	_In_ COLORREF back,
	_In_ PUI_THEME theme,
	_In_ BOOLEAN is_on,
	_In_ BOOLEAN is_enabled
);

VOID _app_ui_drawfocus (
	_In_ HDC hdc,
	_In_ LPCRECT rect,
	_In_ LONG radius,
	_In_ LONG width,
	_In_ COLORREF clr
);
