#include <gtest/gtest.h>

#include <openssl/evp.h>

#include <cstring>

#include <QAtomicInt>
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QSemaphore>
#include <QStringList>
#include <QTemporaryDir>

#include <memory>

#include "decrypt/decryptor/decryptorfactory.h"
#include "decrypt/decryptor/wechat4page.h"

class JPlanKeyProvider final : public IDatabaseKeyProvider
{
public:
	explicit JPlanKeyProvider(QHash<QString, QByteArray> keys)
	    : m_keys(std::move(keys))
	{
	}
	QByteArray keyFor(const QString &relativePath) const override
	{
		return m_keys.value(relativePath);
	}
	void clear() override
	{
		for (auto iterator = m_keys.begin(); iterator != m_keys.end(); ++iterator)
			iterator.value().fill(0);
		m_keys.clear();
	}

private:
	QHash<QString, QByteArray> m_keys;
};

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

static QByteArray BuildV4Page(const QByteArray &key)
{
	QByteArray content(wechat4page::PageSize - wechat4page::SaltSize - wechat4page::ReserveSize, 0);
	std::memcpy(content.data(), wechat4page::Header, sizeof(wechat4page::Header));
	const QByteArray salt(wechat4page::SaltSize, 0x5A);
	const QByteArray iv(wechat4page::IvSize, 0x2A);
	return salt + EncryptCbc(key, iv, content) + iv + QByteArray(wechat4page::ReserveSize - wechat4page::IvSize, 0);
}

static void WriteDatabase(const QString &path, const QByteArray &key)
{
	QDir().mkpath(QFileInfo(path).absolutePath());
	QFile file(path);
	ASSERT_TRUE(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
	ASSERT_EQ(file.write(BuildV4Page(key)), wechat4page::PageSize);
	file.close();
}

TEST(DatabasePlanTest, SkipsDatabasesWithoutKeyAndReportsProducedOutputs)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-plan-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString dataRoot = directory.filePath(QStringLiteral("data"));
	const QString outputRoot = directory.filePath(QStringLiteral("output"));
	const QByteArray key(32, 0x11);
	WriteDatabase(dataRoot + QStringLiteral("/contact.db"), key);
	WriteDatabase(dataRoot + QStringLiteral("/message/message_0.db"), key);
	QHash<QString, QByteArray> keys;
	keys.insert(QStringLiteral("contact.db"), key.toHex());
	auto provider = std::make_shared<JPlanKeyProvider>(keys);
	const std::unique_ptr<IWeChatDBDecryptor> decryptor = JWeChatDBDecryptorFactory::createInstance(WeChatVersion::V4Version);
	ASSERT_NE(decryptor, nullptr);
	QAtomicInt errors(0);
	QAtomicInt succeeded(-1);
	QAtomicInt total(-1);
	QStringList outputs;
	QSemaphore finished;
	decryptor->setCallbacks([](int, int, const QString &) {}, [&errors](const QString &, const QString &) { errors.ref(); },
	                        [&](int done, int count, const QStringList &produced)
	                        {
		                        succeeded.storeRelaxed(done);
		                        total.storeRelaxed(count);
		                        outputs = produced;
		                        finished.release();
	                        });
	ASSERT_TRUE(decryptor->start(dataRoot, outputRoot, provider));
	ASSERT_TRUE(finished.tryAcquire(1, 5000));
	EXPECT_EQ(errors.loadRelaxed(), 0);
	EXPECT_EQ(succeeded.loadRelaxed(), 1);
	EXPECT_EQ(total.loadRelaxed(), 2);
	ASSERT_EQ(outputs.size(), 1);
	EXPECT_EQ(outputs.first(), QDir(outputRoot).absoluteFilePath(QStringLiteral("contact.db")));
	EXPECT_TRUE(QFile::exists(outputs.first()));
	EXPECT_FALSE(QFile::exists(QDir(outputRoot).absoluteFilePath(QStringLiteral("message/message_0.db"))));
}

TEST(DatabasePlanTest, RemovesPartialOutputWhenDecryptionFails)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-plan-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString dataRoot = directory.filePath(QStringLiteral("data"));
	const QString outputRoot = directory.filePath(QStringLiteral("output"));
	const QByteArray key(32, 0x11);
	WriteDatabase(dataRoot + QStringLiteral("/contact.db"), key);
	QHash<QString, QByteArray> keys;
	keys.insert(QStringLiteral("contact.db"), QByteArray(32, 0x22).toHex());
	auto provider = std::make_shared<JPlanKeyProvider>(keys);
	const std::unique_ptr<IWeChatDBDecryptor> decryptor = JWeChatDBDecryptorFactory::createInstance(WeChatVersion::V4Version);
	ASSERT_NE(decryptor, nullptr);
	QAtomicInt errors(0);
	QString reason;
	QAtomicInt succeeded(-1);
	QStringList outputs;
	QSemaphore finished;
	decryptor->setCallbacks(
	    [](int, int, const QString &) {},
	    [&errors, &reason](const QString &, const QString &detail)
	    {
		    errors.ref();
		    reason = detail;
	    },
	    [&](int done, int, const QStringList &produced)
	    {
		    succeeded.storeRelaxed(done);
		    outputs = produced;
		    finished.release();
	    });
	ASSERT_TRUE(decryptor->start(dataRoot, outputRoot, provider));
	ASSERT_TRUE(finished.tryAcquire(1, 5000));
	EXPECT_EQ(errors.loadRelaxed(), 1);
	EXPECT_EQ(succeeded.loadRelaxed(), 0);
	EXPECT_TRUE(outputs.isEmpty());
	EXPECT_TRUE(reason.contains(QStringLiteral("database header mismatch")) || reason.contains(QStringLiteral("HMAC mismatch")) ||
	            reason.contains(QStringLiteral("cannot decrypt page")));
	EXPECT_FALSE(QFile::exists(QDir(outputRoot).absoluteFilePath(QStringLiteral("contact.db"))));
}
