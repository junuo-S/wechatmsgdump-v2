#pragma once

#include <QString>

#include <cstdint>

#include "core_types.h"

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
	QString title;
	QString description;
	QString url;
	QString sourceName;
	QString fileName;
	QString fileExt;
	QString quoteSender;
	QString quoteText;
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
	std::uint32_t limit = 50;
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
