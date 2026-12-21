#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <atomic>
#include <cstdint>
#include <memory>

#include "emoji/emoji_types.h"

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

namespace JViewLimits
{
constexpr std::uint32_t DefaultMessagePageSize = 50;
constexpr std::uint32_t MaxMessagePageSize = 200;
constexpr std::uint32_t DefaultAroundRadius = 25;
constexpr std::uint32_t MaxAroundRadius = 500;
constexpr std::uint32_t DefaultSearchLimit = 200;
constexpr std::uint32_t MaxSearchLimit = 2000;
}

enum class JMessageType : std::uint16_t
{
	Unknown = 0,
	Text,
	Image,
	Voice,
	Video,
	Sticker,
	File,
	Link,
	MiniProgram,
	MergedForward,
	Quote,
	Transfer,
	RedPacket,
	Location,
	ContactCard,
	GroupNotice,
	Channel,
	Call,
	SystemNotice,
	Pat
};

enum class JConversationType : std::uint16_t
{
	Unknown = 0,
	Friend,
	Group,
	Official,
	Enterprise,
	System
};

enum class JContactCategory : std::uint16_t
{
	Unknown = 0,
	Friend = 1,
	Group = 2,
	OfficialAccount = 3,
	Enterprise = 4,
	System = 5,
	Stranger = 6
};

struct JViewContent
{
	QString text;
	QList<JEmojiSegment> textSegments;
	QString title;
	QString description;
	QString url;
	QString sourceName;
	QString fileName;
	QString fileExt;
	QString quoteSender;
	QString quoteText;
	QList<JEmojiSegment> quoteSegments;
	QString summary;
	QString amount;
	QString note;
	QString label;
	QString unavailableReason;
	std::int64_t fileSize = 0;
	std::int64_t durationMs = 0;
	std::int32_t width = 0;
	std::int32_t height = 0;
	std::int32_t itemCount = 0;
	bool playable = false;
	bool encrypted = false;
	bool placeholder = false;
};

struct JViewMessage
{
	std::int64_t localId = 0;
	std::int64_t serverId = 0;
	std::int64_t createTime = 0;
	JMessageType type = JMessageType::Unknown;
	std::uint32_t rawType = 0;
	std::uint32_t rawSubType = 0;
	bool isSelf = false;
	bool isGroup = false;
	QString senderUserName;
	QString senderName;
	JViewContent content;
};

struct JViewConversation
{
	QString talker;
	QString name;
	QString preview;
	QList<JEmojiSegment> previewSegments;
	std::int64_t lastTime = 0;
	std::int32_t unreadCount = 0;
	std::int32_t messageCount = 0;
	bool hidden = false;
	JConversationType type = JConversationType::Unknown;
};

struct JViewContact
{
	QString userName;
	QString name;
	QString alias;
	QString remark;
	JContactCategory category = JContactCategory::Unknown;
	bool hasChatHistory = false;
};

struct JViewContactRow
{
	bool header = false;
	JContactCategory category = JContactCategory::Unknown;
	bool hasChatHistory = false;
	std::int32_t count = 0;
	bool collapsed = false;
	JViewContact contact;
};

struct JViewContactCategoryStat
{
	JContactCategory category = JContactCategory::Unknown;
	std::int32_t total = 0;
	std::int32_t withChatHistory = 0;
};

struct JViewGroupMember
{
	QString userName;
	QString name;
	bool hasChatHistory = false;
};

struct JViewPersonInfo
{
	QString userName;
	QString displayName;
	QString nickName;
	QString remark;
	QString alias;
	JContactCategory category = JContactCategory::Unknown;
	bool isSelf = false;
	bool known = false;
	bool hasChatHistory = false;
};

struct JViewDatabaseInfo
{
	WeChatVersion version = WeChatVersion::UnknownVersion;
	QString versionLabel;
	QString databasePath;
	std::int64_t fileSize = 0;
	std::uint32_t tableCount = 0;
	std::uint32_t messageTableCount = 0;
	bool hasAvatars = false;
	bool hasSessions = false;
	bool hasGroupMembers = false;
	bool hasSearch = false;
};

struct JViewStats
{
	std::int64_t totalMessages = 0;
	std::uint32_t conversations = 0;
	std::uint32_t contacts = 0;
	std::uint32_t orphanMessageTables = 0;
};

struct JViewMessageQuery
{
	std::int64_t beforeTime = 0;
	std::int64_t beforeLocalId = 0;
	std::uint32_t limit = JViewLimits::DefaultMessagePageSize;
	bool older = true;
};

struct JViewMessagePage
{
	bool hasOlder = false;
	std::uint32_t loaded = 0;
};

struct JViewSearchHit
{
	QString talker;
	QString conversationName;
	QString preview;
	std::int64_t createTime = 0;
	std::int64_t localId = 0;
	std::uint32_t rawType = 0;
	std::uint32_t rawSubType = 0;
};

struct JViewLocation
{
	QString path;
	QString sourceLabel;
};

struct JViewAnalyticsRequest
{
	bool conversationScope = false;
	QString talker;
	QStringList talkers;
	std::int64_t fromTime = 0;
	std::int64_t toTime = 0;
	bool includeKeywords = false;
	std::uint32_t keywordLimit = 0;
	bool includeEmojis = false;
	std::uint32_t emojiLimit = 0;
	std::uint32_t topConversationLimit = 0;
	std::shared_ptr<std::atomic<bool>> cancelToken;
};

struct JViewAnalyticsDayCount
{
	QString day;
	std::int64_t count = 0;
	std::int64_t sent = 0;
};

struct JViewAnalyticsHourCount
{
	std::uint32_t hour = 0;
	std::int64_t count = 0;
	std::int64_t sent = 0;
};

struct JViewAnalyticsTypeCount
{
	JMessageType type = JMessageType::Unknown;
	std::int64_t count = 0;
};

struct JViewAnalyticsConversation
{
	QString talker;
	QString displayName;
	std::int64_t count = 0;
	std::int64_t sent = 0;
	std::int64_t firstTime = 0;
	std::int64_t lastTime = 0;
	std::uint32_t activeDays = 0;
};

struct JViewAnalyticsKeyword
{
	QString word;
	std::int64_t count = 0;
};

struct JViewAnalyticsEmoji
{
	QString label;
	std::int64_t count = 0;
	QString emojiId;
	QString emojiAsset;
};

struct JViewAnalyticsReport
{
	bool conversationScope = false;
	QString talker;
	std::int64_t fromTime = 0;
	std::int64_t toTime = 0;
	std::int64_t total = 0;
	std::int64_t sent = 0;
	std::int64_t received = 0;
	std::int64_t textCount = 0;
	std::int64_t textChars = 0;
	std::int64_t conversations = 0;
	std::int64_t activeDays = 0;
	std::int64_t firstTime = 0;
	std::int64_t lastTime = 0;
	std::int64_t maxDayCount = 0;
	std::uint32_t peakHour = 0;
	std::uint32_t longestStreakDays = 0;
	std::uint32_t longestGapDays = 0;
	bool sentAvailable = true;
	bool keywordsAvailable = false;
	bool keywordsTruncated = false;
	bool emojisAvailable = false;
	bool emojisTruncated = false;
	bool partial = false;
	std::uint32_t failedTables = 0;
	std::uint32_t scannedTables = 0;
	std::uint32_t skippedTables = 0;
	std::uint32_t skippedRows = 0;
	QList<JViewAnalyticsDayCount> days;
	QList<JViewAnalyticsHourCount> hours;
	QList<JViewAnalyticsTypeCount> types;
	QList<JViewAnalyticsConversation> topConversations;
	QList<JViewAnalyticsKeyword> keywords;
	QList<JViewAnalyticsEmoji> emojis;
};
