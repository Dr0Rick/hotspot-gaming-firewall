// simplewall
// Copyright (c) 2020-2024 Henry++

#pragma once

_Ret_maybenull_
PSID _app_quyerybuiltinsid (
	_In_ WELL_KNOWN_SID_TYPE sid_type
);

VOID _app_generate_credentials ();

VOID _app_setexplicitaccess (
	_Out_ PEXPLICIT_ACCESS ea,
	_In_ ACCESS_MODE mode,
	_In_ ULONG rights,
	_In_ ULONG inheritance,
	_In_opt_ PSID sid
);

