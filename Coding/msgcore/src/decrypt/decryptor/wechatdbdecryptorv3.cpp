#include "decrypt/decryptor/wechatdbdecryptorv3.h"

#include <windows.h>

#include <openssl/evp.h>

#include <QByteArray>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QMessageAuthenticationCode>

#include "decrypt/decryptor/decryptorfactory.h"
#include "decrypt/decryptor/pagefile.h"

static constexpr int gs_keySize = 32;
static constexpr int gs_pageSize = 4096;

static QByteArray Pbkdf2Hmac(const QByteArray &password, const QByteArray &salt, int iterations, int length)
{
	QByteArray key(length, 0);
	const int result = PKCS5_PBKDF2_HMAC(password.constData(), password.size(), reinterpret_cast<const unsigned char *>(salt.constData()), salt.size(),
	                                     iterations, EVP_sha1(), length, reinterpret_cast<unsigned char *>(key.data()));
	if (result != 1)
		return QByteArray();
	return key;
}

static bool DeriveKeys(const QByteArray &salt, const QByteArray &hexKey, QByteArray &encryptionKey, QByteArray &macKey)
{
	QByteArray macSalt;
	for (const auto &ch : salt)
		macSalt.append(ch ^ 58);
	QByteArray password = QByteArray::fromHex(hexKey);
	if (password.size() != gs_keySize)
	{
		password.fill(0);
		return false;
	}
	encryptionKey = Pbkdf2Hmac(password, salt, 64000, gs_keySize);
	password.fill(0);
	if (encryptionKey.isEmpty())
		return false;
	macKey = Pbkdf2Hmac(encryptionKey, macSalt, 2, gs_keySize);
	if (macKey.isEmpty())
	{
		encryptionKey.fill(0);
		return false;
	}
	return true;
}

static bool VerifyFirstPage(const QByteArray &firstPage, const QByteArray &macKey)
{
	QMessageAuthenticationCode hashMac(QCryptographicHash::Sha1);
	hashMac.setKey(macKey);
	hashMac.addData(firstPage.left(4064 - 16));
	hashMac.addData(QByteArray::fromHex("01000000"));
	return hashMac.result().compare(firstPage.mid(firstPage.size() - 32, 20)) == 0;
}

static bool WriteDecryptedPage(QFile &output, const QByteArray &page, const QByteArray &encryptionKey, bool firstPage)
{
	const QByteArray plainPage = Aes256CbcDecrypt(encryptionKey, page.mid(page.size() - 48, 16), page.left(page.size() - 48));
	if (plainPage.size() != page.size() - 48)
		return false;
	if (firstPage && output.write(QByteArray::fromHex(SqliteHeaderHex)) != 16)
		return false;
	if (output.write(plainPage) != plainPage.size())
		return false;
	if (output.write(page.right(48)) != 48)
		return false;
	return output.error() == QFileDevice::NoError;
}

static bool OpenAndMap(const QString &sourcePath, QFile &inputFile, uchar *&mappedData, qint64 &fileSize, QString *errorMessage)
{
	if (!QFileInfo::exists(sourcePath) || !inputFile.open(QIODevice::ReadOnly))
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("cannot open source file");
		return false;
	}
	fileSize = inputFile.size();
	mappedData = inputFile.map(0, fileSize);
	inputFile.close();
	if (!mappedData && errorMessage)
		*errorMessage = QStringLiteral("cannot map source file");
	return mappedData != nullptr;
}

bool JWeChatDBDecryptorV3::decryptFile(const QString &sourcePath, const QString &outputPath, const QByteArray &key, QString *errorMessage) const
{
	if (key.length() != 64)
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("invalid key length");
		return false;
	}
	QByteArray keyMaterial = QByteArray::fromHex(key);
	if (keyMaterial.size() != gs_keySize)
	{
		keyMaterial.fill(0);
		if (errorMessage)
			*errorMessage = QStringLiteral("invalid key material");
		return false;
	}
	keyMaterial.fill(0);
	QFile inputFile(sourcePath);
	uchar *inputFileMapPtr = nullptr;
	qint64 inputFileSize = 0;
	if (!OpenAndMap(sourcePath, inputFile, inputFileMapPtr, inputFileSize, errorMessage))
		return false;
	if (inputFileSize < gs_pageSize || inputFileSize % gs_pageSize != 0)
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("invalid database size");
		return false;
	}
	const QByteArray salt = QByteArray::fromRawData(reinterpret_cast<const char *>(inputFileMapPtr), 16);
	const QByteArray firstPage = QByteArray::fromRawData(reinterpret_cast<const char *>(inputFileMapPtr + 16), gs_pageSize - 16);
	QByteArray encryptionKey;
	QByteArray macKey;
	if (!DeriveKeys(salt, key, encryptionKey, macKey))
	{
		encryptionKey.fill(0);
		macKey.fill(0);
		if (errorMessage)
			*errorMessage = QStringLiteral("cannot derive the database key");
		return false;
	}
	if (!VerifyFirstPage(firstPage, macKey))
	{
		encryptionKey.fill(0);
		macKey.fill(0);
		if (errorMessage)
			*errorMessage = QStringLiteral("HMAC mismatch");
		return false;
	}
	QFile outputFile(outputPath);
	if (!OpenOutputFile(outputFile, outputPath, errorMessage))
	{
		encryptionKey.fill(0);
		macKey.fill(0);
		return false;
	}
	bool written = WriteDecryptedPage(outputFile, firstPage, encryptionKey, true);
	for (qint64 offset = gs_pageSize; written && offset < inputFileSize; offset += gs_pageSize)
	{
		const QByteArray page = QByteArray::fromRawData(reinterpret_cast<const char *>(inputFileMapPtr + offset), gs_pageSize);
		written = WriteDecryptedPage(outputFile, page, encryptionKey, false);
	}
	outputFile.close();
	encryptionKey.fill(0);
	macKey.fill(0);
	if (!written)
	{
		QFile::remove(outputPath);
		if (errorMessage)
			*errorMessage = QStringLiteral("cannot decrypt or write output file");
	}
	return written;
}

DECLAREFACTORY_DB_DECRYPTOR(WeChatVersion::V39Version, JWeChatDBDecryptorV3, JWeChatDBDecryptorV3);
