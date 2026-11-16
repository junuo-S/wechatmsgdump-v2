#pragma once

#include <windows.h>

class JLocalIpcSecurity
{
public:
	JLocalIpcSecurity();
	~JLocalIpcSecurity();
	JLocalIpcSecurity(const JLocalIpcSecurity &) = delete;
	JLocalIpcSecurity &operator=(const JLocalIpcSecurity &) = delete;
	bool valid() const;
	SECURITY_ATTRIBUTES *attributes();

private:
	PSECURITY_DESCRIPTOR m_descriptor = nullptr;
	SECURITY_ATTRIBUTES m_attributes{};
};
