// Hotspot Gaming Firewall
// Copyright (c) 2026 Dr0Rick

#include "global.h"

// the only part of the program that talks to the network, and only when asked
// (DECISIONS.md D15)

#define UPDATE_RELEASE_URL L"https://api.github.com/repos/Dr0Rick/hotspot-gaming-firewall/releases/latest"

// the answer is only as trustworthy as the connection it came over, and this process is
// elevated: an address from it is used only when it points into this repository
#define UPDATE_PAGE_PREFIX L"https://github.com/Dr0Rick/hotspot-gaming-firewall/"
#define UPDATE_DOWNLOAD_PREFIX L"https://github.com/Dr0Rick/hotspot-gaming-firewall/releases/download/"

#define UPDATE_NAME_LENGTH_MAX 96

static volatile LONG is_checking = 0;

static BOOLEAN _app_update_isurlvalid (
	_In_opt_ PR_STRING url,
	_In_ LPWSTR prefix
)
{
	ULONG_PTR length;
	WCHAR chr;

	if (_r_obj_isstringempty (url))
		return FALSE;

	if (!_r_str_isstartswith2 (&url->sr, prefix, TRUE))
		return FALSE;

	length = _r_str_getlength2 (&url->sr);

	for (ULONG_PTR i = 0; i < length; i++)
	{
		chr = url->buffer[i];

		// plain printable ascii only; no escapes, queries or anything a shell could read
		if (chr <= 0x20 || chr > 0x7E)
			return FALSE;

		if (chr == L'\\' || chr == L'"' || chr == L'%' || chr == L'?' || chr == L'#' || chr == L'<' || chr == L'>' || chr == L'|' || chr == L'^' || chr == L'`')
			return FALSE;

		// ".." would climb out of the prefix once the address is normalized
		if (chr == L'.' && i + 1 < length && url->buffer[i + 1] == L'.')
			return FALSE;
	}

	return TRUE;
}

// the last part of the address, if it is a name that is safe to create in a folder
static BOOLEAN _app_update_getfilename (
	_In_ PR_STRING url,
	_Out_ PR_STRINGREF name
)
{
	ULONG_PTR length;
	ULONG_PTR index;
	WCHAR chr;

	_r_obj_initializestringrefempty (name);

	length = _r_str_getlength2 (&url->sr);
	index = length;

	while (index && url->buffer[index - 1] != L'/')
		index -= 1;

	if (index == length || length - index > UPDATE_NAME_LENGTH_MAX)
		return FALSE;

	for (ULONG_PTR i = index; i < length; i++)
	{
		chr = url->buffer[i];

		if ((chr >= L'a' && chr <= L'z') || (chr >= L'A' && chr <= L'Z') || (chr >= L'0' && chr <= L'9'))
			continue;

		// never at the start, so "." and names that windows hides are out
		if (i != index && (chr == L'.' || chr == L'-' || chr == L'_'))
			continue;

		return FALSE;
	}

	_r_obj_initializestringref_ex (name, url->buffer + index, (length - index) * sizeof (WCHAR));

	return TRUE;
}

BOOLEAN _app_update_isbusy ()
{
	return !!_InterlockedCompareExchange (&is_checking, 0, 0);
}

VOID _app_update_free (
	_In_ PUPDATE_INFO info
)
{
	if (info->version)
		_r_obj_dereference (info->version);

	if (info->notes)
		_r_obj_dereference (info->notes);

	if (info->download_url)
		_r_obj_dereference (info->download_url);

	if (info->page_url)
		_r_obj_dereference (info->page_url);

	_r_mem_free (info);
}

// turns the escapes of a json string value into the characters they stand for
static PR_STRING _app_update_unescape (
	_In_ PR_STRINGREF value
)
{
	R_STRINGBUILDER sb;
	WCHAR chr;
	ULONG_PTR length;
	ULONG_PTR i;

	length = _r_str_getlength2 (value);

	_r_obj_initializestringbuilder (&sb, value->length);

	for (i = 0; i < length; i++)
	{
		chr = value->buffer[i];

		if (chr == L'\\' && i + 1 < length)
		{
			i += 1;

			switch (value->buffer[i])
			{
				case L'n':
				{
					_r_obj_appendstringbuilder (&sb, L"\r\n");
					continue;
				}

				case L'r':
				case L't':
				{
					_r_obj_appendstringbuilder (&sb, L" ");
					continue;
				}

				case L'u':
				{
					// a unicode escape is dropped rather than half-decoded
					i += 4;
					continue;
				}
			}

			chr = value->buffer[i];
		}

		_r_obj_appendstringbuilder_ex (&sb, &chr, sizeof (WCHAR));
	}

	return _r_obj_finalstringbuilder (&sb);
}

// github answers with one long line, so the values are picked out by key
_Ret_maybenull_
static PR_STRING _app_update_getvalue (
	_In_ PR_STRINGREF json,
	_In_ LPWSTR key
)
{
	R_STRINGREF remaining_sr;
	R_STRINGREF value_sr;
	PR_STRING name;
	ULONG_PTR index;
	ULONG_PTR length;

	name = _r_format_string (L"\"%s\"", key);

	if (!name)
		return NULL;

	_r_obj_initializestringref2 (&remaining_sr, json);

	index = _r_str_findstring (&remaining_sr, &name->sr, TRUE);

	_r_obj_dereference (name);

	if (index == SIZE_MAX)
		return NULL;

	_r_str_skiplength (&remaining_sr, (index + _r_str_getlength (key) + 2) * sizeof (WCHAR));

	index = _r_str_findchar (&remaining_sr, L':', FALSE);

	if (index == SIZE_MAX)
		return NULL;

	_r_str_skiplength (&remaining_sr, (index + 1) * sizeof (WCHAR));

	index = _r_str_findchar (&remaining_sr, L'"', FALSE);

	if (index == SIZE_MAX)
		return NULL;

	_r_str_skiplength (&remaining_sr, (index + 1) * sizeof (WCHAR));

	// find the quote that closes the value, skipping the escaped ones
	length = 0;

	while (length < _r_str_getlength2 (&remaining_sr))
	{
		if (remaining_sr.buffer[length] == L'\\')
		{
			length += 2;
			continue;
		}

		if (remaining_sr.buffer[length] == L'"')
			break;

		length += 1;
	}

	if (length > _r_str_getlength2 (&remaining_sr))
		return NULL;

	_r_obj_initializestringref_ex (&value_sr, remaining_sr.buffer, length * sizeof (WCHAR));

	return _app_update_unescape (&value_sr);
}

// "v0.2" is newer than "0.1.9"
static BOOLEAN _app_update_isnewer (
	_In_ PR_STRING version
)
{
	R_STRINGREF remote_sr;
	R_STRINGREF local_sr;
	R_STRINGREF remote_part;
	R_STRINGREF local_part;
	LONG remote_value;
	LONG local_value;

	_r_obj_initializestringref2 (&remote_sr, &version->sr);
	_r_obj_initializestringref (&local_sr, (LPWSTR)_r_app_getversion ());

	if (_r_str_isstartswith2 (&remote_sr, L"v", TRUE))
		_r_str_skiplength (&remote_sr, sizeof (WCHAR));

	for (ULONG_PTR i = 0; i < 4; i++)
	{
		// without a separator the whole rest is the part and nothing remains, so a
		// missing number counts as zero from then on
		_r_str_splitatchar (&remote_sr, L'.', &remote_part, &remote_sr);
		_r_str_splitatchar (&local_sr, L'.', &local_part, &local_sr);

		remote_value = (LONG)_r_str_tolong (&remote_part);
		local_value = (LONG)_r_str_tolong (&local_part);

		if (remote_value != local_value)
			return remote_value > local_value;
	}

	return FALSE;
}

static NTSTATUS NTAPI _app_update_thread (
	_In_ PVOID arglist
)
{
	R_DOWNLOAD_INFO download_info;
	R_STRINGREF url_sr;
	PUPDATE_INFO info;
	HINTERNET hsession;
	PR_STRING useragent;
	HWND hwnd;
	NTSTATUS status;

	hwnd = arglist;

	info = _r_mem_allocate (sizeof (UPDATE_INFO));

	RtlZeroMemory (info, sizeof (UPDATE_INFO));

	info->hwnd = hwnd;

	useragent = _r_app_getuseragent ();
	hsession = _r_inet_createsession (useragent, NULL);

	if (!hsession)
	{
		info->error_code = GetLastError ();
	}
	else
	{
		_r_obj_initializestringref (&url_sr, UPDATE_RELEASE_URL);
		_r_inet_initializedownload (&download_info, NULL, NULL, NULL);

		status = _r_inet_begindownload (hsession, &url_sr, &download_info);

		if (!NT_SUCCESS (status) || _r_obj_isstringempty (download_info.string))
		{
			info->error_code = status;
		}
		else
		{
			info->version = _app_update_getvalue (&download_info.string->sr, L"tag_name");
			info->notes = _app_update_getvalue (&download_info.string->sr, L"body");
			info->page_url = _app_update_getvalue (&download_info.string->sr, L"html_url");
			info->download_url = _app_update_getvalue (&download_info.string->sr, L"browser_download_url");

			// drop any address that does not point into this repository
			if (!_app_update_isurlvalid (info->page_url, UPDATE_PAGE_PREFIX))
				_r_obj_clearreference (&info->page_url);

			if (!_app_update_isurlvalid (info->download_url, UPDATE_DOWNLOAD_PREFIX))
				_r_obj_clearreference (&info->download_url);

			if (info->version)
				info->is_newer = _app_update_isnewer (info->version);
		}

		_r_inet_destroydownload (&download_info);
		_r_inet_close (hsession);
	}

	if (useragent)
		_r_obj_dereference (useragent);

	_InterlockedExchange (&is_checking, 0);

	if (!PostMessageW (hwnd, WM_UPDATE_RESULT, 0, (LPARAM)info))
		_app_update_free (info);

	return STATUS_SUCCESS;
}

VOID _app_update_check (
	_In_ HWND hwnd
)
{
	NTSTATUS status;

	if (_InterlockedCompareExchange (&is_checking, 1, 0))
		return;

	status = _r_sys_createthread (NULL, NtCurrentProcess (), &_app_update_thread, hwnd, NULL, L"update");

	if (!NT_SUCCESS (status))
	{
		_InterlockedExchange (&is_checking, 0);

		_r_log (LOG_LEVEL_WARNING, NULL, L"_r_sys_createthread", status, NULL);
	}
}

static NTSTATUS NTAPI _app_update_downloadthread (
	_In_ PVOID arglist
)
{
	R_DOWNLOAD_INFO download_info;
	R_STRINGREF url_sr;
	R_STRINGREF name_sr;
	PUPDATE_INFO info;
	PR_STRING directory;
	PR_STRING path = NULL;
	PR_STRING useragent;
	HINTERNET hsession;
	HANDLE hfile;
	HWND hwnd;
	NTSTATUS status;
	BOOLEAN is_success = FALSE;

	info = arglist;
	hwnd = info->hwnd;

	// checked again here, this is the place that writes a file
	if (_app_update_isurlvalid (info->download_url, UPDATE_DOWNLOAD_PREFIX) && _app_update_getfilename (info->download_url, &name_sr))
	{
		if (SUCCEEDED (_r_path_getknownfolder (&FOLDERID_Downloads, 0, NULL, &directory)))
		{
			path = _r_format_string (L"%s\\%.*s", directory->buffer, (INT)_r_str_getlength2 (&name_sr), name_sr.buffer);

			_r_obj_dereference (directory);
		}
	}

	if (path)
	{
		status = _r_fs_createfile (
			&path->sr,
			FILE_OVERWRITE_IF,
			GENERIC_WRITE,
			FILE_SHARE_READ,
			FILE_ATTRIBUTE_NORMAL,
			0,
			FALSE,
			NULL,
			&hfile
		);

		if (NT_SUCCESS (status))
		{
			useragent = _r_app_getuseragent ();
			hsession = _r_inet_createsession (useragent, NULL);

			if (hsession)
			{
				_r_obj_initializestringref2 (&url_sr, &info->download_url->sr);
				_r_inet_initializedownload (&download_info, hfile, NULL, NULL);

				status = _r_inet_begindownload (hsession, &url_sr, &download_info);

				is_success = NT_SUCCESS (status);

				_r_inet_destroydownload (&download_info);
				_r_inet_close (hsession);
			}

			if (useragent)
				_r_obj_dereference (useragent);

			NtClose (hfile);

			if (!is_success)
				_r_fs_deletefile (&path->sr, NULL);
		}

		if (!is_success)
			_r_obj_clearreference (&path);
	}

	_app_update_free (info);

	_InterlockedExchange (&is_checking, 0);

	if (!PostMessageW (hwnd, WM_UPDATE_DOWNLOADED, is_success, (LPARAM)path))
	{
		if (path)
			_r_obj_dereference (path);
	}

	return STATUS_SUCCESS;
}

_Success_ (return)
BOOLEAN _app_update_download (
	_In_ PUPDATE_INFO info
)
{
	NTSTATUS status;

	if (!_app_update_isurlvalid (info->download_url, UPDATE_DOWNLOAD_PREFIX))
		return FALSE;

	if (_InterlockedCompareExchange (&is_checking, 1, 0))
		return FALSE;

	status = _r_sys_createthread (NULL, NtCurrentProcess (), &_app_update_downloadthread, info, NULL, L"update");

	if (!NT_SUCCESS (status))
	{
		_InterlockedExchange (&is_checking, 0);

		_r_log (LOG_LEVEL_WARNING, NULL, L"_r_sys_createthread", status, NULL);

		return FALSE;
	}

	return TRUE;
}

VOID _app_update_openpage (
	_In_ PUPDATE_INFO info
)
{
	// never hand the shell anything but an address inside this repository
	if (_app_update_isurlvalid (info->page_url, UPDATE_PAGE_PREFIX))
		_r_shell_opendefault (info->page_url->buffer);
}

