#include "decrypt/decryptor/wechatdbdecryptorv4.h"

#include <openssl/evp.h>

#include <cstring>

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include "decrypt/decryptor/decryptorfactory.h"
#include "decrypt/decryptor/wechat4page.h"

static constexpr const char *const gs_sqliteFileHeaderHex = "53514c69746520666f726d6174203300";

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

static bool DecryptPage(const QByteArray &page, const QByteArray &key, bool firstPage, QByteArray &plainText)
{
	const QByteArray cipherText = firstPage ? page.mid(wechat4page::SaltSize, wechat4page::IvOffset - wechat4page::SaltSize) : page.left(wechat4page::IvOffset);
	const QByteArray iv = page.mid(wechat4page::IvOffset, wechat4page::IvSize);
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
	if (!inputFile.open(QIODevice::ReadOnly))
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("cannot open source file");
		return false;
	}
	const qint64 inputFileSize = inputFile.size();
	if (inputFileSize < wechat4page::PageSize || inputFileSize % wechat4page::PageSize != 0)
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
	for (qint64 pageIndex = 0; pageIndex < inputFileSize / wechat4page::PageSize && written; ++pageIndex)
	{
		const QByteArray page = inputFile.read(wechat4page::PageSize);
		if (page.size() != wechat4page::PageSize)
		{
			written = false;
			if (errorMessage)
				*errorMessage = QStringLiteral("cannot read source page");
			break;
		}
		QByteArray plainText;
		written = DecryptPage(page, keyBytes, pageIndex == 0, plainText);
		if (!written)
			break;
		if (pageIndex == 0)
		{
			if (std::memcmp(plainText.constData(), wechat4page::Header, sizeof(wechat4page::Header)) != 0)
			{
				written = false;
				if (errorMessage)
					*errorMessage = QStringLiteral("HMAC mismatch");
				break;
			}
			outputFile.write(QByteArray::fromHex(gs_sqliteFileHeaderHex));
		}
		if (outputFile.write(plainText) != plainText.size() || outputFile.write(QByteArray(wechat4page::ReserveSize, 0)) != wechat4page::ReserveSize)
		{
			written = false;
			if (errorMessage)
				*errorMessage = QStringLiteral("cannot write output file");
			break;
		}
	}
	outputFile.close();
	inputFile.close();
	keyBytes.fill(0);
	return written;
}

DECLAREFACTORY_DB_DECRYPTOR(WeChatVersion::V4Version, JWeChatDBDecryptorV4, JWeChatDBDecryptorV4);
