#pragma once

#include <cstdint>
#include <string>

enum class HookLocatorKind
{
	Export,
	Pattern,
	Rva
};

struct HookSpec
{
	HookLocatorKind kind = HookLocatorKind::Export;
	const char *symbol = nullptr;
	const char *pattern = nullptr;
	std::uint32_t rva = 0;
};

struct CaptureProfile
{
	const wchar_t *versionPrefix;
	HookSpec hook;
};

const CaptureProfile *FindCaptureProfile(const std::wstring &version);
