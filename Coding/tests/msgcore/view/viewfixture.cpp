#include "viewfixture.h"

#include <QCryptographicHash>
#include <QDir>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QVariant>

#include <lz4.h>
#include <zstd.h>

static bool Exec(QSqlDatabase &database, const QString &sql)
{
	QSqlQuery query(database);
	return query.exec(sql);
}

static void CloseDatabase(QSqlDatabase &database, const QString &connectionName)
{
	database.close();
	database = QSqlDatabase();
	QSqlDatabase::removeDatabase(connectionName);
}

static QString MessageTableName(const QString &userName)
{
	const QByteArray digest = QCryptographicHash::hash(userName.toUtf8(), QCryptographicHash::Md5).toHex();
	return QStringLiteral("Msg_") + QString::fromLatin1(digest);
}

static QString LinkXml()
{
	return QStringLiteral("<msg><appmsg><title>Example Link</title><des>Example description</des>"
		"<type>5</type><url>https://example.com/a</url><sourcedisplayname>Example</sourcedisplayname>"
		"</appmsg></msg>");
}

static QString QuoteXml()
{
	return QStringLiteral("<msg><appmsg><title>Quote reply</title><type>57</type>"
		"<refermsg><displayname>Alice</displayname><content>quoted body</content></refermsg>"
		"</appmsg></msg>");
}

static QString ImageXml()
{
	return QStringLiteral("<msg><img aeskey=\"abcd\" cdnthumbwidth=\"120\" cdnthumbheight=\"90\" "
		"cdnthumblength=\"2048\" cdnthumburl=\"https://example.com/t.jpg\"/></msg>");
}

QString JViewFixture:: SelfUserName()
{
	return QStringLiteral("wx") + QStringLiteral("id_") + QStringLiteral("fixtureowner");
}

QString JViewFixture:: GroupTalker()
{
	return QStringLiteral("team") + QStringLiteral("@chatroom");
}

QString JViewFixture:: BlankSlotTalker()
{
	return QStringLiteral("blankslot") + QStringLiteral("@chatroom");
}

QByteArray JViewFixture:: Lz4Compress(const QByteArray &input)
{
	const int bound = LZ4_compressBound(input.size());
	QByteArray output(bound, Qt::Uninitialized);
	const int written = LZ4_compress_default(input.constData(), output.data(), input.size(), bound);
	if (written <= 0)
		return QByteArray();
	output.resize(written);
	return output;
}

QByteArray JViewFixture:: ZstdCompress(const QByteArray &input)
{
	const std::size_t bound = ZSTD_compressBound(static_cast<std::size_t>(input.size()));
	QByteArray output(static_cast<int>(bound), Qt::Uninitialized);
	const std::size_t written = ZSTD_compress(output.data(), bound, input.constData(),
		static_cast<std::size_t>(input.size()), 3);
	if (ZSTD_isError(written))
		return QByteArray();
	output.resize(static_cast<int>(written));
	return output;
}

QByteArray JViewFixture:: BytesExtraSender(const QString &userName)
{
	const QByteArray name = userName.toUtf8();
	QByteArray extra;
	extra.append(static_cast<char>(0x0A));
	extra.append(static_cast<char>(name.size()));
	extra.append(name);
	return extra;
}

namespace
{
QByteArray Varint(quint64 value)
{
	QByteArray bytes;
	do
	{
		char byte = static_cast<char>(value & 0x7F);
		value >>= 7;
		if (value != 0)
			byte = static_cast<char>(byte | 0x80);
		bytes.append(byte);
	} while (value != 0);
	return bytes;
}

QByteArray DelimitedField(int field, const QByteArray &payload)
{
	QByteArray bytes = Varint((static_cast<quint64>(field) << 3) | 2);
	bytes.append(Varint(static_cast<quint64>(payload.size())));
	bytes.append(payload);
	return bytes;
}
}

QByteArray JViewFixture:: RoomRosterBuffer(const QList<QPair<QString, QString>> &members)
{
	QByteArray buffer;
	for (const QPair<QString, QString> &member : members)
	{
		QByteArray entry = DelimitedField(1, member.first.toUtf8());
		if (!member.second.isEmpty())
			entry.append(DelimitedField(2, member.second.toUtf8()));
		buffer.append(DelimitedField(1, entry));
	}
	buffer.append(Varint((static_cast<quint64>(3) << 3) | 0));
	buffer.append(Varint(700000015));
	return buffer;
}

QString JViewFixture:: CreateV39Database(const QString &directory)
{
	const QString path = QDir(directory).filePath(QStringLiteral("merged_db.db"));
	const QString connectionName = QStringLiteral("wmd_view_fixture_v39");
	QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
	database.setDatabaseName(path);
	if (!database.open())
		return QString();
	Exec(database, QStringLiteral("CREATE TABLE MSG (localId INTEGER PRIMARY KEY, MsgSvrID INTEGER, CreateTime INTEGER, "
		"Type INTEGER, SubType INTEGER, IsSender INTEGER, StrTalker TEXT, StrContent TEXT, CompressContent BLOB, "
		"BytesExtra BLOB, DisplayContent TEXT)"));
	Exec(database, QStringLiteral("CREATE TABLE Contact (UserName TEXT PRIMARY KEY, Alias TEXT, Remark TEXT, NickName TEXT, "
		"Type INTEGER, VerifyFlag INTEGER)"));
	Exec(database, QStringLiteral("CREATE TABLE Session (strUsrName TEXT PRIMARY KEY, strNickName TEXT, nUnReadCount INTEGER, "
		"nTime INTEGER, strContent TEXT)"));
	Exec(database, QStringLiteral("CREATE TABLE ChatRoom (ChatRoomName TEXT PRIMARY KEY, UserNameList TEXT, DisplayNameList TEXT)"));
	QSqlQuery contact(database);
	contact.prepare(QStringLiteral("INSERT INTO Contact (UserName, Alias, Remark, NickName, Type, VerifyFlag) "
		"VALUES (?, ?, ?, ?, ?, ?)"));
	const struct
	{
		const char *userName;
		const char *alias;
		const char *remark;
		const char *nickName;
		int type;
		int verifyFlag;
	} contactRows[] = {
	    {"alice", "alice_alias", "Alice Remark", "Alice", 1, 0},
	    {"bob", "", "", "Bob", 1, 0},
	    {"carol", "", "", "Carol", 1, 0},
	    {"dave", "", "", "Dave", 1, 0},
	    {"stranger_person", "", "", "Stranger Person", 0, 0},
	    {"12345678901", "", "", "Numeric Account", 0, 0},
	    {"gh_news", "", "", "News", 0, 8},
	    {"weixin", "", "", "WeChat Team", 1, 0},
	    {"user@openim", "", "", "OpenIM User", 1, 0},
	    {"group_alt@chatroom", "", "", "Alt Group", 0, 0},
	};
	for (const auto &row : contactRows)
	{
		contact.bindValue(0, QString::fromLatin1(row.userName));
		contact.bindValue(1, QString::fromLatin1(row.alias));
		contact.bindValue(2, QString::fromLatin1(row.remark));
		contact.bindValue(3, QString::fromLatin1(row.nickName));
		contact.bindValue(4, row.type);
		contact.bindValue(5, row.verifyFlag);
		contact.exec();
	}
	QSqlQuery session(database);
	session.prepare(QStringLiteral("INSERT INTO Session (strUsrName, strNickName, nUnReadCount, nTime, strContent) "
		"VALUES (?, ?, ?, ?, ?)"));
	session.addBindValue(QStringLiteral("alice"));
	session.addBindValue(QStringLiteral("Alice Session"));
	session.addBindValue(2);
	session.addBindValue(1700000400);
	session.addBindValue(QStringLiteral("session preview"));
	session.exec();
	QSqlQuery room(database);
	room.prepare(QStringLiteral("INSERT INTO ChatRoom (ChatRoomName, UserNameList, DisplayNameList) VALUES (?, ?, ?)"));
	room.addBindValue(GroupTalker());
	room.addBindValue(QStringLiteral("alice") + QChar(0x07) + QStringLiteral("bob") + QChar(0x07) + QStringLiteral("carol"));
	room.addBindValue(QStringLiteral("Alice") + QChar(0x07) + QStringLiteral("Bob") + QChar(0x07) + QStringLiteral("Carol"));
	room.exec();
	room.addBindValue(BlankSlotTalker());
	room.addBindValue(QStringLiteral("alice") + QChar(0x07) + QChar(0x07) + QStringLiteral("zed"));
	room.addBindValue(QStringLiteral("Alice") + QChar(0x07) + QStringLiteral("Bob") + QChar(0x07) + QStringLiteral("Zed"));
	room.exec();
	QSqlQuery message(database);
	message.prepare(QStringLiteral("INSERT INTO MSG (localId, MsgSvrID, CreateTime, Type, SubType, IsSender, StrTalker, "
		"StrContent, CompressContent, BytesExtra, DisplayContent) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"));
	message.addBindValue(1);
	message.addBindValue(1001);
	message.addBindValue(1700000000);
	message.addBindValue(1);
	message.addBindValue(0);
	message.addBindValue(0);
	message.addBindValue(QStringLiteral("alice"));
	message.addBindValue(QStringLiteral("hello world"));
	message.addBindValue(QVariant(QMetaType(QMetaType::QByteArray)));
	message.addBindValue(QVariant(QMetaType(QMetaType::QByteArray)));
	message.addBindValue(QString());
	message.exec();
	message.bindValue(0, 2);
	message.bindValue(1, 1002);
	message.bindValue(2, 1700000100);
	message.bindValue(4, 0);
	message.bindValue(5, 1);
	message.bindValue(7, QStringLiteral("reply from me"));
	message.exec();
	message.bindValue(0, 3);
	message.bindValue(1, 1003);
	message.bindValue(2, 1700000200);
	message.bindValue(3, 3);
	message.bindValue(5, 0);
	message.bindValue(7, ImageXml());
	message.exec();
	message.bindValue(0, 4);
	message.bindValue(1, 1004);
	message.bindValue(2, 1700000300);
	message.bindValue(3, 49);
	message.bindValue(4, 5);
	message.bindValue(5, 0);
	message.bindValue(7, LinkXml());
	message.exec();
	message.bindValue(0, 5);
	message.bindValue(1, 1005);
	message.bindValue(2, 1700000400);
	message.bindValue(3, 49);
	message.bindValue(4, 5);
	message.bindValue(5, 0);
	message.bindValue(7, QString());
	message.bindValue(8, Lz4Compress(QuoteXml().toUtf8()));
	message.exec();
	message.bindValue(0, 6);
	message.bindValue(1, 1006);
	message.bindValue(2, 1700000500);
	message.bindValue(3, 1);
	message.bindValue(4, 0);
	message.bindValue(5, 0);
	message.bindValue(6, GroupTalker());
	message.bindValue(7, QStringLiteral("group hello"));
	message.bindValue(8, QVariant(QMetaType(QMetaType::QByteArray)));
	message.bindValue(9, BytesExtraSender(QStringLiteral("bob")));
	message.exec();
	message.bindValue(0, 7);
	message.bindValue(1, 1007);
	message.bindValue(2, 1700000600);
	message.bindValue(5, 1);
	message.bindValue(7, QStringLiteral("group reply"));
	message.bindValue(9, QVariant(QMetaType(QMetaType::QByteArray)));
	message.exec();
	message.bindValue(0, 8);
	message.bindValue(1, 1008);
	message.bindValue(2, 1700000700);
	message.bindValue(3, 10000);
	message.bindValue(4, 0);
	message.bindValue(5, 0);
	message.bindValue(7, QStringLiteral("group notice"));
	message.exec();
	message.bindValue(0, 9);
	message.bindValue(1, 1009);
	message.bindValue(2, 1699999999);
	message.bindValue(3, 1);
	message.bindValue(5, 0);
	message.bindValue(6, QStringLiteral("dave"));
	message.bindValue(7, QStringLiteral("orphan talker"));
	message.exec();
	message.bindValue(0, 10);
	message.bindValue(1, 1010);
	message.bindValue(2, 1700000800);
	message.bindValue(3, 10000);
	message.bindValue(5, 0);
	message.bindValue(6, QStringLiteral("alice"));
	message.bindValue(7, QStringLiteral("alice joined"));
	message.exec();
	CloseDatabase(database, connectionName);
	return path;
}

QString JViewFixture:: CreateV4Database(const QString &directory)
{
	const QString path = QDir(directory).filePath(QStringLiteral("merged_db.db"));
	const QString connectionName = QStringLiteral("wmd_view_fixture_v4");
	QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
	database.setDatabaseName(path);
	if (!database.open())
		return QString();
	Exec(database, QStringLiteral("CREATE TABLE contact (id INTEGER PRIMARY KEY, username TEXT, alias TEXT, remark TEXT, "
		"nick_name TEXT, local_type INTEGER, flag INTEGER, verify_flag INTEGER)"));
	Exec(database, QStringLiteral("CREATE TABLE name2id (username TEXT)"));
	Exec(database, QStringLiteral("CREATE TABLE SessionTable (username TEXT, unread_count INTEGER, is_hidden INTEGER, "
		"summary TEXT, sort_timestamp INTEGER, last_timestamp INTEGER, last_msg_type INTEGER, last_msg_sub_type INTEGER)"));
	Exec(database, QStringLiteral("CREATE TABLE chat_room (id INTEGER PRIMARY KEY, username TEXT, owner TEXT, "
		"ext_buffer BLOB)"));
	Exec(database, QStringLiteral("CREATE TABLE chatroom_member (room_id INTEGER, member_id INTEGER)"));
	Exec(database, QStringLiteral("CREATE TABLE head_image (username TEXT, image_buffer BLOB, update_time INTEGER)"));
	const QString self = SelfUserName();
	const QString aliceTable = MessageTableName(QStringLiteral("alice"));
	const QString teamTable = MessageTableName(GroupTalker());
	const QString messageSchema = QStringLiteral("local_id INTEGER PRIMARY KEY, server_id INTEGER, create_time INTEGER, "
		"local_type INTEGER, real_sender_id INTEGER, message_content, compress_content, WCDB_CT_message_content INTEGER)");
	Exec(database, QStringLiteral("CREATE TABLE %1 (").arg(aliceTable) + messageSchema);
	Exec(database, QStringLiteral("CREATE TABLE %1 (").arg(teamTable) + messageSchema);
	QSqlQuery contact(database);
	contact.prepare(QStringLiteral("INSERT INTO contact (id, username, alias, remark, nick_name, local_type, flag, "
		"verify_flag) VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
	const struct
	{
		int id;
		const char *userName;
		const char *nickName;
		const char *remark;
		int localType;
		int flag;
		int verifyFlag;
	} rows[] = {{1, "alice", "Alice", "Alice Remark", 1, 0, 0},
	    {2, "bob", "Bob", "", 3, 0, 0},
	    {3, "carol", "Carol", "", 2, 0, 0},
	    {4, "", "Owner", "", 1, 0, 0},
	    {5, "gh_news", "News", "", 4, 0, 0},
	    {6, "user@openim", "OpenIM User", "", 5, 0, 0},
	    {7, "weixin", "WeChat Team", "", 7, 0, 0},
	    {8, "12345678901", "Numeric Account", "", 0, 0, 0},
	    {9, "remark_only", "Remark Only", "Friend By Remark", 0, 0, 0},
	    {10, "flag_friend", "Flag Friend", "", 0, 3, 0},
	    {11, "flag_stranger", "Flag Stranger", "", 0, 4, 0}};
	for (const auto &row : rows)
	{
		contact.bindValue(0, row.id);
		contact.bindValue(1, row.id == 4 ? self : QString::fromLatin1(row.userName));
		contact.bindValue(2, QString());
		contact.bindValue(3, QString::fromLatin1(row.remark));
		contact.bindValue(4, QString::fromLatin1(row.nickName));
		contact.bindValue(5, row.localType);
		contact.bindValue(6, row.flag);
		contact.bindValue(7, row.verifyFlag);
		contact.exec();
	}
	QSqlQuery name2id(database);
	name2id.prepare(QStringLiteral("INSERT INTO name2id (username) VALUES (?)"));
	name2id.addBindValue(QStringLiteral("alice"));
	name2id.exec();
	name2id.bindValue(0, QStringLiteral("bob"));
	name2id.exec();
	name2id.bindValue(0, QStringLiteral("carol"));
	name2id.exec();
	name2id.bindValue(0, self);
	name2id.exec();
	QSqlQuery session(database);
	session.prepare(QStringLiteral("INSERT INTO SessionTable (username, unread_count, is_hidden, summary, sort_timestamp, "
		"last_timestamp, last_msg_type, last_msg_sub_type) VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
	session.addBindValue(QStringLiteral("alice"));
	session.addBindValue(2);
	session.addBindValue(0);
	session.addBindValue(QStringLiteral("hello v4\n[Blush]"));
	session.addBindValue(1700000400);
	session.addBindValue(1700000400);
	session.addBindValue(1);
	session.addBindValue(0);
	session.exec();
	session.bindValue(0, GroupTalker());
	session.bindValue(1, 0);
	session.bindValue(3, QString());
	session.bindValue(4, 1700000600);
	session.bindValue(5, 1700000600);
	session.exec();
	session.bindValue(0, QStringLiteral("ghost"));
	session.bindValue(3, QStringLiteral("ghost summary"));
	session.bindValue(4, 1699999999);
	session.bindValue(5, 1699999999);
	session.exec();
	QSqlQuery room(database);
	room.prepare(QStringLiteral("INSERT INTO chat_room (id, username, owner, ext_buffer) VALUES (?, ?, ?, ?)"));
	room.addBindValue(1);
	room.addBindValue(GroupTalker());
	room.addBindValue(QStringLiteral("carol"));
	room.addBindValue(RoomRosterBuffer({qMakePair(QStringLiteral("carol"), QStringLiteral("Carol G")),
		qMakePair(QStringLiteral("bob"), QString()),
		qMakePair(QStringLiteral("alice"), QStringLiteral("Alice G"))}));
	room.exec();
	QSqlQuery member(database);
	member.prepare(QStringLiteral("INSERT INTO chatroom_member (room_id, member_id) VALUES (?, ?)"));
	for (int id = 2; id <= 4; ++id)
	{
		member.addBindValue(1);
		member.addBindValue(id);
		member.exec();
	}
	QSqlQuery avatar(database);
	avatar.prepare(QStringLiteral("INSERT INTO head_image (username, image_buffer, update_time) VALUES (?, ?, ?)"));
	avatar.addBindValue(QStringLiteral("alice"));
	avatar.addBindValue(QByteArray::fromHex("89504e470d0a1a0a"));
	avatar.addBindValue(1);
	avatar.exec();
	QSqlQuery message(database);
	const QString insertSql = QStringLiteral("INSERT INTO %1 (local_id, server_id, create_time, local_type, real_sender_id, "
		"message_content, compress_content, WCDB_CT_message_content) VALUES (?, ?, ?, ?, ?, ?, ?, ?)");
	message.prepare(insertSql.arg(aliceTable));
	message.addBindValue(1);
	message.addBindValue(5001);
	message.addBindValue(1700000000);
	message.addBindValue(static_cast<qlonglong>(1));
	message.addBindValue(1);
	message.addBindValue(QStringLiteral("hello v4 [Blush] [微笑]"));
	message.addBindValue(QVariant(QMetaType(QMetaType::QByteArray)));
	message.addBindValue(0);
	message.exec();
	message.bindValue(0, 2);
	message.bindValue(1, 5002);
	message.bindValue(2, 1700000100);
	message.bindValue(4, 4);
	message.bindValue(5, QStringLiteral("my reply [旺柴] [旺柴]"));
	message.exec();
	message.bindValue(0, 3);
	message.bindValue(1, 5003);
	message.bindValue(2, 1700000200);
	message.bindValue(3, static_cast<qlonglong>(3));
	message.bindValue(4, 1);
	message.bindValue(5, ZstdCompress(ImageXml().toUtf8()));
	message.bindValue(6, QVariant(QMetaType(QMetaType::QByteArray)));
	message.bindValue(7, 4);
	message.exec();
	message.bindValue(0, 4);
	message.bindValue(1, 5004);
	message.bindValue(2, 1700000300);
	message.bindValue(3, static_cast<qlonglong>(10) << 31 | 49);
	message.bindValue(4, 4);
	message.bindValue(5, ZstdCompress(LinkXml().toUtf8()));
	message.bindValue(7, 4);
	message.exec();
	message.bindValue(0, 5);
	message.bindValue(1, 5005);
	message.bindValue(2, 1700000400);
	message.bindValue(3, static_cast<qlonglong>(114) << 31 | 49);
	message.bindValue(4, 1);
	message.bindValue(5, ZstdCompress(QuoteXml().toUtf8()));
	message.exec();
	message.prepare(insertSql.arg(teamTable));
	message.addBindValue(1);
	message.addBindValue(6001);
	message.addBindValue(1700000500);
	message.addBindValue(static_cast<qlonglong>(1));
	message.addBindValue(2);
	message.addBindValue(QStringLiteral("group v4"));
	message.addBindValue(QVariant(QMetaType(QMetaType::QByteArray)));
	message.addBindValue(0);
	message.exec();
	message.bindValue(0, 2);
	message.bindValue(1, 6002);
	message.bindValue(2, 1700000600);
	message.bindValue(4, 4);
	message.bindValue(5, QStringLiteral("my group reply"));
	message.exec();
	CloseDatabase(database, connectionName);
	return path;
}
