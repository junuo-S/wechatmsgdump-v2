#include "decrypt/decryptor/wechatdbdecryptorv4.h"

#include <openssl/evp.h>

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include "decrypt/decryptor/decryptorfactory.h"

static constexpr int gs_keySize = 32;
static constexpr int gs_pageSize = 4096;
static constexpr int gs_reserveSize = 80;
static constexpr int gs_ivOffset = gs_pageSize - gs_reserveSize;
static constexpr const char *const gs_sqliteFileHeaderHex = "53514c69746520666f726d6174203300";
static constexpr const char *const gs_pageHeaderHex = "1000020250402020";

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

static bool DecryptPage(const QByteArray &page, const QByteArray &key, bool firstPage, QByteArray &plainText)
{
	const QByteArray cipherText = firstPage ? page.mid(16, gs_ivOffset - 16) : page.left(gs_ivOffset);
	const QByteArray iv = page.mid(gs_ivOffset, 16);
	plainText = AesCbcDecrypt(key, iv, cipherText);
	return !plainText.isEmpty();
}

bool JWeChatDBDecryptorV4::decryptFile(const QString &sourcePath, const QString &outputPath, const QByteArray &key, QString *errorMessage) const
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
	QByteArray keyBytes = QByteArray::fromHex(key);
	QFile outputFile(outputPath);
	QDir().mkpath(QFileInfo(outputPath).absoluteDir().absolutePath());
	if (!outputFile.open(QIODevice::WriteOnly))
	{
		keyBytes.fill(0);
		if (errorMessage)
			*errorMessage = QStringLiteral("cannot create output file");
		return false;
	}
	bool written = true;
	for (int pageIndex = 0; pageIndex < inputFileSize / gs_pageSize && written; ++pageIndex)
	{
		const QByteArray page = QByteArray::fromRawData(reinterpret_cast<const char *>(inputFileMapPtr + pageIndex * gs_pageSize), gs_pageSize);
		QByteArray plainText;
		written = DecryptPage(page, keyBytes, pageIndex == 0, plainText);
		if (!written)
			break;
		if (pageIndex == 0)
		{
			if (plainText.left(8) != QByteArray::fromHex(gs_pageHeaderHex))
			{
				written = false;
				if (errorMessage)
					*errorMessage = QStringLiteral("HMAC mismatch");
				break;
			}
			outputFile.write(QByteArray::fromHex(gs_sqliteFileHeaderHex));
		}
		outputFile.write(plainText);
		outputFile.write(QByteArray(gs_reserveSize, 0));
	}
	outputFile.close();
	keyBytes.fill(0);
	if (!written && errorMessage && errorMessage->isEmpty())
		*errorMessage = QStringLiteral("cannot write output file");
	return written;
}

DECLAREFACTORY_DB_DECRYPTOR(WeChatVersion::V41Version, JWeChatDBDecryptorV4, JWeChatDBDecryptorV4ForV41);
DECLAREFACTORY_DB_DECRYPTOR(WeChatVersion::V42Version, JWeChatDBDecryptorV4, JWeChatDBDecryptorV4ForV42);
