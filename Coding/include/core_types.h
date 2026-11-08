#pragma once

#include <QString>

#include <cstdint>

enum class WeChatVersion : std::uint16_t
{
	UnknownVersion = 0,
	V39Version = 0x0309,
	V41Version = 0x0401,
	V42Version = 0x0402
};

enum class CoreError : std::uint16_t
{
	UnknownError = 0,
	ProcessNotFound,
	UnsupportedVersion,
	DataDirNotFound,
	KeyUnavailable,
	KeyRejected,
	DecryptFailed,
	CaptureBlocked,
	Cancelled,
	IoError,
	NotImplemented
};

enum class DecryptStage : std::uint16_t
{
	UnknownStage = 0,
	LocateStage,
	AccountStage,
	CatalogStage,
	KeyCaptureStage,
	DecryptPageStage,
	MergeStage
};

struct DecryptOptions
{
	bool allowRestart = false;
	bool decryptWal = true;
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
