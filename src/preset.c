// Hotspot Gaming Firewall
// Copyright (c) 2026 Dr0Rick

#include "global.h"

#define PRESET_VDF_LENGTH_MAX (1024 * 1024)

static VOID _app_preset_dereferenceitem (
	_In_ PVOID entry
)
{
	PITEM_PRESET ptr_item;

	ptr_item = entry;

	if (ptr_item->path)
		_r_obj_dereference (ptr_item->path);
}

// registry values are not consistent about the trailing backslash
static PR_STRING _app_preset_combinepath (
	_In_ PR_STRINGREF directory,
	_In_ LPCWSTR file_name
)
{
	INT length;

	length = (INT)_r_str_getlength2 (directory);

	if (_r_str_isendsswith2 (directory, L"\\", TRUE))
		return _r_format_string (L"%.*s%s", length, directory->buffer, file_name);

	return _r_format_string (L"%.*s\\%s", length, directory->buffer, file_name);
}

static BOOLEAN _app_preset_isfound (
	_In_ PR_LIST list,
	_In_ PR_STRING path
)
{
	PITEM_PRESET ptr_item;

	for (ULONG_PTR i = 0; i < _r_obj_getlistsize (list); i++)
	{
		ptr_item = _r_obj_getlistitem (list, i);

		if (_r_str_isequal (&ptr_item->path->sr, &path->sr, TRUE))
			return TRUE;
	}

	return FALSE;
}

// the registry values and steam's library file can name any path, and looking at a
// network path would make this elevated process log on to that server
static BOOLEAN _app_preset_islocalpath (
	_In_ PR_STRINGREF path
)
{
	WCHAR root[4];
	ULONG type;
	WCHAR chr;

	if (_r_str_getlength2 (path) < 4)
		return FALSE;

	chr = path->buffer[0];

	if (!((chr >= L'a' && chr <= L'z') || (chr >= L'A' && chr <= L'Z')))
		return FALSE;

	if (path->buffer[1] != L':' || path->buffer[2] != L'\\')
		return FALSE;

	root[0] = chr;
	root[1] = L':';
	root[2] = L'\\';
	root[3] = UNICODE_NULL;

	type = GetDriveTypeW (root);

	return (type == DRIVE_FIXED || type == DRIVE_REMOVABLE);
}

// nothing is added unless it is on disk right now
static BOOLEAN _app_preset_additem (
	_Inout_ PR_LIST list,
	_In_opt_ PR_STRING path,
	_In_ LPCWSTR label
)
{
	PITEM_PRESET ptr_item;

	if (_r_obj_isstringempty (path))
		return FALSE;

	if (!_app_preset_islocalpath (&path->sr))
		return FALSE;

	if (!_r_fs_exists (&path->sr) || _r_fs_isdirectory (&path->sr))
		return FALSE;

	if (_app_preset_isfound (list, path))
		return FALSE;

	ptr_item = _r_obj_allocate (sizeof (ITEM_PRESET), &_app_preset_dereferenceitem);

	ptr_item->path = _r_obj_reference (path);
	ptr_item->label = label;

	_r_obj_addlistitem (list, ptr_item);

	return TRUE;
}

static BOOLEAN _app_preset_addfile (
	_Inout_ PR_LIST list,
	_In_ PR_STRINGREF directory,
	_In_ LPCWSTR file_name,
	_In_ LPCWSTR label
)
{
	PR_STRING path;
	BOOLEAN is_added;

	path = _app_preset_combinepath (directory, file_name);

	if (!path)
		return FALSE;

	is_added = _app_preset_additem (list, path, label);

	_r_obj_dereference (path);

	return is_added;
}

_Ret_maybenull_
static PR_STRING _app_preset_getregstring (
	_In_ HANDLE hroot,
	_In_ LPWSTR key_path,
	_In_opt_ LPWSTR value_name
)
{
	R_STRINGREF charset_sr;
	R_STRINGREF value_sr;
	HANDLE hkey;
	PR_STRING string;
	PR_STRING expanded;
	ULONG type;
	NTSTATUS status;

	status = _r_reg_openkey (hroot, key_path, 0, KEY_READ, &hkey);

	if (!NT_SUCCESS (status))
		return NULL;

	status = _r_reg_querystring (hkey, value_name, &string, &type);

	NtClose (hkey);

	if (!NT_SUCCESS (status))
		return NULL;

	if (type == REG_EXPAND_SZ)
	{
		status = _r_str_environmentexpandstring (NULL, &string->sr, &expanded);

		if (NT_SUCCESS (status))
			_r_obj_movereference (&string, expanded);
	}

	// service image paths come quoted
	_r_obj_initializestringref (&charset_sr, L"\" ");
	_r_obj_initializestringref2 (&value_sr, &string->sr);

	_r_str_trimstring (&value_sr, &charset_sr, 0);

	if (_r_str_isstartswith2 (&value_sr, L"\\??\\", TRUE))
		_r_str_skiplength (&value_sr, 4 * sizeof (WCHAR));

	if (value_sr.length != string->sr.length)
		_r_obj_movereference (&string, _r_obj_createstring2 (&value_sr));

	if (_r_obj_isstringempty (string))
	{
		_r_obj_clearreference (&string);

		return NULL;
	}

	// steam writes its own path with forward slashes
	for (ULONG_PTR i = 0; i < _r_str_getlength2 (&string->sr); i++)
	{
		if (string->buffer[i] == L'/')
			string->buffer[i] = L'\\';
	}

	return string;
}

// the game, and the launcher that starts the anti-cheat with it
static VOID _app_preset_scangamedirectory (
	_Inout_ PR_LIST list,
	_In_ PR_STRINGREF directory
)
{
	_app_preset_addfile (list, directory, L"r5apex_dx12.exe", L"Apex Legends");
	_app_preset_addfile (list, directory, L"r5apex.exe", L"Apex Legends");
	_app_preset_addfile (list, directory, L"EAAntiCheat.GameServiceLauncher.exe", L"Anti-cheat");
}

static VOID _app_preset_scanapexinstall (
	_Inout_ PR_LIST list
)
{
	PR_STRING directory;

	directory = _app_preset_getregstring (HKEY_LOCAL_MACHINE, L"SOFTWARE\\Respawn\\Apex", L"Install Dir");

	if (!directory)
		return;

	_app_preset_scangamedirectory (list, &directory->sr);

	_r_obj_dereference (directory);
}

static VOID _app_preset_scaneaapp (
	_Inout_ PR_LIST list
)
{
	static LPWSTR values[] = {L"DesktopAppPath", L"LauncherAppPath", L"ClientPath"};

	// the client is several processes: the service and the helpers sign in and start the game,
	// and the browser subprocess is what the login page runs in
	static LPCWSTR helpers[] = {
		L"EA Desktop\\EABackgroundService.exe",
		L"EA Desktop\\EALocalHostSvc.exe",
		L"EA Desktop\\EALaunchHelper.exe",
		L"EA Desktop\\EACefSubProcess.exe",
	};

	PR_STRING path;
	PR_STRING directory;

	for (ULONG_PTR i = 0; i < RTL_NUMBER_OF (values); i++)
	{
		path = _app_preset_getregstring (HKEY_LOCAL_MACHINE, L"SOFTWARE\\Electronic Arts\\EA Desktop", values[i]);

		if (!path)
			continue;

		_app_preset_additem (list, path, L"EA app");

		_r_obj_dereference (path);
	}

	directory = _app_preset_getregstring (HKEY_LOCAL_MACHINE, L"SOFTWARE\\Electronic Arts\\EA Desktop", L"InstallLocation");

	if (directory)
	{
		for (ULONG_PTR i = 0; i < RTL_NUMBER_OF (helpers); i++)
			_app_preset_addfile (list, &directory->sr, helpers[i], L"EA app (helper)");

		_r_obj_dereference (directory);
	}
}

static VOID _app_preset_scananticheat (
	_Inout_ PR_LIST list
)
{
	static LPWSTR services[] = {
		L"System\\CurrentControlSet\\Services\\EasyAntiCheat_EOS",
		L"System\\CurrentControlSet\\Services\\EasyAntiCheat",
		L"System\\CurrentControlSet\\Services\\EAAntiCheatService",
	};

	PR_STRING path;

	for (ULONG_PTR i = 0; i < RTL_NUMBER_OF (services); i++)
	{
		path = _app_preset_getregstring (HKEY_LOCAL_MACHINE, services[i], L"ImagePath");

		if (!path)
			continue;

		// one of these is a driver; only the user-mode services make connections
		if (_r_str_isendsswith2 (&path->sr, L".exe", TRUE))
			_app_preset_additem (list, path, L"Anti-cheat");

		_r_obj_dereference (path);
	}
}

// "path"		"D:\\SteamLibrary"
static PR_STRING _app_preset_vdfunescape (
	_In_ PR_STRINGREF value
)
{
	R_STRINGBUILDER sb;
	ULONG_PTR length;
	ULONG_PTR i;

	length = _r_str_getlength2 (value);

	_r_obj_initializestringbuilder (&sb, value->length);

	for (i = 0; i < length; i++)
	{
		if (value->buffer[i] == L'\\' && i + 1 < length && value->buffer[i + 1] == L'\\')
			i += 1;

		_r_obj_appendstringbuilder_ex (&sb, &value->buffer[i], sizeof (WCHAR));
	}

	return _r_obj_finalstringbuilder (&sb);
}

static VOID _app_preset_scansteamlibrary (
	_Inout_ PR_LIST list,
	_In_ PR_STRINGREF library
)
{
	PR_STRING directory;

	directory = _app_preset_combinepath (library, L"steamapps\\common\\Apex Legends");

	if (!directory)
		return;

	if (_r_fs_exists (&directory->sr))
		_app_preset_scangamedirectory (list, &directory->sr);

	_r_obj_dereference (directory);
}

// walks the "path" values of steamapps\libraryfolders.vdf
static VOID _app_preset_scansteamlibraries (
	_Inout_ PR_LIST list,
	_In_ PR_STRINGREF steam_directory
)
{
	R_STRINGREF remaining_sr;
	R_STRINGREF value_sr;
	PR_STRING vdf_path;
	PR_BYTE bytes;
	PR_STRING content;
	PR_STRING library;
	HANDLE hfile;
	LONG64 size;
	ULONG_PTR index;
	ULONG_PTR length;
	NTSTATUS status;

	if (!_app_preset_islocalpath (steam_directory))
		return;

	_app_preset_scansteamlibrary (list, steam_directory);

	vdf_path = _app_preset_combinepath (steam_directory, L"steamapps\\libraryfolders.vdf");

	if (!vdf_path)
		return;

	status = _r_fs_openfile (&vdf_path->sr, GENERIC_READ, FILE_SHARE_READ, 0, FALSE, &hfile);

	_r_obj_dereference (vdf_path);

	if (!NT_SUCCESS (status))
		return;

	// the size is looked at before anything is read into memory
	status = _r_fs_getsize2 (NULL, hfile, &size);

	if (!NT_SUCCESS (status) || size <= 0 || size > PRESET_VDF_LENGTH_MAX)
	{
		NtClose (hfile);

		return;
	}

	status = _r_fs_readbytes (hfile, &bytes);

	NtClose (hfile);

	if (!NT_SUCCESS (status))
		return;

	// the file is utf-8, a library can sit under a folder with any name
	status = _r_str_utf8toutf16 (&bytes->sr, &content);

	_r_obj_dereference (bytes);

	if (!NT_SUCCESS (status))
		return;

	_r_obj_initializestringref2 (&remaining_sr, &content->sr);

	while (TRUE)
	{
		index = _r_str_findstring2 (&remaining_sr, L"\"path\"", TRUE);

		if (index == SIZE_MAX)
			break;

		_r_str_skiplength (&remaining_sr, (index + 6) * sizeof (WCHAR));

		// the value is the next quoted run on the same line
		index = _r_str_findchar (&remaining_sr, L'"', FALSE);

		if (index == SIZE_MAX)
			break;

		_r_str_skiplength (&remaining_sr, (index + 1) * sizeof (WCHAR));

		length = _r_str_findchar (&remaining_sr, L'"', FALSE);

		if (length == SIZE_MAX)
			break;

		_r_obj_initializestringref_ex (&value_sr, remaining_sr.buffer, length * sizeof (WCHAR));

		library = _app_preset_vdfunescape (&value_sr);

		if (!_r_obj_isstringempty (library))
			_app_preset_scansteamlibrary (list, &library->sr);

		if (library)
			_r_obj_dereference (library);

		_r_str_skiplength (&remaining_sr, (length + 1) * sizeof (WCHAR));
	}

	_r_obj_dereference (content);
}

static VOID _app_preset_scansteam (
	_Inout_ PR_LIST list
)
{
	static LPCWSTR helpers[] = {
		L"bin\\cef\\cef.win64\\steamwebhelper.exe",
		L"bin\\cef\\cef.win7x64\\steamwebhelper.exe",
	};

	PR_STRING directory;
	ULONG_PTR count;

	directory = _app_preset_getregstring (HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"InstallPath");

	if (!directory)
		directory = _app_preset_getregstring (HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath");

	if (!directory)
		return;

	count = _r_obj_getlistsize (list);

	_app_preset_scansteamlibraries (list, &directory->sr);

	// Steam itself is only allowed when a Steam copy of the game was found
	if (_r_obj_getlistsize (list) != count)
	{
		_app_preset_addfile (list, &directory->sr, L"steam.exe", L"Steam");

		for (ULONG_PTR i = 0; i < RTL_NUMBER_OF (helpers); i++)
			_app_preset_addfile (list, &directory->sr, helpers[i], L"Steam (web helper)");
	}

	_r_obj_dereference (directory);
}

_Ret_maybenull_
PR_LIST _app_preset_scanapex ()
{
	PR_LIST list;

	list = _r_obj_createlist (8, &_r_obj_dereference);

	_app_preset_scanapexinstall (list);
	_app_preset_scansteam (list);
	_app_preset_scaneaapp (list);
	_app_preset_scananticheat (list);

	if (!_r_obj_getlistsize (list))
	{
		_r_obj_dereference (list);

		return NULL;
	}

	return list;
}

PR_STRING _app_preset_format (
	_In_ PR_LIST list
)
{
	R_STRINGBUILDER sb;
	PITEM_PRESET ptr_item;

	_r_obj_initializestringbuilder (&sb, 512);

	for (ULONG_PTR i = 0; i < _r_obj_getlistsize (list); i++)
	{
		ptr_item = _r_obj_getlistitem (list, i);

		_r_obj_appendstringbuilderformat (&sb, L"%s \u2014 %s\r\n", ptr_item->label, ptr_item->path->buffer);
	}

	return _r_obj_finalstringbuilder (&sb);
}

ULONG_PTR _app_preset_add (
	_In_ HWND hwnd,
	_In_ PR_LIST list
)
{
	PITEM_PRESET ptr_item;
	ULONG_PTR app_hash;
	ULONG_PTR count = 0;
	BOOLEAN is_enabled;

	for (ULONG_PTR i = 0; i < _r_obj_getlistsize (list); i++)
	{
		ptr_item = _r_obj_getlistitem (list, i);

		// an application that is already on the list comes back with its own hash
		app_hash = _app_addapplication (hwnd, DATA_UNKNOWN, ptr_item->path, NULL, NULL);

		if (!app_hash)
			continue;

		if (!_app_getappinfobyhash (app_hash, INFO_IS_ENABLED, &is_enabled, sizeof (is_enabled)))
			is_enabled = FALSE;

		if (is_enabled)
			continue;

		_app_setappinfobyhash (app_hash, INFO_IS_ENABLED, IntToPtr (TRUE));

		_app_listview_updateby_param (hwnd, app_hash, PR_SETITEM_UPDATE, TRUE);

		count += 1;
	}

	if (count)
		_app_changefilters (hwnd, TRUE, FALSE);

	return count;
}
