#include <gtest/gtest.h>

#include <openssl/evp.h>

#include <cstring>

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QTemporaryDir>

#include "decrypt/decryptor/wechat4page.h"
#include "decrypt/hook/keymatcher.h"

static QByteArray EncryptCbc(const QByteArray &key, const QByteArray &iv, const QByteArray &plainText)
{
	QByteArray cipher(plainText.size() + 16, 0);
	EVP_CIPHER_CTX *context = EVP_CIPHER_CTX_new();
	if (context == nullptr)
		return QByteArray();
	int written = 0;
	int finalWritten = 0;
	const bool ok = EVP_EncryptInit_ex(context, EVP_aes_256_cbc(), nullptr, reinterpret_cast<const unsigned char *>(key.constData()),
	                                   reinterpret_cast<const unsigned char *>(iv.constData())) == 1 &&
	                EVP_CIPHER_CTX_set_padding(context, 0) == 1 &&
	                EVP_EncryptUpdate(context, reinterpret_cast<unsigned char *>(cipher.data()), &written,
	                                  reinterpret_cast<const unsigned char *>(plainText.constData()), plainText.size()) == 1 &&
	                EVP_EncryptFinal_ex(context, reinterpret_cast<unsigned char *>(cipher.data()) + written, &finalWritten) == 1;
	EVP_CIPHER_CTX_free(context);
	if (!ok)
		return QByteArray();
	cipher.resize(written + finalWritten);
	return cipher;
}

static QByteArray BuildEncryptedDatabase(const QByteArray &key, char saltByte)
{
	const QByteArray salt(wechat4page::SaltSize, saltByte);
	QByteArray content(wechat4page::PageSize - wechat4page::SaltSize - wechat4page::ReserveSize, 0);
	std::memcpy(content.data(), wechat4page::Header, sizeof(wechat4page::Header));
	const QByteArray iv(wechat4page::IvSize, 0x2A);
	const QByteArray cipher = EncryptCbc(key, iv, content);
	const QByteArray reserve(wechat4page::ReserveSize - wechat4page::IvSize, 0);
	return salt + cipher + iv + reserve;
}

static void WriteDatabase(const QString &path, const QByteArray &key, char saltByte)
{
	QFile file(path);
	ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
	ASSERT_EQ(file.write(BuildEncryptedDatabase(key, saltByte)), wechat4page::PageSize);
	file.close();
}

TEST(DatabaseKeyMatcherTest, MatchesKeyForEncryptedDatabase)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-keymatcher-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QByteArray key(32, 0x11);
	const QString path = directory.filePath(QStringLiteral("source.db"));
	WriteDatabase(path, key, 0x5A);
	JDatabaseKeyMatcher matcher;
	matcher.setDataPath(directory.path());
	EXPECT_TRUE(matcher.hasDataPath());
	EXPECT_TRUE(matcher.refresh());
	EXPECT_EQ(matcher.databaseCount(), 1);
	EXPECT_EQ(matcher.matchedCount(), 0);
	EXPECT_NE(matcher.matchedCount(), matcher.databaseCount());
	const QByteArray wrong(32, 0x22);
	matcher.addKey(reinterpret_cast<const std::uint8_t *>(wrong.constData()));
	EXPECT_EQ(matcher.matchedCount(), 0);
	matcher.addKey(reinterpret_cast<const std::uint8_t *>(key.constData()));
	matcher.addKey(reinterpret_cast<const std::uint8_t *>(key.constData()));
	EXPECT_EQ(matcher.matchedCount(), 1);
	EXPECT_EQ(matcher.matchedCount(), matcher.databaseCount());
	const QHash<QString, QByteArray> keys = matcher.takeKeys();
	ASSERT_EQ(keys.size(), 1);
	EXPECT_EQ(keys.value(QStringLiteral("source.db")), key);
	EXPECT_EQ(matcher.matchedCount(), 0);
	EXPECT_TRUE(matcher.takeKeys().isEmpty());
}

TEST(DatabaseKeyMatcherTest, ReplacesRekeyedDatabase)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-keymatcher-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QByteArray keyA(32, 0x11);
	const QByteArray keyB(32, 0x33);
	const QString path = directory.filePath(QStringLiteral("source.db"));
	WriteDatabase(path, keyA, 0x5A);
	JDatabaseKeyMatcher matcher;
	matcher.setDataPath(directory.path());
	matcher.refresh();
	matcher.addKey(reinterpret_cast<const std::uint8_t *>(keyA.constData()));
	ASSERT_EQ(matcher.matchedCount(), 1);
	WriteDatabase(path, keyB, 0x6B);
	matcher.refresh();
	EXPECT_EQ(matcher.matchedCount(), 0);
	matcher.addKey(reinterpret_cast<const std::uint8_t *>(keyB.constData()));
	EXPECT_EQ(matcher.matchedCount(), 1);
	const QHash<QString, QByteArray> keys = matcher.takeKeys();
	EXPECT_EQ(keys.value(QStringLiteral("source.db")), keyB);
}

TEST(DatabaseKeyMatcherTest, SkipsShortFiles)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-keymatcher-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	QFile file(directory.filePath(QStringLiteral("short.db")));
	ASSERT_TRUE(file.open(QIODevice::WriteOnly));
	file.write(QByteArray(100, 0x7F));
	file.close();
	JDatabaseKeyMatcher matcher;
	matcher.setDataPath(directory.path());
	EXPECT_FALSE(matcher.refresh());
	EXPECT_EQ(matcher.databaseCount(), 0);
}

TEST(DatabaseKeyMatcherTest, PreservesCandidatesWhenDataPathChanges)
{
	QTemporaryDir first(QDir::currentPath() + QStringLiteral("/msgcore-keymatcher-XXXXXX"));
	QTemporaryDir second(QDir::currentPath() + QStringLiteral("/msgcore-keymatcher-XXXXXX"));
	ASSERT_TRUE(first.isValid());
	ASSERT_TRUE(second.isValid());
	const QByteArray key(32, 0x44);
	WriteDatabase(first.filePath(QStringLiteral("source.db")), key, 0x5A);
	WriteDatabase(second.filePath(QStringLiteral("source.db")), key, 0x6B);
	JDatabaseKeyMatcher matcher;
	matcher.setDataPath(first.path());
	matcher.refresh();
	matcher.addKey(reinterpret_cast<const std::uint8_t *>(key.constData()));
	ASSERT_EQ(matcher.matchedCount(), 1);
	matcher.setDataPath(second.path());
	EXPECT_EQ(matcher.databaseCount(), 0);
	EXPECT_EQ(matcher.matchedCount(), 0);
	EXPECT_TRUE(matcher.refresh());
	EXPECT_EQ(matcher.databaseCount(), 1);
	EXPECT_EQ(matcher.matchedCount(), 1);
	const QHash<QString, QByteArray> keys = matcher.takeKeys();
	EXPECT_EQ(keys.value(QStringLiteral("source.db")), key);
}
