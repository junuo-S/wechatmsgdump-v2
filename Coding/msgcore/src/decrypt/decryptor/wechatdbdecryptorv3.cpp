#include "decrypt/decryptor/wechatdbdecryptorv3.h"

#include <windows.h>

#include <openssl/evp.h>

#include <QByteArray>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageAuthenticationCode>

#include "decrypt/decryptor/decryptorfactory.h"

static constexpr int gs_keySize = 32;
static constexpr int gs_pageSize = 4096;
static constexpr const char *const gs_sqliteFileHeaderHex = "53514c69746520666f726d6174203300";

static QByteArray Pbkdf2Hmac(const QByteArray &password, const QByteArray &salt, int iterations, int length)
{
	QByteArray key(length, 0);
	const int result = PKCS5_PBKDF2_HMAC(password.constData(), password.size(), reinterpret_cast<const unsigned char *>(salt.constData()), salt.size(),
	                                     iterations, EVP_sha1(), length, reinterpret_cast<unsigned char *>(key.data()));
	if (result != 1)
		return QByteArray();
	return key;
}

static QByteArray AesCbcDecrypt(const QByteArray &key, const QByteArray &iv, const QByteArray &cipherText)
{
	if (cipherText.isEmpty())
		return QByteArray();
	EVP_CIPHER_CTX *context = EVP_CIPHER_CTX_new();
	if (!context)
		return QByteArray();
	QByteArray plainBytes(cipherText.length() + 16, 0);
	int written = 0;
	int finalWritten = 0;
	const bool ok = EVP_DecryptInit_ex(context, EVP_aes_256_cbc(), nullptr, reinterpret_cast<const unsigned char *>(key.constData()),
	                                   reinterpret_cast<const unsigned char *>(iv.constData())) == 1 &&
	                EVP_CIPHER_CTX_set_padding(context, 0) == 1 &&
	                EVP_DecryptUpdate(context, reinterpret_cast<unsigned char *>(plainBytes.data()), &written,
	                                  reinterpret_cast<const unsigned char *>(cipherText.constData()), cipherText.size()) == 1 &&
	                EVP_DecryptFinal_ex(context, reinterpret_cast<unsigned char *>(plainBytes.data()) + written, &finalWritten) == 1;
	EVP_CIPHER_CTX_free(context);
	if (!ok)
		return QByteArray();
	plainBytes.resize(written + finalWritten);
	return plainBytes;
}

static bool DeriveKeys(const QByteArray &salt, const QByteArray &hexKey, QByteArray &encryptionKey, QByteArray &macKey)
{
	QByteArray macSalt;
	for (const auto &ch : salt)
		macSalt.append(ch ^ 58);
	QByteArray password = QByteArray::fromHex(hexKey);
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
	if (firstPage)
		output.write(QByteArray::fromHex(gs_sqliteFileHeaderHex));
	output.write(AesCbcDecrypt(encryptionKey, page.mid(page.size() - 48, 16), page.left(page.size() - 48)));
	output.write(page.right(48));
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
	const bool verified = DeriveKeys(salt, key, encryptionKey, macKey) && VerifyFirstPage(firstPage, macKey);
	if (!verified)
	{
		encryptionKey.fill(0);
		macKey.fill(0);
		if (errorMessage)
			*errorMessage = QStringLiteral("HMAC mismatch");
		return false;
	}
	QFile outputFile(outputPath);
	QDir().mkpath(QFileInfo(outputPath).absoluteDir().absolutePath());
	if (!outputFile.open(QIODevice::WriteOnly))
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("cannot create output file");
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
	if (!written && errorMessage)
		*errorMessage = QStringLiteral("cannot write output file");
	return written;
}

DECLAREFACTORY_DB_DECRYPTOR(WeChatVersion::V39Version, JWeChatDBDecryptorV3, JWeChatDBDecryptorV3);
