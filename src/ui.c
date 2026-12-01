// Hotspot Gaming Firewall
// Copyright (c) 2026 Dr0Rick

#include "global.h"

// small shapes are drawn this many times larger and scaled down, gdi has no antialiasing
#define UI_SCALE 4

typedef struct _UI_SHAPE
{
	HDC hdc;
	HBITMAP hbitmap;
	HGDIOBJ hold;
	LONG width;
	LONG height;
} UI_SHAPE, *PUI_SHAPE;

static BOOLEAN _app_ui_ishighcontrast ()
{
	HIGHCONTRASTW hc = {0};

	hc.cbSize = sizeof (hc);

	if (!SystemParametersInfoW (SPI_GETHIGHCONTRAST, sizeof (hc), &hc, 0))
		return FALSE;

	return !!(hc.dwFlags & HCF_HIGHCONTRASTON);
}

VOID _app_ui_gettheme (
	_Out_ PUI_THEME theme
)
{
	RtlZeroMemory (theme, sizeof (UI_THEME));

	if (_app_ui_ishighcontrast ())
	{
		theme->is_contrast = TRUE;

		theme->window = GetSysColor (COLOR_WINDOW);
		theme->card = GetSysColor (COLOR_WINDOW);
		theme->border = GetSysColor (COLOR_WINDOWTEXT);
		theme->text = GetSysColor (COLOR_WINDOWTEXT);
		theme->text_secondary = GetSysColor (COLOR_WINDOWTEXT);
		theme->accent = GetSysColor (COLOR_HIGHLIGHT);
		theme->accent_text = GetSysColor (COLOR_HIGHLIGHTTEXT);
		theme->good = GetSysColor (COLOR_WINDOWTEXT);
		theme->warn = GetSysColor (COLOR_WINDOWTEXT);
		theme->neutral = GetSysColor (COLOR_WINDOWTEXT);
		theme->control = GetSysColor (COLOR_BTNFACE);
		theme->control_hot = GetSysColor (COLOR_BTNFACE);
		theme->control_text = GetSysColor (COLOR_BTNTEXT);

		return;
	}

	theme->is_dark = _r_theme_isenabled ();

	if (theme->is_dark)
	{
		theme->window = RGB (32, 32, 32);
		theme->card = RGB (43, 43, 43);
		theme->border = RGB (61, 61, 61);
		theme->text = RGB (255, 255, 255);
		theme->text_secondary = RGB (200, 200, 200);
		theme->accent = RGB (76, 194, 255);
		theme->accent_text = RGB (0, 0, 0);
		theme->good = RGB (108, 203, 95);
		theme->warn = RGB (252, 225, 0);
		theme->neutral = RGB (154, 154, 154);
		theme->control = RGB (55, 55, 55);
		theme->control_hot = RGB (68, 68, 68);
		theme->control_text = RGB (255, 255, 255);
	}
	else
	{
		theme->window = RGB (243, 243, 243);
		theme->card = RGB (255, 255, 255);
		theme->border = RGB (224, 224, 224);
		theme->text = RGB (27, 27, 27);
		theme->text_secondary = RGB (92, 92, 92);
		theme->accent = RGB (0, 95, 184);
		theme->accent_text = RGB (255, 255, 255);
		theme->good = RGB (15, 123, 15);
		theme->warn = RGB (157, 93, 0);
		theme->neutral = RGB (118, 118, 118);
		theme->control = RGB (251, 251, 251);
		theme->control_hot = RGB (238, 238, 238);
		theme->control_text = RGB (27, 27, 27);
	}
}

static HFONT _app_ui_createfont (
	_In_ LPCWSTR face,
	_In_ LONG size,
	_In_ LONG weight,
	_In_ LONG dpi_value
)
{
	LOGFONTW lf = {0};

	lf.lfHeight = -_r_dc_getdpi (size, dpi_value);
	lf.lfWeight = weight;
	lf.lfCharSet = DEFAULT_CHARSET;
	lf.lfQuality = CLEARTYPE_QUALITY;

	_r_str_copy (lf.lfFaceName, RTL_NUMBER_OF (lf.lfFaceName), face);

	return CreateFontIndirectW (&lf);
}

VOID _app_ui_createfonts (
	_Out_ PUI_FONTS fonts,
	_In_ LONG dpi_value
)
{
	LPCWSTR face_text = L"Segoe UI";
	LPCWSTR face_display = L"Segoe UI";

	// the variable faces ship with windows 11 only
	if (_r_sys_isosversiongreaterorequal (WINDOWS_11))
	{
		face_text = L"Segoe UI Variable Text";
		face_display = L"Segoe UI Variable Display";
	}

	fonts->caption = _app_ui_createfont (face_text, 12, FW_NORMAL, dpi_value);
	fonts->body = _app_ui_createfont (face_text, 14, FW_NORMAL, dpi_value);
	fonts->strong = _app_ui_createfont (face_text, 14, FW_SEMIBOLD, dpi_value);
	fonts->title = _app_ui_createfont (face_display, 24, FW_SEMIBOLD, dpi_value);
	fonts->icon = _app_ui_createfont (L"Segoe MDL2 Assets", 16, FW_NORMAL, dpi_value);
	fonts->icon_large = _app_ui_createfont (L"Segoe MDL2 Assets", 20, FW_NORMAL, dpi_value);
}

VOID _app_ui_destroyfonts (
	_Inout_ PUI_FONTS fonts
)
{
	HFONT *list = (HFONT *)fonts;

	for (ULONG_PTR i = 0; i < sizeof (UI_FONTS) / sizeof (HFONT); i++)
	{
		if (list[i])
			DeleteObject (list[i]);
	}

	RtlZeroMemory (fonts, sizeof (UI_FONTS));
}

VOID _app_ui_drawtext (
	_In_ HDC hdc,
	_In_ HFONT hfont,
	_In_ COLORREF clr,
	_In_ LPCWSTR text,
	_Inout_ LPRECT rect,
	_In_ ULONG format
)
{
	HGDIOBJ hold;

	hold = SelectObject (hdc, hfont);

	SetBkMode (hdc, TRANSPARENT);
	SetTextColor (hdc, clr);

	DrawTextW (hdc, text, -1, rect, format | DT_NOPREFIX);

	SelectObject (hdc, hold);
}

VOID _app_ui_drawcard (
	_In_ HDC hdc,
	_In_ LPCRECT rect,
	_In_ LONG radius,
	_In_ COLORREF fill,
	_In_ COLORREF border
)
{
	HGDIOBJ hold_pen;
	HGDIOBJ hold_brush;
	HPEN hpen;

	hpen = CreatePen (PS_SOLID, 1, border);

	hold_pen = SelectObject (hdc, hpen);
	hold_brush = SelectObject (hdc, GetStockObject (DC_BRUSH));

	SetDCBrushColor (hdc, fill);

	RoundRect (hdc, rect->left, rect->top, rect->right, rect->bottom, radius * 2, radius * 2);

	SelectObject (hdc, hold_brush);
	SelectObject (hdc, hold_pen);

	DeleteObject (hpen);
}

static BOOLEAN _app_ui_beginshape (
	_Out_ PUI_SHAPE shape,
	_In_ HDC hdc,
	_In_ LPCRECT rect,
	_In_ COLORREF back
)
{
	RECT rc;

	RtlZeroMemory (shape, sizeof (UI_SHAPE));

	shape->width = (rect->right - rect->left) * UI_SCALE;
	shape->height = (rect->bottom - rect->top) * UI_SCALE;

	if (shape->width <= 0 || shape->height <= 0)
		return FALSE;

	shape->hdc = CreateCompatibleDC (hdc);

	if (!shape->hdc)
		return FALSE;

	shape->hbitmap = CreateCompatibleBitmap (hdc, shape->width, shape->height);

	if (!shape->hbitmap)
	{
		DeleteDC (shape->hdc);

		return FALSE;
	}

	shape->hold = SelectObject (shape->hdc, shape->hbitmap);

	SetRect (&rc, 0, 0, shape->width, shape->height);

	SetDCBrushColor (shape->hdc, back);
	FillRect (shape->hdc, &rc, GetStockObject (DC_BRUSH));

	return TRUE;
}

static VOID _app_ui_endshape (
	_In_ PUI_SHAPE shape,
	_In_ HDC hdc,
	_In_ LPCRECT rect
)
{
	SetStretchBltMode (hdc, HALFTONE);
	SetBrushOrgEx (hdc, 0, 0, NULL);

	StretchBlt (
		hdc,
		rect->left,
		rect->top,
		rect->right - rect->left,
		rect->bottom - rect->top,
		shape->hdc,
		0,
		0,
		shape->width,
		shape->height,
		SRCCOPY
	);

	SelectObject (shape->hdc, shape->hold);

	DeleteObject (shape->hbitmap);
	DeleteDC (shape->hdc);
}

// coordinates are in the enlarged space
static VOID _app_ui_shape (
	_In_ HDC hdc,
	_In_ LONG left,
	_In_ LONG top,
	_In_ LONG right,
	_In_ LONG bottom,
	_In_ LONG diameter,
	_In_ COLORREF fill,
	_In_ COLORREF border
)
{
	HGDIOBJ hold_pen;
	HGDIOBJ hold_brush;
	HPEN hpen;

	hpen = CreatePen (PS_INSIDEFRAME, UI_SCALE, border);

	hold_pen = SelectObject (hdc, hpen);
	hold_brush = SelectObject (hdc, GetStockObject (DC_BRUSH));

	SetDCBrushColor (hdc, fill);

	RoundRect (hdc, left, top, right, bottom, diameter, diameter);

	SelectObject (hdc, hold_brush);
	SelectObject (hdc, hold_pen);

	DeleteObject (hpen);
}

VOID _app_ui_drawroundrect (
	_In_ HDC hdc,
	_In_ LPCRECT rect,
	_In_ LONG radius,
	_In_ COLORREF back,
	_In_ COLORREF fill,
	_In_ COLORREF border
)
{
	UI_SHAPE shape;

	if (!_app_ui_beginshape (&shape, hdc, rect, back))
		return;

	_app_ui_shape (shape.hdc, 0, 0, shape.width, shape.height, radius * 2 * UI_SCALE, fill, border);

	_app_ui_endshape (&shape, hdc, rect);
}

VOID _app_ui_drawswitch (
	_In_ HDC hdc,
	_In_ LPCRECT rect,
	_In_ COLORREF back,
	_In_ PUI_THEME theme,
	_In_ BOOLEAN is_on,
	_In_ BOOLEAN is_enabled
)
{
	UI_SHAPE shape;
	COLORREF track_fill;
	COLORREF track_border;
	COLORREF knob;
	LONG margin;
	LONG size;
	LONG left;

	if (!_app_ui_beginshape (&shape, hdc, rect, back))
		return;

	if (!is_enabled)
	{
		track_fill = back;
		track_border = theme->border;
		knob = theme->border;
	}
	else if (is_on)
	{
		track_fill = theme->accent;
		track_border = theme->accent;
		knob = theme->accent_text;
	}
	else
	{
		track_fill = back;
		track_border = theme->neutral;
		knob = theme->neutral;
	}

	_app_ui_shape (shape.hdc, 0, 0, shape.width, shape.height, shape.height, track_fill, track_border);

	margin = shape.height / 4;
	size = shape.height - (margin * 2);
	left = (is_on && is_enabled) ? shape.width - margin - size : margin;

	_app_ui_shape (shape.hdc, left, margin, left + size, margin + size, size, knob, knob);

	_app_ui_endshape (&shape, hdc, rect);
}

VOID _app_ui_drawfocus (
	_In_ HDC hdc,
	_In_ LPCRECT rect,
	_In_ LONG radius,
	_In_ LONG width,
	_In_ COLORREF clr
)
{
	HGDIOBJ hold_pen;
	HGDIOBJ hold_brush;
	HPEN hpen;

	hpen = CreatePen (PS_INSIDEFRAME, width, clr);

	hold_pen = SelectObject (hdc, hpen);
	hold_brush = SelectObject (hdc, GetStockObject (NULL_BRUSH));

	RoundRect (hdc, rect->left, rect->top, rect->right, rect->bottom, radius * 2, radius * 2);

	SelectObject (hdc, hold_brush);
	SelectObject (hdc, hold_pen);

	DeleteObject (hpen);
}
