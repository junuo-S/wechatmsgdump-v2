#include <gtest/gtest.h>

#include <openssl/evp.h>
#include <windows.h>

#include <cstdint>

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>

#include "decrypt/decryptor/wechat4page.h"
#include "decrypt/hook/capturemonitor.h"
#include "decrypt/hook/hookcapture.h"
#include "hook_protocol.h"

namespace
{
QByteArray TestKey(char seed)
{
	QByteArray key(32, 0);
	for (int index = 0; index < key.size(); ++index)
		key[index] = static_cast<char>(index * 7 + seed);
	return key;
}

QByteArray Encrypt(const QByteArray &plain, const QByteArray &key, const QByteArray &iv)
{
	QByteArray output(plain.size() + 32, 0);
	QByteArray ivCopy = iv;
	QByteArray keyCopy = key;
	EVP_CIPHER_CTX *context = EVP_CIPHER_CTX_new();
	if (context == nullptr)
		return QByteArray();
	int written = 0;
	int finalWritten = 0;
	const bool ok = EVP_EncryptInit_ex(context, EVP_aes_256_cbc(), nullptr, reinterpret_cast<const unsigned char *>(keyCopy.constData()),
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

void WriteEncryptedDatabase(const QString &path, const QByteArray &key, char ivSeed)
{
	QDir().mkpath(QFileInfo(path).absolutePath());
	QByteArray plain(wechat4page::IvOffset - wechat4page::SaltSize, 'A');
	plain.replace(0, sizeof(wechat4page::Header), QByteArray(reinterpret_cast<const char *>(wechat4page::Header), sizeof(wechat4page::Header)));
	const QByteArray iv(16, ivSeed);
	QByteArray image(wechat4page::PageSize, 0);
	image.replace(wechat4page::SaltSize, plain.size(), Encrypt(plain, key, iv));
	image.replace(wechat4page::IvOffset, wechat4page::IvSize, iv);
	QFile file(path);
	ASSERT_TRUE(file.open(QIODevice::WriteOnly));
	file.write(image);
	file.close();
}
}

TEST(HookCaptureTest, KeepsPartiallyMatchedKeysWhenTheCaptureTimesOut)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-capture-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QByteArray matchedKey = TestKey(11);
	WriteEncryptedDatabase(directory.filePath(QStringLiteral("first/msg.db")), matchedKey, 0x31);
	WriteEncryptedDatabase(directory.filePath(QStringLiteral("second/msg.db")), TestKey(23), 0x32);
	WriteEncryptedDatabase(directory.filePath(QStringLiteral("third/msg.db")), TestKey(37), 0x33);

	JCaptureSettings settings;
	settings.minMatched = 3;
	settings.settleMs = 0;
	JCaptureMonitor monitor(settings, directory.path(), 1000);
	QString message;
	ASSERT_TRUE(monitor.openJournal(nullptr, &message)) << message.toStdString();

	const std::wstring journalName = QString::fromStdString(monitor.journalName()).toStdWString();
	HANDLE mapping = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, journalName.c_str());
	ASSERT_NE(mapping, nullptr);
	auto *journal = static_cast<hookipc::KeyJournal *>(MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(hookipc::KeyJournal)));
	ASSERT_NE(journal, nullptr);
	hookipc::JournalAppend(journal, reinterpret_cast<const std::uint8_t *>(matchedKey.constData()));

	CoreError code = CoreError::UnknownError;
	QString captureError;
	const bool complete = monitor.run(nullptr, std::function<bool()>(), std::function<void(int, int)>(), code, captureError);
	UnmapViewOfFile(journal);
	CloseHandle(mapping);

	EXPECT_FALSE(complete);
	EXPECT_EQ(code, CoreError::KeyUnavailable);
	EXPECT_EQ(monitor.matchedCount(), 1);
	EXPECT_TRUE(ShouldReturnPartial(code, monitor.matchedCount()));

	const QHash<QString, QByteArray> keys = monitor.takeKeys();
	EXPECT_EQ(keys.size(), 1);
	EXPECT_EQ(keys.value(QStringLiteral("first/msg.db")), matchedKey);
	EXPECT_EQ(monitor.dataPath(), directory.path());
}

TEST(HookCaptureTest, ReturnsPartialKeysOnlyWhenTheCaptureWasNotCancelled)
{
	EXPECT_TRUE(ShouldReturnPartial(CoreError::KeyUnavailable, 1));
	EXPECT_FALSE(ShouldReturnPartial(CoreError::KeyUnavailable, 0));
	EXPECT_FALSE(ShouldReturnPartial(CoreError::Cancelled, 3));
}