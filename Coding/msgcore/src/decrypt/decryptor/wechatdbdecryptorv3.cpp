#include "decrypt/decryptor/wechatdbdecryptorv3.h"

#include <windows.h>

#include <openssl/evp.h>

#include <limits>

#include <QByteArray>
#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QMessageAuthenticationCode>

#include "junuobase/qt.h"

#include "decrypt/decryptor/decryptorfactory.h"
#include "utils/utils.h"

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

static bool VerifyPage(const QByteArray &page, int pageSize, std::uint32_t pageNumber, const QByteArray &macKey)
{
	const int authenticatedLength = pageSize - 32;
	if (page.size() != pageSize || authenticatedLength < 0)
		return false;
	QMessageAuthenticationCode hashMac(QCryptographicHash::Sha1);
	hashMac.setKey(macKey);
	hashMac.addData(page.constData(), authenticatedLength);
	const std::uint8_t number[4] = {
		static_cast<std::uint8_t>(pageNumber), static_cast<std::uint8_t>(pageNumber >> 8), static_cast<std::uint8_t>(pageNumber >> 16),
		static_cast<std::uint8_t>(pageNumber >> 24)};
	hashMac.addData(reinterpret_cast<const char *>(number), sizeof(number));
	return hashMac.result().compare(page.mid(authenticatedLength, 20)) == 0;
}

static bool WriteDecryptedPage(QFile &output, junuo::qt::crypto::Aes256CbcDecryptor &decryptor, const uchar *page, int pageSize,
                               QByteArray &plainText, bool firstPage)
{
	const int cipherLength = pageSize - 48;
	if (plainText.size() < cipherLength)
		return false;
	if (!decryptor.decrypt(page + cipherLength, page, cipherLength, reinterpret_cast<uchar *>(plainText.data())))
		return false;
	if (firstPage && output.write(QByteArray::fromHex(utils::SqliteHeaderHex)) != 16)
		return false;
	if (output.write(plainText.constData(), cipherLength) != cipherLength)
		return false;
	if (output.write(reinterpret_cast<const char *>(page + cipherLength), 48) != 48)
		return false;
	return output.error() == QFileDevice::NoError;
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
	junuo::qt::fs::FileMapper sourceImage;
	if (!sourceImage.open(sourcePath, errorMessage))
		return false;
	const qint64 inputFileSize = sourceImage.size();
	const uchar *inputFileMapPtr = sourceImage.data();
	if (inputFileSize < gs_pageSize || inputFileSize % gs_pageSize != 0)
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("invalid database size");
		return false;
	}
	const QByteArray salt = QByteArray::fromRawData(reinterpret_cast<const char *>(inputFileMapPtr), 16);
	const QByteArray firstPage = QByteArray::fromRawData(reinterpret_cast<const char *>(inputFileMapPtr + 16), gs_pageSize - 16);
	const quint64 pageCount = static_cast<quint64>(inputFileSize / gs_pageSize);
	if (pageCount > (std::numeric_limits<std::uint32_t>::max)())
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("invalid database size");
		return false;
	}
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
	if (!VerifyPage(firstPage, gs_pageSize - 16, 1, macKey))
	{
		encryptionKey.fill(0);
		macKey.fill(0);
		if (errorMessage)
			*errorMessage = QStringLiteral("HMAC mismatch");
		return false;
	}
	for (std::uint64_t pageIndex = 1; pageIndex < pageCount; ++pageIndex)
	{
		const uchar *page = inputFileMapPtr + pageIndex * gs_pageSize;
		if (VerifyPage(QByteArray::fromRawData(reinterpret_cast<const char *>(page), gs_pageSize), gs_pageSize,
		               static_cast<std::uint32_t>(pageIndex + 1), macKey))
			continue;
		encryptionKey.fill(0);
		macKey.fill(0);
		if (errorMessage)
			*errorMessage = QStringLiteral("HMAC mismatch");
		return false;
	}
	junuo::qt::crypto::Aes256CbcDecryptor decryptor;
	if (!decryptor.setKey(encryptionKey))
	{
		encryptionKey.fill(0);
		macKey.fill(0);
		if (errorMessage)
			*errorMessage = QStringLiteral("cannot derive the database key");
		return false;
	}
	QByteArray plainPage(gs_pageSize, 0);
	QFile outputFile(outputPath);
	if (!junuo::qt::fs::OpenOutputFile(outputFile, outputPath, errorMessage))
	{
		encryptionKey.fill(0);
		macKey.fill(0);
		return false;
	}
	bool written = WriteDecryptedPage(outputFile, decryptor, inputFileMapPtr + 16, gs_pageSize - 16, plainPage, true);
	for (qint64 offset = gs_pageSize; written && offset < inputFileSize; offset += gs_pageSize)
		written = WriteDecryptedPage(outputFile, decryptor, inputFileMapPtr + offset, gs_pageSize, plainPage, false);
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
