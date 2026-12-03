#include <gtest/gtest.h>

#include <openssl/evp.h>

#include <cstdint>

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "decrypt/decryptor/wechat4page.h"
#include "decrypt/decryptor/wechatdbdecryptorv4.h"

namespace wechat4waltest
{

const QByteArray &TestKey()
{
	static const QByteArray key = []
	{
		QByteArray bytes(32, 0);
		for (int index = 0; index < bytes.size(); ++index)
			bytes[index] = static_cast<char>(index * 7 + 3);
		return bytes;
	}();
	return key;
}

QByteArray Encrypt(const QByteArray &plain, const QByteArray &iv)
{
	QByteArray output(plain.size() + 32, 0);
	QByteArray ivCopy = iv;
	EVP_CIPHER_CTX *context = EVP_CIPHER_CTX_new();
	if (context == nullptr)
		return QByteArray();
	int written = 0;
	int finalWritten = 0;
	const bool ok = EVP_EncryptInit_ex(context, EVP_aes_256_cbc(), nullptr, reinterpret_cast<const unsigned char *>(TestKey().constData()),
	                                   reinterpret_cast<const unsigned char *>(ivCopy.constData())) == 1 &&
	                EVP_CIPHER_CTX_set_padding(context, 0) == 1 &&
	                EVP_EncryptUpdate(context, reinterpret_cast<unsigned char *>(output.data()), &written,
	                                  reinterpret_cast<const unsigned char *>(plain.constData()), plain.size()) == 1 &&
	                EVP_EncryptFinal_ex(context, reinterpret_cast<unsigned char *>(output.data()) + written, &finalWritten) == 1;
	EVP_CIPHER_CTX_free(context);
	if (!ok)
		return QByteArray();
	output.resize(written + finalWritten);
	return output;
}

QByteArray PageOnePlain(char fill)
{
	QByteArray plain(wechat4page::IvOffset - wechat4page::SaltSize, fill);
	plain.replace(0, sizeof(wechat4page::Header), QByteArray(reinterpret_cast<const char *>(wechat4page::Header), sizeof(wechat4page::Header)));
	return plain;
}

QByteArray PagePlain(unsigned char type, char fill)
{
	QByteArray plain(wechat4page::IvOffset, fill);
	plain[0] = static_cast<char>(type);
	return plain;
}

QByteArray PageImage(int pageNumber, const QByteArray &plain, char ivSeed)
{
	const QByteArray iv(16, ivSeed);
	const QByteArray cipher = Encrypt(plain, iv);
	QByteArray image(wechat4page::PageSize, 0);
	image.replace(pageNumber == 1 ? wechat4page::SaltSize : 0, cipher.size(), cipher);
	image.replace(wechat4page::IvOffset, wechat4page::IvSize, iv);
	return image;
}

QByteArray BigEndian(std::uint32_t value)
{
	QByteArray bytes(4, 0);
	bytes[0] = static_cast<char>((value >> 24) & 0xFF);
	bytes[1] = static_cast<char>((value >> 16) & 0xFF);
	bytes[2] = static_cast<char>((value >> 8) & 0xFF);
	bytes[3] = static_cast<char>(value & 0xFF);
	return bytes;
}

QByteArray WalHeader(int salt = 0)
{
	QByteArray header(32, 0);
	header.replace(0, 4, BigEndian(0x377F0682u));
	header.replace(4, 4, BigEndian(3007000u));
	header.replace(8, 4, BigEndian(static_cast<std::uint32_t>(wechat4page::PageSize)));
	header.replace(16, 4, BigEndian(static_cast<std::uint32_t>(salt)));
	return header;
}

QByteArray WalFrame(int pageNumber, int databasePages, const QByteArray &image, int salt = 0)
{
	QByteArray frame(24, 0);
	frame.replace(0, 4, BigEndian(static_cast<std::uint32_t>(pageNumber)));
	frame.replace(4, 4, BigEndian(static_cast<std::uint32_t>(databasePages)));
	frame.replace(8, 4, BigEndian(static_cast<std::uint32_t>(salt)));
	frame.append(image);
	return frame;
}

QString WriteFile(const QTemporaryDir &directory, const QString &name, const QByteArray &content)
{
	const QString path = directory.filePath(name);
	QFile file(path);
	if (!file.open(QIODevice::WriteOnly))
		return QString();
	file.write(content);
	file.close();
	return path;
}

QByteArray ReadAt(const QString &path, qint64 offset, qint64 size)
{
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly))
		return QByteArray();
	if (!file.seek(offset))
		return QByteArray();
	return file.read(size);
}

QString CreateSourceDatabase(const QTemporaryDir &directory, const QByteArray &walContent, QString &sourcePath)
{
	const QByteArray image = PageImage(1, PageOnePlain('A'), 0x21) + PageImage(2, PagePlain(0x0D, 'A'), 0x22);
	sourcePath = WriteFile(directory, QStringLiteral("message.db"), image);
	if (!walContent.isEmpty())
		WriteFile(directory, QStringLiteral("message.db-wal"), walContent);
	return sourcePath;
}

QByteArray GarbageImage()
{
	return QByteArray(wechat4page::PageSize, static_cast<char>(0x5A));
}

TEST(WeChat4WalTest, RejectsStaleWriteAheadLog)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-wal-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	QString sourcePath;
	const QByteArray wal = WalHeader(0x11111111) + WalFrame(2, 2, PageImage(2, PagePlain(0x0D, 'B'), 0x27), 0x22222222);
	CreateSourceDatabase(directory, wal, sourcePath);
	const QString outputPath = directory.filePath(QStringLiteral("out/message.db"));
	JWeChatDBDecryptorV4 decryptor;
	QString error;
	ASSERT_TRUE(decryptor.decryptFile(sourcePath, outputPath, TestKey().toHex(), &error));
	EXPECT_FALSE(error.isEmpty());
	const QByteArray page = ReadAt(outputPath, wechat4page::PageSize, wechat4page::PageSize);
	ASSERT_EQ(page.size(), wechat4page::PageSize);
	EXPECT_EQ(page.at(1), 'A');
}

TEST(WeChat4WalTest, AppliesCommittedPages)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-wal-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	QString sourcePath;
	const QByteArray wal = WalHeader() + WalFrame(2, 2, PageImage(2, PagePlain(0x0D, 'B'), 0x23));
	CreateSourceDatabase(directory, wal, sourcePath);
	const QString outputPath = directory.filePath(QStringLiteral("out/message.db"));
	JWeChatDBDecryptorV4 decryptor;
	QString error;
	ASSERT_TRUE(decryptor.decryptFile(sourcePath, outputPath, TestKey().toHex(), &error));
	EXPECT_TRUE(error.isEmpty());
	const QByteArray page = ReadAt(outputPath, wechat4page::PageSize, wechat4page::PageSize);
	ASSERT_EQ(page.size(), wechat4page::PageSize);
	EXPECT_EQ(page.at(0), 0x0D);
	EXPECT_EQ(page.at(1), 'B');
	EXPECT_EQ(page.mid(wechat4page::IvOffset), QByteArray(wechat4page::ReserveSize, 0));
}

TEST(WeChat4WalTest, MergesPagesWithoutKnownType)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-wal-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	QString sourcePath;
	const QByteArray wal = WalHeader() + WalFrame(2, 2, PageImage(2, PagePlain(0x00, 'F'), 0x26));
	CreateSourceDatabase(directory, wal, sourcePath);
	const QString outputPath = directory.filePath(QStringLiteral("out/message.db"));
	JWeChatDBDecryptorV4 decryptor;
	QString error;
	ASSERT_TRUE(decryptor.decryptFile(sourcePath, outputPath, TestKey().toHex(), &error));
	EXPECT_TRUE(error.isEmpty());
	const QByteArray page = ReadAt(outputPath, wechat4page::PageSize, wechat4page::PageSize);
	ASSERT_EQ(page.size(), wechat4page::PageSize);
	EXPECT_EQ(page.at(0), 0x00);
	EXPECT_EQ(page.at(1), 'F');
}

TEST(WeChat4WalTest, IgnoresUncommittedPages)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-wal-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	QString sourcePath;
	const QByteArray wal = WalHeader() + WalFrame(2, 0, PageImage(2, PagePlain(0x0D, 'B'), 0x23));
	CreateSourceDatabase(directory, wal, sourcePath);
	const QString outputPath = directory.filePath(QStringLiteral("out/message.db"));
	JWeChatDBDecryptorV4 decryptor;
	QString error;
	ASSERT_TRUE(decryptor.decryptFile(sourcePath, outputPath, TestKey().toHex(), &error));
	EXPECT_TRUE(error.isEmpty());
	const QByteArray page = ReadAt(outputPath, wechat4page::PageSize, wechat4page::PageSize);
	ASSERT_EQ(page.size(), wechat4page::PageSize);
	EXPECT_EQ(page.at(1), 'A');
}

TEST(WeChat4WalTest, ExtendsDatabaseWithNewPages)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-wal-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	QString sourcePath;
	const QByteArray wal = WalHeader() + WalFrame(3, 3, PageImage(3, PagePlain(0x0D, 'C'), 0x24));
	CreateSourceDatabase(directory, wal, sourcePath);
	const QString outputPath = directory.filePath(QStringLiteral("out/message.db"));
	JWeChatDBDecryptorV4 decryptor;
	QString error;
	ASSERT_TRUE(decryptor.decryptFile(sourcePath, outputPath, TestKey().toHex(), &error));
	EXPECT_TRUE(error.isEmpty());
	QFile output(outputPath);
	ASSERT_TRUE(output.open(QIODevice::ReadOnly));
	EXPECT_EQ(output.size(), 3 * wechat4page::PageSize);
	const QByteArray page = ReadAt(outputPath, 2 * wechat4page::PageSize, wechat4page::PageSize);
	ASSERT_EQ(page.size(), wechat4page::PageSize);
	EXPECT_EQ(page.at(0), 0x0D);
	EXPECT_EQ(page.at(1), 'C');
}

TEST(WeChat4WalTest, RewritesFirstPage)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-wal-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	QString sourcePath;
	const QByteArray wal = WalHeader() + WalFrame(1, 2, PageImage(1, PageOnePlain('Z'), 0x25));
	CreateSourceDatabase(directory, wal, sourcePath);
	const QString outputPath = directory.filePath(QStringLiteral("out/message.db"));
	JWeChatDBDecryptorV4 decryptor;
	QString error;
	ASSERT_TRUE(decryptor.decryptFile(sourcePath, outputPath, TestKey().toHex(), &error));
	EXPECT_TRUE(error.isEmpty());
	const QByteArray page = ReadAt(outputPath, 0, wechat4page::PageSize);
	ASSERT_EQ(page.size(), wechat4page::PageSize);
	EXPECT_EQ(page.left(16), QByteArray("SQLite format 3\0", 16));
	EXPECT_EQ(page.mid(16, sizeof(wechat4page::Header)), QByteArray(reinterpret_cast<const char *>(wechat4page::Header), sizeof(wechat4page::Header)));
	EXPECT_EQ(page.at(24), 'Z');
}

TEST(WeChat4WalTest, ReportsBrokenLogWithoutLosingDatabase)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-wal-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	QString sourcePath;
	CreateSourceDatabase(directory, QByteArray(64, 0x5A), sourcePath);
	const QString outputPath = directory.filePath(QStringLiteral("out/message.db"));
	JWeChatDBDecryptorV4 decryptor;
	QString error;
	ASSERT_TRUE(decryptor.decryptFile(sourcePath, outputPath, TestKey().toHex(), &error));
	EXPECT_FALSE(error.isEmpty());
	const QByteArray page = ReadAt(outputPath, wechat4page::PageSize, wechat4page::PageSize);
	ASSERT_EQ(page.size(), wechat4page::PageSize);
	EXPECT_EQ(page.at(1), 'A');
}

TEST(WeChat4WalTest, RejectsInvalidPageNumber)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-wal-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	QString sourcePath;
	QByteArray wal = WalHeader();
	wal += WalFrame(20000000, 2, PageImage(2, PagePlain(0x0D, 'B'), 0x31));
	CreateSourceDatabase(directory, wal, sourcePath);
	const QString outputPath = directory.filePath(QStringLiteral("out/message.db"));
	JWeChatDBDecryptorV4 decryptor;
	QString error;
	ASSERT_TRUE(decryptor.decryptFile(sourcePath, outputPath, TestKey().toHex(), &error));
	EXPECT_TRUE(error.contains(QStringLiteral("page number"))) << error.toStdString();
	EXPECT_EQ(ReadAt(outputPath, wechat4page::PageSize, wechat4page::PageSize).at(1), 'A');
}

TEST(WeChat4WalTest, RejectsPageBeyondCommittedSize)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-wal-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	QString sourcePath;
	QByteArray wal = WalHeader();
	wal += WalFrame(5, 2, PageImage(5, PagePlain(0x0D, 'B'), 0x32));
	CreateSourceDatabase(directory, wal, sourcePath);
	const QString outputPath = directory.filePath(QStringLiteral("out/message.db"));
	JWeChatDBDecryptorV4 decryptor;
	QString error;
	ASSERT_TRUE(decryptor.decryptFile(sourcePath, outputPath, TestKey().toHex(), &error));
	EXPECT_TRUE(error.contains(QStringLiteral("committed database size")));
	EXPECT_EQ(ReadAt(outputPath, wechat4page::PageSize, wechat4page::PageSize).at(1), 'A');
}

TEST(WeChat4WalTest, DoesNotApplyPartialTransaction)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-wal-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	QString sourcePath;
	QByteArray wal = WalHeader();
	wal += WalFrame(2, 0, PageImage(2, PagePlain(0x0D, 'B'), 0x33));
	wal += WalFrame(1, 3, GarbageImage());
	CreateSourceDatabase(directory, wal, sourcePath);
	const QString outputPath = directory.filePath(QStringLiteral("out/message.db"));
	JWeChatDBDecryptorV4 decryptor;
	QString error;
	ASSERT_TRUE(decryptor.decryptFile(sourcePath, outputPath, TestKey().toHex(), &error));
	EXPECT_TRUE(error.contains(QStringLiteral("cannot be decrypted")));
	EXPECT_EQ(ReadAt(outputPath, wechat4page::PageSize, wechat4page::PageSize).at(1), 'A');
}

TEST(WeChat4WalTest, KeepsEarlierCommitWhenLaterTransactionBreaks)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-wal-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	QString sourcePath;
	QByteArray wal = WalHeader();
	wal += WalFrame(2, 2, PageImage(2, PagePlain(0x0D, 'B'), 0x34));
	wal += WalFrame(2, 0, PageImage(2, PagePlain(0x0D, 'C'), 0x35));
	wal += WalFrame(1, 3, GarbageImage());
	CreateSourceDatabase(directory, wal, sourcePath);
	const QString outputPath = directory.filePath(QStringLiteral("out/message.db"));
	JWeChatDBDecryptorV4 decryptor;
	QString error;
	ASSERT_TRUE(decryptor.decryptFile(sourcePath, outputPath, TestKey().toHex(), &error));
	EXPECT_FALSE(error.isEmpty());
	EXPECT_EQ(ReadAt(outputPath, wechat4page::PageSize, wechat4page::PageSize).at(1), 'B');
}
}
