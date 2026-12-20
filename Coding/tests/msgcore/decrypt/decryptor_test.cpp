#define NOMINMAX
#include <windows.h>

#include <gtest/gtest.h>
#include <openssl/evp.h>
#include <QAtomicInt>
#include <QByteArray>
#include <QDir>
#include <QCryptographicHash>
#include <QFile>
#include <QHash>
#include <QMessageAuthenticationCode>
#include <QSemaphore>
#include <QTemporaryDir>
#include <QThread>
#include "junuobase/qt.h"

#include "decrypt/decryptor/decryptorfactory.h"
#include "decrypt/decryptor/abstractwechatdbdecryptor.h"
#include <new>
static constexpr int PageSize = 4096;
static constexpr int ReserveSize = 48;
static QByteArray Pbkdf2(const QByteArray &password, const QByteArray &salt, int iterations, int length)
{
	QByteArray key(length, 0);
	const int result = PKCS5_PBKDF2_HMAC(password.constData(), password.size(), reinterpret_cast<const unsigned char *>(salt.constData()), salt.size(),
	                                     iterations, EVP_sha1(), length, reinterpret_cast<unsigned char *>(key.data()));
	if (result != 1)
		return QByteArray();
	return key;
}
static QByteArray EncryptCbc(const QByteArray &key, const QByteArray &iv, const QByteArray &plainText)
{
	QByteArray cipherText(plainText.size() + 16, 0);
	EVP_CIPHER_CTX *context = EVP_CIPHER_CTX_new();
	int written = 0;
	int finalWritten = 0;
	EVP_EncryptInit_ex(context, EVP_aes_256_cbc(), nullptr, reinterpret_cast<const unsigned char *>(key.constData()),
	                   reinterpret_cast<const unsigned char *>(iv.constData()));
	EVP_CIPHER_CTX_set_padding(context, 0);
	EVP_EncryptUpdate(context, reinterpret_cast<unsigned char *>(cipherText.data()), &written, reinterpret_cast<const unsigned char *>(plainText.constData()),
	                  plainText.size());
	EVP_EncryptFinal_ex(context, reinterpret_cast<unsigned char *>(cipherText.data()) + written, &finalWritten);
	EVP_CIPHER_CTX_free(context);
	cipherText.resize(written + finalWritten);
	return cipherText;
}
static QByteArray BuildEncryptedDatabase(const QByteArray &key)
{
	const QByteArray salt = QByteArray::fromHex("000102030405060708090a0b0c0d0e0f");
	QByteArray macSalt(salt.size(), 0);
	for (qsizetype i = 0; i < salt.size(); ++i)
		macSalt[i] = static_cast<char>(salt[i] ^ 58);
	const QByteArray encryptionKey = Pbkdf2(key, salt, 64000, 32);
	const QByteArray macKey = Pbkdf2(encryptionKey, macSalt, 2, 32);
	const QByteArray content(PageSize - 16 - ReserveSize, 0);
	const QByteArray iv(16, 0x2A);
	const QByteArray cipher = EncryptCbc(encryptionKey, iv, content);
	QMessageAuthenticationCode mac(QCryptographicHash::Sha1);
	mac.setKey(macKey);
	mac.addData(cipher + iv);
	mac.addData(QByteArray::fromHex("01000000"));
	return salt + cipher + iv + mac.result() + QByteArray(12, 0);
}
static QByteArray BuildTwoPageDatabase(const QByteArray &key, QByteArray &page0Content, QByteArray &page1Content, QByteArray &page0Reserve,
                                       QByteArray &page1Reserve)
{
	const QByteArray salt = QByteArray::fromHex("000102030405060708090a0b0c0d0e0f");
	QByteArray macSalt(salt.size(), 0);
	for (qsizetype i = 0; i < salt.size(); ++i)
		macSalt[i] = static_cast<char>(salt[i] ^ 58);
	const QByteArray encryptionKey = Pbkdf2(key, salt, 64000, 32);
	const QByteArray macKey = Pbkdf2(encryptionKey, macSalt, 2, 32);
	page0Content = QByteArray(PageSize - 16 - ReserveSize, 0);
	for (qsizetype i = 0; i < page0Content.size(); ++i)
		page0Content[i] = static_cast<char>(i % 251);
	page1Content = QByteArray(PageSize - ReserveSize, 0);
	for (qsizetype i = 0; i < page1Content.size(); ++i)
		page1Content[i] = static_cast<char>((i + 7) % 251);
	const QByteArray iv0(16, 0x2A);
	const QByteArray iv1(16, 0x35);
	const QByteArray cipher0 = EncryptCbc(encryptionKey, iv0, page0Content);
	const QByteArray cipher1 = EncryptCbc(encryptionKey, iv1, page1Content);
	auto authenticate = [&macKey](const QByteArray &cipher, const QByteArray &iv, quint32 pageNumber)
	{
		QMessageAuthenticationCode mac(QCryptographicHash::Sha1);
		mac.setKey(macKey);
		mac.addData(cipher + iv);
		QByteArray number(4, 0);
		for (int index = 0; index < 4; ++index)
			number[index] = static_cast<char>(pageNumber >> (index * 8));
		mac.addData(number);
		return mac.result();
	};
	page0Reserve = iv0 + authenticate(cipher0, iv0, 1) + QByteArray(12, 0);
	page1Reserve = iv1 + authenticate(cipher1, iv1, 2) + QByteArray(12, 0);
	return salt + cipher0 + page0Reserve + cipher1 + page1Reserve;
}
class JTestKeyProvider final : public IDatabaseKeyProvider
{
public:
	explicit JTestKeyProvider(QHash<QString, QByteArray> keys)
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
		m_cleared = true;
	}
	bool cleared() const
	{
		return m_cleared;
	}

private:
	QHash<QString, QByteArray> m_keys;
	bool m_cleared = false;
};
TEST(WeChatDBDecryptorTest, DecryptsSyntheticDatabase)
{
	const QByteArray key(32, 0x11);
	QByteArray page0Content;
	QByteArray page1Content;
	QByteArray page0Reserve;
	QByteArray page1Reserve;
	const QByteArray encrypted = BuildTwoPageDatabase(key, page0Content, page1Content, page0Reserve, page1Reserve);
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-decryptor-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString sourcePath = directory.filePath(QStringLiteral("source.db"));
	const QString outputPath = directory.filePath(QStringLiteral("output.db"));
	QFile sourceFile(sourcePath);
	ASSERT_TRUE(sourceFile.open(QIODevice::WriteOnly));
	sourceFile.write(encrypted);
	sourceFile.close();
	const std::unique_ptr<IWeChatDBDecryptor> decryptor = JWeChatDBDecryptorFactory::createInstance(WeChatVersion::V39Version);
	ASSERT_NE(decryptor, nullptr);
	ASSERT_TRUE(decryptor->decryptFile(sourcePath, outputPath, key.toHex()));
	QFile outputFile(outputPath);
	ASSERT_TRUE(outputFile.open(QIODevice::ReadOnly));
	const QByteArray decrypted = outputFile.readAll();
	outputFile.close();
	const QByteArray header = QByteArray::fromHex("53514c69746520666f726d6174203300");
	const QByteArray expected = header + page0Content + page0Reserve + page1Content + page1Reserve;
	EXPECT_EQ(decrypted, expected);
}

TEST(WeChatDBDecryptorTest, RejectsALaterPageWithAnInvalidHmac)
{
	const QByteArray key(32, 0x11);
	QByteArray page0Content;
	QByteArray page1Content;
	QByteArray page0Reserve;
	QByteArray page1Reserve;
	QByteArray encrypted = BuildTwoPageDatabase(key, page0Content, page1Content, page0Reserve, page1Reserve);
	encrypted[PageSize + 100] = static_cast<char>(encrypted.at(PageSize + 100) ^ 0x5A);
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-decryptor-hmac-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString sourcePath = directory.filePath(QStringLiteral("source.db"));
	const QString outputPath = directory.filePath(QStringLiteral("output.db"));
	QFile sourceFile(sourcePath);
	ASSERT_TRUE(sourceFile.open(QIODevice::WriteOnly));
	sourceFile.write(encrypted);
	sourceFile.close();
	const std::unique_ptr<IWeChatDBDecryptor> decryptor = JWeChatDBDecryptorFactory::createInstance(WeChatVersion::V39Version);
	ASSERT_NE(decryptor, nullptr);
	QString error;
	EXPECT_FALSE(decryptor->decryptFile(sourcePath, outputPath, key.toHex(), &error));
	EXPECT_EQ(error, QStringLiteral("HMAC mismatch"));
	EXPECT_FALSE(QFile::exists(outputPath));
}

TEST(WeChatDBDecryptorTest, DecryptsDatabasesWithDifferentKeys)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-decryptor-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString dataRoot = directory.filePath(QStringLiteral("data"));
	const QString outputRoot = directory.filePath(QStringLiteral("output"));
	ASSERT_TRUE(QDir().mkpath(dataRoot + QStringLiteral("/nested")));
	const QByteArray keyA(32, 0x11);
	const QByteArray keyB(32, 0x22);
	QFile fileA(dataRoot + QStringLiteral("/a.db"));
	ASSERT_TRUE(fileA.open(QIODevice::WriteOnly));
	fileA.write(BuildEncryptedDatabase(keyA));
	fileA.close();
	QFile fileB(dataRoot + QStringLiteral("/nested/b.db"));
	ASSERT_TRUE(fileB.open(QIODevice::WriteOnly));
	fileB.write(BuildEncryptedDatabase(keyB));
	fileB.close();
	QHash<QString, QByteArray> keys;
	keys.insert(QStringLiteral("a.db"), keyA.toHex());
	keys.insert(QStringLiteral("nested/b.db"), keyB.toHex());
	auto provider = std::make_shared<JTestKeyProvider>(keys);
	const std::unique_ptr<IWeChatDBDecryptor> decryptor = JWeChatDBDecryptorFactory::createInstance(WeChatVersion::V39Version);
	ASSERT_NE(decryptor, nullptr);
	QAtomicInt progressCount(0);
	QAtomicInt succeeded(-1);
	QSemaphore finished;
	decryptor->setCallbacks([&progressCount](int, int, const QString &) { progressCount.ref(); }, [](const QString &, const QString &) {},
	                        [&](int done, int total, const QStringList &)
	                        {
		                        succeeded.storeRelaxed(done);
		                        finished.release(total);
	                        });
	ASSERT_TRUE(decryptor->start(dataRoot, outputRoot, provider));
	ASSERT_TRUE(finished.tryAcquire(1, 5000));
	EXPECT_EQ(succeeded.loadRelaxed(), 2);
	EXPECT_EQ(progressCount.loadRelaxed(), 2);
	EXPECT_TRUE(provider->cleared());
	const QByteArray header = QByteArray::fromHex("53514c69746520666f726d6174203300");
	for (const QString &relativePath : {QStringLiteral("a.db"), QStringLiteral("nested/b.db")})
	{
		QFile outputFile(QDir(outputRoot).absoluteFilePath(relativePath));
		ASSERT_TRUE(outputFile.open(QIODevice::ReadOnly));
		EXPECT_EQ(outputFile.read(16), header);
	}
}
TEST(WeChatDBDecryptorTest, RejectsWrongKey)
{
	const QByteArray key(32, 0x22);
	const QByteArray salt = QByteArray::fromHex("000102030405060708090a0b0c0d0e0f");
	const QByteArray page(PageSize, 0);
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-decryptor-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString sourcePath = directory.filePath(QStringLiteral("source.db"));
	const QString outputPath = directory.filePath(QStringLiteral("output.db"));
	QFile sourceFile(sourcePath);
	ASSERT_TRUE(sourceFile.open(QIODevice::WriteOnly));
	sourceFile.write(salt + page);
	sourceFile.close();
	const std::unique_ptr<IWeChatDBDecryptor> decryptor = JWeChatDBDecryptorFactory::createInstance(WeChatVersion::V39Version);
	ASSERT_NE(decryptor, nullptr);
	EXPECT_FALSE(decryptor->decryptFile(sourcePath, outputPath, key.toHex()));
}

static QByteArray BuildV4Database(const QByteArray &key, QByteArray &page0Content, QByteArray &page1Content)
{
	const QByteArray salt = QByteArray::fromHex("000102030405060708090a0b0c0d0e0f");
	page0Content = QByteArray(4000, 0);
	for (qsizetype i = 0; i < page0Content.size(); ++i)
		page0Content[i] = static_cast<char>((i + 3) % 251);
	page0Content.replace(0, 8, QByteArray::fromHex("1000020250402020"));
	page1Content = QByteArray(4016, 0);
	for (qsizetype i = 0; i < page1Content.size(); ++i)
		page1Content[i] = static_cast<char>((i + 11) % 251);
	const QByteArray iv0(16, 0x2A);
	const QByteArray iv1(16, 0x35);
	const QByteArray cipher0 = EncryptCbc(key, iv0, page0Content);
	const QByteArray cipher1 = EncryptCbc(key, iv1, page1Content);
	return salt + cipher0 + iv0 + QByteArray(64, 0) + cipher1 + iv1 + QByteArray(64, 0);
}
TEST(WeChatDBDecryptorTest, DecryptsV4SyntheticDatabase)
{
	const QByteArray key(32, 0x11);
	QByteArray page0Content;
	QByteArray page1Content;
	const QByteArray encrypted = BuildV4Database(key, page0Content, page1Content);
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-decryptor-v4-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString sourcePath = directory.filePath(QStringLiteral("source.db"));
	const QString outputPath = directory.filePath(QStringLiteral("output.db"));
	QFile sourceFile(sourcePath);
	ASSERT_TRUE(sourceFile.open(QIODevice::WriteOnly));
	sourceFile.write(encrypted);
	sourceFile.close();
	const std::unique_ptr<IWeChatDBDecryptor> decryptor = JWeChatDBDecryptorFactory::createInstance(WeChatVersion::V4Version);
	ASSERT_NE(decryptor, nullptr);
	ASSERT_TRUE(decryptor->decryptFile(sourcePath, outputPath, key.toHex()));
	QFile outputFile(outputPath);
	ASSERT_TRUE(outputFile.open(QIODevice::ReadOnly));
	const QByteArray decrypted = outputFile.readAll();
	outputFile.close();
	const QByteArray header = QByteArray::fromHex("53514c69746520666f726d6174203300");
	const QByteArray expected = header + page0Content + QByteArray(80, 0) + page1Content + QByteArray(80, 0);
	EXPECT_EQ(decrypted, expected);
}

TEST(PageFileTest, RejectsKeyOrVectorOfTheWrongLength)
{
	const QByteArray cipherText(32, 0x5A);
	EXPECT_EQ(junuo::qt::crypto::Aes256CbcDecrypt(QByteArray(32, 0x01), QByteArray(16, 0x02), cipherText).size(), cipherText.size());
	EXPECT_TRUE(junuo::qt::crypto::Aes256CbcDecrypt(QByteArray(16, 0x01), QByteArray(16, 0x02), cipherText).isEmpty());
	EXPECT_TRUE(junuo::qt::crypto::Aes256CbcDecrypt(QByteArray(32, 0x01), QByteArray(8, 0x02), cipherText).isEmpty());
}

TEST(WeChatDBDecryptorTest, RejectsKeyMaterialThatIsNotHexadecimal)
{
	const QByteArray key(32, 0x11);
	QByteArray page0Content;
	QByteArray page1Content;
	const QByteArray encrypted = BuildV4Database(key, page0Content, page1Content);
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-decryptor-v4-key-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString sourcePath = directory.filePath(QStringLiteral("source.db"));
	const QString outputPath = directory.filePath(QStringLiteral("output.db"));
	QFile sourceFile(sourcePath);
	ASSERT_TRUE(sourceFile.open(QIODevice::WriteOnly));
	sourceFile.write(encrypted);
	sourceFile.close();
	const std::unique_ptr<IWeChatDBDecryptor> decryptor = JWeChatDBDecryptorFactory::createInstance(WeChatVersion::V4Version);
	ASSERT_NE(decryptor, nullptr);
	QString error;
	EXPECT_FALSE(decryptor->decryptFile(sourcePath, outputPath, QByteArray(64, 'z'), &error));
	EXPECT_EQ(error, QStringLiteral("invalid key material"));
	const std::unique_ptr<IWeChatDBDecryptor> legacy = JWeChatDBDecryptorFactory::createInstance(WeChatVersion::V39Version);
	ASSERT_NE(legacy, nullptr);
	QString legacyError;
	EXPECT_FALSE(legacy->decryptFile(sourcePath, outputPath, QByteArray(64, 'z'), &legacyError));
	EXPECT_EQ(legacyError, QStringLiteral("invalid key material"));
}

TEST(WeChatDBDecryptorTest, ReportsHeaderMismatchForAWrongKey)
{
	const QByteArray key(32, 0x11);
	QByteArray page0Content;
	QByteArray page1Content;
	const QByteArray encrypted = BuildV4Database(key, page0Content, page1Content);
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-decryptor-v4-header-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString sourcePath = directory.filePath(QStringLiteral("source.db"));
	const QString outputPath = directory.filePath(QStringLiteral("output.db"));
	QFile sourceFile(sourcePath);
	ASSERT_TRUE(sourceFile.open(QIODevice::WriteOnly));
	sourceFile.write(encrypted);
	sourceFile.close();
	const std::unique_ptr<IWeChatDBDecryptor> decryptor = JWeChatDBDecryptorFactory::createInstance(WeChatVersion::V4Version);
	ASSERT_NE(decryptor, nullptr);
	QString error;
	EXPECT_FALSE(decryptor->decryptFile(sourcePath, outputPath, QByteArray(32, 0x77).toHex(), &error));
	EXPECT_EQ(error, QStringLiteral("database header mismatch"));
}

TEST(WeChatDBDecryptorTest, StopsAllWorkBeforeDestruction)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-decryptor-stop-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString dataRoot = directory.filePath(QStringLiteral("data"));
	const QString outputRoot = directory.filePath(QStringLiteral("output"));
	ASSERT_TRUE(QDir().mkpath(dataRoot));
	const QByteArray key(32, 0x11);
	QHash<QString, QByteArray> keys;
	for (int index = 0; index < 8; ++index)
	{
		const QString relativePath = QStringLiteral("db%1.db").arg(index);
		QFile file(dataRoot + QStringLiteral("/") + relativePath);
		ASSERT_TRUE(file.open(QIODevice::WriteOnly));
		file.write(BuildEncryptedDatabase(key));
		file.close();
		keys.insert(relativePath, key.toHex());
	}
	auto provider = std::make_shared<JTestKeyProvider>(keys);
	const std::unique_ptr<IWeChatDBDecryptor> decryptor = JWeChatDBDecryptorFactory::createInstance(WeChatVersion::V39Version);
	ASSERT_NE(decryptor, nullptr);
	decryptor->stop();
	QAtomicInt events(0);
	decryptor->setCallbacks([&events](int, int, const QString &) { events.ref(); }, [&events](const QString &, const QString &) { events.ref(); },
	                        [&events](int, int, const QStringList &) { events.ref(); });
	ASSERT_TRUE(decryptor->start(dataRoot, outputRoot, provider));
	decryptor->stop();
	const int settled = events.loadRelaxed();
	QThread::msleep(100);
	EXPECT_EQ(events.loadRelaxed(), settled);
	decryptor->stop();
}

TEST(WeChatDBDecryptorTest, ReportsFinishedAfterStop)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-decryptor-finish-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString dataRoot = directory.filePath(QStringLiteral("data"));
	const QString outputRoot = directory.filePath(QStringLiteral("output"));
	ASSERT_TRUE(QDir().mkpath(dataRoot));
	const QByteArray key(32, 0x11);
	QHash<QString, QByteArray> keys;
	for (int index = 0; index < 6; ++index)
	{
		const QString relativePath = QStringLiteral("db%1.db").arg(index);
		QFile file(dataRoot + QStringLiteral("/") + relativePath);
		ASSERT_TRUE(file.open(QIODevice::WriteOnly));
		file.write(BuildEncryptedDatabase(key));
		file.close();
		keys.insert(relativePath, key.toHex());
	}
	const std::unique_ptr<IWeChatDBDecryptor> decryptor = JWeChatDBDecryptorFactory::createInstance(WeChatVersion::V39Version);
	ASSERT_NE(decryptor, nullptr);
	QSemaphore finished(0);
	QAtomicInt finishedCount(0);
	decryptor->setCallbacks([](int, int, const QString &) {}, [](const QString &, const QString &) {},
	                        [&finished, &finishedCount](int, int, const QStringList &) { finishedCount.ref(); finished.release(); });
	ASSERT_TRUE(decryptor->start(dataRoot, outputRoot, std::make_shared<JTestKeyProvider>(keys)));
	decryptor->stop();
	EXPECT_TRUE(finished.tryAcquire(1, 10000));
	QThread::msleep(100);
	EXPECT_EQ(finishedCount.loadRelaxed(), 1);
}

TEST(WeChatDBDecryptorTest, DestroysWhileWorkIsRunning)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-decryptor-drop-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString dataRoot = directory.filePath(QStringLiteral("data"));
	const QString outputRoot = directory.filePath(QStringLiteral("output"));
	ASSERT_TRUE(QDir().mkpath(dataRoot));
	const QByteArray key(32, 0x11);
	QHash<QString, QByteArray> keys;
	for (int index = 0; index < 8; ++index)
	{
		const QString relativePath = QStringLiteral("db%1.db").arg(index);
		QFile file(dataRoot + QStringLiteral("/") + relativePath);
		ASSERT_TRUE(file.open(QIODevice::WriteOnly));
		file.write(BuildEncryptedDatabase(key));
		file.close();
		keys.insert(relativePath, key.toHex());
	}
	for (int iteration = 0; iteration < 5; ++iteration)
	{
		const std::unique_ptr<IWeChatDBDecryptor> running = JWeChatDBDecryptorFactory::createInstance(WeChatVersion::V39Version);
		ASSERT_NE(running, nullptr);
		ASSERT_TRUE(running->start(dataRoot, outputRoot, std::make_shared<JTestKeyProvider>(keys)));
	}
}

TEST(WeChatDBDecryptorTest, CancellationDuringStartScanIsNotLost)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-decryptor-cancel-scan-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString dataRoot = directory.filePath(QStringLiteral("data"));
	const QString outputRoot = directory.filePath(QStringLiteral("output"));
	ASSERT_TRUE(QDir().mkpath(dataRoot));
	QFile source(dataRoot + QStringLiteral("/a.db"));
	ASSERT_TRUE(source.open(QIODevice::WriteOnly));
	source.write(QByteArray(4096, 0));
	source.close();
	const std::unique_ptr<IWeChatDBDecryptor> decryptor = JWeChatDBDecryptorFactory::createInstance(WeChatVersion::V39Version);
	ASSERT_NE(decryptor, nullptr);
	QAtomicInt events(0);
	decryptor->setCallbacks([&events](int, int, const QString &) { events.ref(); }, [&events](const QString &, const QString &) { events.ref(); },
	                        [&events](int, int, const QStringList &) { events.ref(); });
	QSemaphore entered(0);
	QSemaphore proceed(0);
	QAtomicInt firstCall(1);
	auto cancelled = [&entered, &proceed, &firstCall]() {
		if (firstCall.fetchAndStoreOrdered(0) == 1)
		{
			entered.release();
			proceed.acquire();
		}
		return false;
	};
	bool started = true;
	QThread *starter = QThread::create([&] {
		started = decryptor->start(dataRoot, outputRoot, std::make_shared<JTestKeyProvider>(QHash<QString, QByteArray>()), cancelled);
	});
	starter->start();
	ASSERT_TRUE(entered.tryAcquire(1, 5000));
	decryptor->cancel();
	proceed.release();
	ASSERT_TRUE(starter->wait(5000));
	delete starter;
	EXPECT_FALSE(started);
	EXPECT_EQ(events.loadRelaxed(), 0);
}

TEST(WeChatDBDecryptorTest, HonoursCancellationPredicateBeforeStartingWorkers)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-decryptor-cancel-predicate-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString dataRoot = directory.filePath(QStringLiteral("data"));
	const QString outputRoot = directory.filePath(QStringLiteral("output"));
	ASSERT_TRUE(QDir().mkpath(dataRoot));
	QFile source(dataRoot + QStringLiteral("/a.db"));
	ASSERT_TRUE(source.open(QIODevice::WriteOnly));
	source.write(QByteArray(4096, 0));
	source.close();
	const std::unique_ptr<IWeChatDBDecryptor> decryptor = JWeChatDBDecryptorFactory::createInstance(WeChatVersion::V39Version);
	ASSERT_NE(decryptor, nullptr);
	QAtomicInt events(0);
	decryptor->setCallbacks([&events](int, int, const QString &) { events.ref(); }, [&events](const QString &, const QString &) { events.ref(); },
	                        [&events](int, int, const QStringList &) { events.ref(); });
	const bool started = decryptor->start(dataRoot, outputRoot, std::make_shared<JTestKeyProvider>(QHash<QString, QByteArray>()), [] { return true; });
	EXPECT_FALSE(started);
	QThread::msleep(50);
	EXPECT_EQ(events.loadRelaxed(), 0);
}

class JThrowingDecryptor final : public AbstractWeChatDBDecryptor
{
public:
	bool decryptFile(const QString &, const QString &, const QByteArray &, QString *errorMessage) const override
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("synthetic failure");
		throw std::bad_alloc();
	}
};

TEST(WeChatDBDecryptorTest, ReportsUnexpectedFailureInsteadOfTerminating)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-decryptor-throw-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString dataRoot = directory.filePath(QStringLiteral("data"));
	const QString outputRoot = directory.filePath(QStringLiteral("output"));
	ASSERT_TRUE(QDir().mkpath(dataRoot));
	QFile source(dataRoot + QStringLiteral("/a.db"));
	ASSERT_TRUE(source.open(QIODevice::WriteOnly));
	source.write(QByteArray(4096, 0));
	source.close();
	QHash<QString, QByteArray> keys;
	keys.insert(QStringLiteral("a.db"), QByteArray(32, 0x11).toHex());
	JThrowingDecryptor decryptor;
	QSemaphore finished;
	QAtomicInt errors(0);
	QAtomicInt succeeded(-1);
	QAtomicInt totalSeen(-1);
	decryptor.setCallbacks([](int, int, const QString &) {}, [&errors](const QString &, const QString &reason) {
		EXPECT_FALSE(reason.isEmpty());
		errors.ref();
	}, [&](int done, int total, const QStringList &) {
		succeeded.storeRelaxed(done);
		totalSeen.storeRelaxed(total);
		finished.release();
	});
	ASSERT_TRUE(decryptor.start(dataRoot, outputRoot, std::make_shared<JTestKeyProvider>(keys)));
	ASSERT_TRUE(finished.tryAcquire(1, 5000));
	EXPECT_EQ(errors.loadRelaxed(), 1);
	EXPECT_EQ(succeeded.loadRelaxed(), 0);
	EXPECT_EQ(totalSeen.loadRelaxed(), 1);
}

TEST(PageFileTest, MapsTheFileAndReleasesTheMapping)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-pagefile-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	const QString sourcePath = directory.filePath(QStringLiteral("source.db"));
	QByteArray content(PageSize * 2, 0);
	for (qsizetype index = 0; index < content.size(); ++index)
		content[index] = static_cast<char>(index % 251);
	{
		QFile source(sourcePath);
		ASSERT_TRUE(source.open(QIODevice::WriteOnly));
		ASSERT_EQ(source.write(content), content.size());
	}
	{
		junuo::qt::fs::FileMapper image;
		QString error;
		ASSERT_TRUE(image.open(sourcePath, &error)) << error.toStdString();
		EXPECT_EQ(image.size(), content.size());
		EXPECT_EQ(std::memcmp(image.data(), content.constData(), static_cast<std::size_t>(content.size())), 0);
		MEMORY_BASIC_INFORMATION mappedRegion{};
		ASSERT_EQ(VirtualQuery(image.data(), &mappedRegion, sizeof(mappedRegion)), sizeof(mappedRegion));
		EXPECT_EQ(mappedRegion.Type, MEM_MAPPED);
	}
	EXPECT_TRUE(QFile::remove(sourcePath));
}

TEST(PageFileTest, ReportsAFileThatCannotBeOpened)
{
	junuo::qt::fs::FileMapper image;
	QString error;
	EXPECT_FALSE(image.open(QDir::currentPath() + QStringLiteral("/msgcore-missing-source.db"), &error));
	EXPECT_EQ(error, QStringLiteral("cannot open source file"));
	EXPECT_EQ(image.data(), nullptr);
	EXPECT_EQ(image.size(), 0);
}
