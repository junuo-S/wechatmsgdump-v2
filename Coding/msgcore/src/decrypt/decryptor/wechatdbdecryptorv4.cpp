#include "decrypt/decryptor/wechatdbdecryptorv4.h"

#include <cstring>

#include <QByteArray>
#include <QFile>

#include "decrypt/decryptor/decryptorfactory.h"
#include "decrypt/decryptor/pagefile.h"
#include "decrypt/decryptor/wechat4page.h"
#include "decrypt/decryptor/wechat4wal.h"

static bool DecryptPage(const QByteArray &page, const QByteArray &key, bool firstPage, QByteArray &plainText)
{
	const QByteArray cipherText = firstPage ? page.mid(wechat4page::SaltSize, wechat4page::IvOffset - wechat4page::SaltSize) : page.left(wechat4page::IvOffset);
	const QByteArray iv = page.mid(wechat4page::IvOffset, wechat4page::IvSize);
	plainText = Aes256CbcDecrypt(key, iv, cipherText);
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
	if (keyBytes.size() != wechat4page::SaltSize * 2)
	{
		keyBytes.fill(0);
		if (errorMessage)
			*errorMessage = QStringLiteral("invalid key material");
		return false;
	}
	QFile outputFile(outputPath);
	if (!OpenOutputFile(outputFile, outputPath, errorMessage))
	{
		keyBytes.fill(0);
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
		if (!DecryptPage(page, keyBytes, pageIndex == 0, plainText))
		{
			written = false;
			if (errorMessage)
				*errorMessage = QStringLiteral("cannot decrypt page");
			break;
		}
		if (pageIndex == 0)
		{
			if (std::memcmp(plainText.constData(), wechat4page::Header, sizeof(wechat4page::Header)) != 0)
			{
				if (errorMessage)
					*errorMessage = QStringLiteral("database header mismatch");
				written = false;
				break;
			}
			if (outputFile.write(QByteArray::fromHex(SqliteHeaderHex)) != 16)
			{
				written = false;
				if (errorMessage)
					*errorMessage = QStringLiteral("cannot write output file");
				break;
			}
		}
		if (outputFile.write(plainText) != plainText.size() || outputFile.write(QByteArray(wechat4page::ReserveSize, 0)) != wechat4page::ReserveSize)
		{
			written = false;
			if (errorMessage)
				*errorMessage = QStringLiteral("cannot write output file");
			break;
		}
	}
	if (written)
	{
		QString walError;
		if (!wechat4wal::Merge(outputFile, sourcePath + QStringLiteral("-wal"), keyBytes, &walError) && errorMessage)
			*errorMessage = QStringLiteral("decrypted without the newest pages: ") + walError;
	}
	outputFile.close();
	inputFile.close();
	keyBytes.fill(0);
	if (!written)
		QFile::remove(outputPath);
	return written;
}

DECLAREFACTORY_DB_DECRYPTOR(WeChatVersion::V4Version, JWeChatDBDecryptorV4, JWeChatDBDecryptorV4);
