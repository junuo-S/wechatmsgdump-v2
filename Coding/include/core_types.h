#pragma once

#include <QString>

#include <cstdint>

enum class WeChatVersion : std::uint16_t
{
	UnknownVersion = 0,
	V39Version = 0x0309,
	V4Version = 0x0400
};

enum class CoreError : std::uint16_t
{
	UnknownError = 0,
	ProcessNotFound,
	UnsupportedVersion,
	DataDirNotFound,
	KeyUnavailable,
	HookUnavailable,
	DecryptFailed,
	Cancelled
};

enum class DecryptStage : std::uint16_t
{
	UnknownStage = 0,
	LocateStage,
	CatalogStage,
	KeyCaptureStage,
	DecryptPageStage,
	MergeStage
};

struct DecryptOptions
{
	std::uint32_t captureTimeoutMs = 60000;
};

struct AccountInfo
{
	QString wxid;
	QString nickName;
	QString userName;
	QString phoneNumber;
	QString dataPath;
	QString exePath;
	QString installPath;
	QString versionText;
	std::uint64_t processId = 0;
	WeChatVersion version = WeChatVersion::UnknownVersion;
};
