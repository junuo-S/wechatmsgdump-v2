#include "profiles.h"

static const CaptureProfile g_profiles[] = {
    {L"4.0.", {HookLocatorKind::Export, "AES_set_encrypt_key", nullptr, 0}},
    {L"4.1.", {HookLocatorKind::Export, "AES_set_encrypt_key", nullptr, 0}},
    {L"4.2.", {HookLocatorKind::Export, "AES_set_encrypt_key", nullptr, 0}},
    {L"4.3.", {HookLocatorKind::Export, "AES_set_encrypt_key", nullptr, 0}},
};

const CaptureProfile *FindCaptureProfile(const std::wstring &version)
{
	for (const CaptureProfile &profile : g_profiles)
	{
		const std::wstring prefix(profile.versionPrefix);
		if (version.rfind(prefix, 0) == 0)
			return &profile;
	}
	return nullptr;
}
