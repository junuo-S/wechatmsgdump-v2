#include "decrypt/hook/ipcsecurity.h"

#include <sddl.h>

#include <cstddef>
#include <string>
#include <vector>

JLocalIpcSecurity::JLocalIpcSecurity()
{
	HANDLE token = nullptr;
	if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
		return;
	DWORD size = 0;
	GetTokenInformation(token, TokenUser, nullptr, 0, &size);
	bool initialized = false;
	if (size > 0)
	{
		std::vector<std::byte> buffer(size);
		if (GetTokenInformation(token, TokenUser, buffer.data(), size, &size))
		{
			const auto *user = reinterpret_cast<const TOKEN_USER *>(buffer.data());
			LPWSTR sidText = nullptr;
			if (ConvertSidToStringSidW(user->User.Sid, &sidText))
			{
				const std::wstring sddl = L"D:(A;;GA;;;SY)(A;;GA;;;" + std::wstring(sidText) + L")S:(ML;;NWNR;;;ME)";
				initialized = ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(), SDDL_REVISION_1, &m_descriptor, nullptr) != FALSE;
				LocalFree(sidText);
			}
		}
	}
	CloseHandle(token);
	if (initialized)
	{
		m_attributes.nLength = static_cast<DWORD>(sizeof(m_attributes));
		m_attributes.lpSecurityDescriptor = m_descriptor;
	}
}

JLocalIpcSecurity::~JLocalIpcSecurity()
{
	if (m_descriptor != nullptr)
		LocalFree(m_descriptor);
}

bool JLocalIpcSecurity::valid() const
{
	return m_descriptor != nullptr;
}

SECURITY_ATTRIBUTES *JLocalIpcSecurity::attributes()
{
	return m_descriptor != nullptr ? &m_attributes : nullptr;
}
