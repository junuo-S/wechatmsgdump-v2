#include <gtest/gtest.h>

#include <windows.h>

#include <string>
#include <vector>

static std::wstring ExecutableDirectory()
{
	std::vector<wchar_t> buffer(MAX_PATH);
	for (;;)
	{
		const DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
		if (length == 0)
			return std::wstring();
		if (length < buffer.size())
			break;
		buffer.resize(buffer.size() * 2);
	}
	const std::wstring path(buffer.data());
	const std::wstring::size_type separator = path.find_last_of(L'\\');
	return separator == std::wstring::npos ? std::wstring() : path.substr(0, separator + 1);
}

static std::vector<std::string> ReadExportNames(HMODULE module)
{
	const auto *base = reinterpret_cast<const BYTE *>(module);
	const auto *dosHeader = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
	const auto *ntHeaders = reinterpret_cast<const IMAGE_NT_HEADERS64 *>(base + dosHeader->e_lfanew);
	const IMAGE_DATA_DIRECTORY &directory = ntHeaders->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
	std::vector<std::string> names;
	if (directory.VirtualAddress == 0)
		return names;
	const auto *exportDirectory = reinterpret_cast<const IMAGE_EXPORT_DIRECTORY *>(base + directory.VirtualAddress);
	const auto *nameTable = reinterpret_cast<const DWORD *>(base + exportDirectory->AddressOfNames);
	for (DWORD i = 0; i < exportDirectory->NumberOfNames; ++i)
	{
		names.emplace_back(reinterpret_cast<const char *>(base + nameTable[i]));
	}
	return names;
}

TEST(ComExportTest, ExportsOnlyGetCoreEntry)
{
	const std::wstring path = ExecutableDirectory() + L"msgcore.dll";
	HMODULE module = LoadLibraryW(path.c_str());
	ASSERT_NE(module, nullptr);
	const std::vector<std::string> names = ReadExportNames(module);
	EXPECT_EQ(FreeLibrary(module), TRUE);
	ASSERT_EQ(names.size(), 1u);
	EXPECT_EQ(names.front(), "GetCoreEntry");
}
