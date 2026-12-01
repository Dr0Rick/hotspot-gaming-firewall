// simplewall
// Copyright (c) 2020-2024 Henry++

#include "global.h"

_Ret_maybenull_
PSID _app_quyerybuiltinsid (
	_In_ WELL_KNOWN_SID_TYPE sid_type
)
{
	PSID sid;
	ULONG sid_length;

	sid_length = SECURITY_MAX_SID_SIZE;
	sid = _r_mem_allocate (sid_length);

	if (!CreateWellKnownSid (sid_type, NULL, sid, &sid_length))
	{
		_r_log_v (LOG_LEVEL_ERROR, NULL, L"CreateWellKnownSid", NtLastError (), L"%" TEXT (PRIu32), sid_type);

		_r_mem_free (sid);

		return NULL;

	}

	return sid;
}

VOID _app_generate_credentials ()
{
	// For revoke current user (v3.0.5 Beta and lower)
	config.builtin_current_sid = _r_sys_getcurrenttoken ()->token_sid;

	// S-1-5-32-544 (BUILTIN\Administrators)
	config.builtin_admins_sid = _app_quyerybuiltinsid (WinBuiltinAdministratorsSid);

	// S-1-5-32-556 (BUILTIN\Network Configuration Operators)
	config.builtin_netops_sid = _app_quyerybuiltinsid (WinBuiltinNetworkConfigurationOperatorsSid);

	_r_sys_getservicesid (L"mpssvc", &config.service_mpssvc_sid);
	_r_sys_getservicesid (L"NlaSvc", &config.service_nlasvc_sid);
	_r_sys_getservicesid (L"PolicyAgent", &config.service_policyagent_sid);
	_r_sys_getservicesid (L"RpcSs", &config.service_rpcss_sid);
	_r_sys_getservicesid (L"WdiServiceHost", &config.service_wdiservicehost_sid);
}

VOID _app_setexplicitaccess (
	_Out_ PEXPLICIT_ACCESS ea,
	_In_ ACCESS_MODE mode,
	_In_ ULONG rights,
	_In_ ULONG inheritance,
	_In_opt_ PSID sid
)
{
	ea->grfAccessMode = mode;
	ea->grfAccessPermissions = rights;
	ea->grfInheritance = inheritance;

	RtlZeroMemory (&(ea->Trustee), sizeof (ea->Trustee));

	BuildTrusteeWithSidW (&(ea->Trustee), sid);
}

