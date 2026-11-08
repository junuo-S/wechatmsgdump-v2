#include "locator.h"

#include <cctype>
#include <vector>

static int HexValue(char character)
{
	if (character >= '0' && character <= '9')
		return character - '0';
	if (character >= 'a' && character <= 'f')
		return character - 'a' + 10;
	if (character >= 'A' && character <= 'F')
		return character - 'A' + 10;
	return -1;
}

static bool ParsePattern(const char *text, std::vector<unsigned char> &bytes, std::vector<unsigned char> &mask)
{
	if (!text)
		return false;
	for (const char *cursor = text; *cursor;)
	{
		while (*cursor == ' ')
			++cursor;
		if (!*cursor)
			break;
		if (cursor[0] == '?' && cursor[1] == '?')
		{
			bytes.push_back(0);
			mask.push_back(0);
			cursor += 2;
			continue;
		}
		const int high = HexValue(cursor[0]);
		const int low = HexValue(cursor[1]);
		if (high < 0 || low < 0)
			return false;
		bytes.push_back(static_cast<unsigned char>((high << 4) | low));
		mask.push_back(0xFF);
		cursor += 2;
	}
	return !bytes.empty();
}

static void *LocateByPattern(HMODULE module, const char *pattern)
{
	std::vector<unsigned char> bytes;
	std::vector<unsigned char> mask;
	if (!ParsePattern(pattern, bytes, mask))
		return nullptr;
	const auto *base = reinterpret_cast<const unsigned char *>(module);
	const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
	if (dos->e_magic != IMAGE_DOS_SIGNATURE)
		return nullptr;
	const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(base + dos->e_lfanew);
	if (nt->Signature != IMAGE_NT_SIGNATURE)
		return nullptr;
	const std::size_t imageSize = nt->OptionalHeader.SizeOfImage;
	if (imageSize <= bytes.size())
		return nullptr;
	for (std::size_t offset = 0; offset + bytes.size() <= imageSize; ++offset)
	{
		bool matched = true;
		for (std::size_t index = 0; index < bytes.size(); ++index)
		{
			if ((base[offset + index] & mask[index]) != bytes[index])
			{
				matched = false;
				break;
			}
		}
		if (matched)
			return const_cast<unsigned char *>(base + offset);
	}
	return nullptr;
}

void *LocateHook(HMODULE module, const HookSpec &spec)
{
	switch (spec.kind)
	{
	case HookLocatorKind::Export:
		return spec.symbol ? reinterpret_cast<void *>(GetProcAddress(module, spec.symbol)) : nullptr;
	case HookLocatorKind::Pattern:
		return LocateByPattern(module, spec.pattern);
	case HookLocatorKind::Rva:
		return spec.rva ? reinterpret_cast<void *>(reinterpret_cast<unsigned char *>(module) + spec.rva) : nullptr;
	}
	return nullptr;
}
