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

std::uint32_t ReadBigEndian(const char *data)
{
	const auto *bytes = reinterpret_cast<const unsigned char *>(data);
	return (static_cast<std::uint32_t>(bytes[0]) << 24) | (static_cast<std::uint32_t>(bytes[1]) << 16) | (static_cast<std::uint32_t>(bytes[2]) << 8) |
	       static_cast<std::uint32_t>(bytes[3]);
}

std::uint32_t ReadWord(const char *data, bool bigEndian)
{
	if (bigEndian)
		return ReadBigEndian(data);
	const auto *bytes = reinterpret_cast<const unsigned char *>(data);
	return (static_cast<std::uint32_t>(bytes[3]) << 24) | (static_cast<std::uint32_t>(bytes[2]) << 16) | (static_cast<std::uint32_t>(bytes[1]) << 8) |
	       static_cast<std::uint32_t>(bytes[0]);
}

void WalChecksum(const char *data, qsizetype size, bool bigEndian, std::uint32_t &first, std::uint32_t &second)
{
	for (qsizetype offset = 0; offset < size; offset += 8)
	{
		first += ReadWord(data + offset, bigEndian) + second;
		second += ReadWord(data + offset + 4, bigEndian) + first;
	}
}

QByteArray WalHeader(int salt = 0, int salt2 = 0, std::uint32_t magic = 0x377F0682u, std::uint32_t version = 3007000u, std::uint32_t checkpoint = 0)
{
	QByteArray header(32, 0);
	header.replace(0, 4, BigEndian(magic));
	header.replace(4, 4, BigEndian(version));
	header.replace(8, 4, BigEndian(static_cast<std::uint32_t>(wechat4page::PageSize)));
	header.replace(12, 4, BigEndian(checkpoint));
	header.replace(16, 4, BigEndian(static_cast<std::uint32_t>(salt)));
	header.replace(20, 4, BigEndian(static_cast<std::uint32_t>(salt2)));
	std::uint32_t checksum1 = 0;
	std::uint32_t checksum2 = 0;
	WalChecksum(header.constData(), 24, magic == 0x377F0683u, checksum1, checksum2);
	header.replace(24, 4, BigEndian(checksum1));
	header.replace(28, 4, BigEndian(checksum2));
	return header;
}

QByteArray WalFrame(const QByteArray &prefix, int pageNumber, int databasePages, const QByteArray &image, int salt = 0, int salt2 = 0)
{
	const qsizetype lastFrame = prefix.size() - (24 + wechat4page::PageSize);
	std::uint32_t checksum1 = 0;
	std::uint32_t checksum2 = 0;
	if (lastFrame >= 32)
	{
		checksum1 = ReadBigEndian(prefix.constData() + lastFrame + 16);
		checksum2 = ReadBigEndian(prefix.constData() + lastFrame + 20);
	}
	else
	{
		checksum1 = ReadBigEndian(prefix.constData() + 24);
		checksum2 = ReadBigEndian(prefix.constData() + 28);
	}
	QByteArray frame(24, 0);
	frame.replace(0, 4, BigEndian(static_cast<std::uint32_t>(pageNumber)));
	frame.replace(4, 4, BigEndian(static_cast<std::uint32_t>(databasePages)));
	frame.replace(8, 4, BigEndian(static_cast<std::uint32_t>(salt)));
	frame.replace(12, 4, BigEndian(static_cast<std::uint32_t>(salt2)));
	frame.append(image);
	const std::uint32_t magic = ReadBigEndian(prefix.constData());
	WalChecksum(frame.constData(), 8, magic == 0x377F0683u, checksum1, checksum2);
	WalChecksum(frame.constData() + 24, image.size(), magic == 0x377F0683u, checksum1, checksum2);
	frame.replace(16, 4, BigEndian(checksum1));
	frame.replace(20, 4, BigEndian(checksum2));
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
	QByteArray wal = WalHeader(0x11111111);
	wal += WalFrame(wal, 2, 2, PageImage(2, PagePlain(0x0D, 'B'), 0x27), 0x22222222);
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
	QByteArray wal = WalHeader();
	wal += WalFrame(wal, 2, 2, PageImage(2, PagePlain(0x0D, 'B'), 0x23));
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
	QByteArray wal = WalHeader();
	wal += WalFrame(wal, 2, 2, PageImage(2, PagePlain(0x00, 'F'), 0x26));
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
	QByteArray wal = WalHeader();
	wal += WalFrame(wal, 2, 0, PageImage(2, PagePlain(0x0D, 'B'), 0x23));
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
	QByteArray wal = WalHeader();
	wal += WalFrame(wal, 3, 3, PageImage(3, PagePlain(0x0D, 'C'), 0x24));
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
	QByteArray wal = WalHeader();
	wal += WalFrame(wal, 1, 2, PageImage(1, PageOnePlain('Z'), 0x25));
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
	wal += WalFrame(wal, 20000000, 2, PageImage(2, PagePlain(0x0D, 'B'), 0x31));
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
	wal += WalFrame(wal, 5, 2, PageImage(5, PagePlain(0x0D, 'B'), 0x32));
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
	wal += WalFrame(wal, 2, 0, PageImage(2, PagePlain(0x0D, 'B'), 0x33));
	wal += WalFrame(wal, 1, 3, GarbageImage());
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
	wal += WalFrame(wal, 2, 2, PageImage(2, PagePlain(0x0D, 'B'), 0x34));
	wal += WalFrame(wal, 2, 0, PageImage(2, PagePlain(0x0D, 'C'), 0x35));
	wal += WalFrame(wal, 1, 3, GarbageImage());
	CreateSourceDatabase(directory, wal, sourcePath);
	const QString outputPath = directory.filePath(QStringLiteral("out/message.db"));
	JWeChatDBDecryptorV4 decryptor;
	QString error;
	ASSERT_TRUE(decryptor.decryptFile(sourcePath, outputPath, TestKey().toHex(), &error));
	EXPECT_FALSE(error.isEmpty());
	EXPECT_EQ(ReadAt(outputPath, wechat4page::PageSize, wechat4page::PageSize).at(1), 'B');
}

TEST(WeChat4WalTest, AcceptsBothChecksumByteOrders)
{
	for (const std::uint32_t magic : {0x377F0682u, 0x377F0683u})
	{
		QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-wal-XXXXXX"));
		ASSERT_TRUE(directory.isValid());
		QString sourcePath;
		QByteArray wal = WalHeader(0, 0, magic, 3007000u, 7);
		wal += WalFrame(wal, 2, 2, PageImage(2, PagePlain(0x0D, 'B'), 0x36));
		CreateSourceDatabase(directory, wal, sourcePath);
		const QString outputPath = directory.filePath(QStringLiteral("out/message.db"));
		JWeChatDBDecryptorV4 decryptor;
		QString error;
		ASSERT_TRUE(decryptor.decryptFile(sourcePath, outputPath, TestKey().toHex(), &error));
		EXPECT_TRUE(error.isEmpty()) << error.toStdString();
		EXPECT_EQ(ReadAt(outputPath, wechat4page::PageSize, wechat4page::PageSize).at(1), 'B');
	}
}

TEST(WeChat4WalTest, RejectsHeaderChecksumAndVersion)
{
	QTemporaryDir checksumDirectory(QDir::currentPath() + QStringLiteral("/msgcore-wal-XXXXXX"));
	ASSERT_TRUE(checksumDirectory.isValid());
	QString sourcePath;
	QByteArray checksum = WalHeader();
	checksum[24] = static_cast<char>(checksum.at(24) ^ 0x5A);
	CreateSourceDatabase(checksumDirectory, checksum, sourcePath);
	QString outputPath = checksumDirectory.filePath(QStringLiteral("out/message.db"));
	JWeChatDBDecryptorV4 decryptor;
	QString error;
	ASSERT_TRUE(decryptor.decryptFile(sourcePath, outputPath, TestKey().toHex(), &error));
	EXPECT_TRUE(error.contains(QStringLiteral("header checksum"))) << error.toStdString();
	EXPECT_EQ(ReadAt(outputPath, wechat4page::PageSize, wechat4page::PageSize).at(1), 'A');
	QTemporaryDir versionDirectory(QDir::currentPath() + QStringLiteral("/msgcore-wal-XXXXXX"));
	ASSERT_TRUE(versionDirectory.isValid());
	const QByteArray version = WalHeader(0, 0, 0x377F0682u, 3007001u);
	CreateSourceDatabase(versionDirectory, version, sourcePath);
	outputPath = versionDirectory.filePath(QStringLiteral("out/message.db"));
	error.clear();
	ASSERT_TRUE(decryptor.decryptFile(sourcePath, outputPath, TestKey().toHex(), &error));
	EXPECT_TRUE(error.contains(QStringLiteral("unsupported write ahead log layout"))) << error.toStdString();
	EXPECT_EQ(ReadAt(outputPath, wechat4page::PageSize, wechat4page::PageSize).at(1), 'A');
}

TEST(WeChat4WalTest, StopsAtBadChecksumButKeepsEarlierCommit)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-wal-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	QString sourcePath;
	QByteArray wal = WalHeader();
	wal += WalFrame(wal, 2, 2, PageImage(2, PagePlain(0x0D, 'B'), 0x37));
	QByteArray broken = WalFrame(wal, 2, 2, PageImage(2, PagePlain(0x0D, 'C'), 0x38));
	broken[24 + 100] = static_cast<char>(broken.at(24 + 100) ^ 0x5A);
	wal += broken;
	wal += WalFrame(wal, 2, 2, PageImage(2, PagePlain(0x0D, 'D'), 0x39));
	CreateSourceDatabase(directory, wal, sourcePath);
	const QString outputPath = directory.filePath(QStringLiteral("out/message.db"));
	JWeChatDBDecryptorV4 decryptor;
	QString error;
	ASSERT_TRUE(decryptor.decryptFile(sourcePath, outputPath, TestKey().toHex(), &error));
	EXPECT_TRUE(error.contains(QStringLiteral("checksum"))) << error.toStdString();
	EXPECT_EQ(ReadAt(outputPath, wechat4page::PageSize, wechat4page::PageSize).at(1), 'B');
}

TEST(WeChat4WalTest, StopsWhenSecondSaltDoesNotMatchTheGeneration)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-wal-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	QString sourcePath;
	QByteArray wal = WalHeader(0x11111111, 0x22222222);
	wal += WalFrame(wal, 2, 2, PageImage(2, PagePlain(0x0D, 'B'), 0x3A), 0x11111111, 0x22222222);
	wal += WalFrame(wal, 2, 3, PageImage(2, PagePlain(0x0D, 'C'), 0x3B), 0x11111111, 0x33333333);
	CreateSourceDatabase(directory, wal, sourcePath);
	const QString outputPath = directory.filePath(QStringLiteral("out/message.db"));
	JWeChatDBDecryptorV4 decryptor;
	QString error;
	ASSERT_TRUE(decryptor.decryptFile(sourcePath, outputPath, TestKey().toHex(), &error));
	EXPECT_TRUE(error.contains(QStringLiteral("salt"))) << error.toStdString();
	EXPECT_EQ(ReadAt(outputPath, wechat4page::PageSize, wechat4page::PageSize).at(1), 'B');
}
}
