#include "decrypt/decryptor/wechatdbdecryptorv4.h"

#include <cstring>

#include <QByteArray>
#include <QFile>

#include "junuobase/qt.h"

#include "decrypt/decryptor/decryptorfactory.h"
#include "utils/utils.h"
#include "decrypt/decryptor/wechat4page.h"
#include "decrypt/decryptor/wechat4wal.h"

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
	if (!junuo::qt::fs::OpenOutputFile(outputFile, outputPath, errorMessage))
	{
		keyBytes.fill(0);
		return false;
	}
	junuo::qt::crypto::Aes256CbcDecryptor decryptor;
	if (!decryptor.setKey(keyBytes))
	{
		keyBytes.fill(0);
		if (errorMessage)
			*errorMessage = QStringLiteral("invalid key material");
		return false;
	}
	const QByteArray outputHeader = QByteArray::fromHex(utils::SqliteHeaderHex);
	const QByteArray outputReserve(wechat4page::ReserveSize, 0);
	QByteArray page(wechat4page::PageSize, 0);
	QByteArray plainText(wechat4page::IvOffset, 0);
	bool written = true;
	for (qint64 pageIndex = 0; pageIndex < inputFileSize / wechat4page::PageSize && written; ++pageIndex)
	{
		if (inputFile.read(page.data(), wechat4page::PageSize) != wechat4page::PageSize)
		{
			written = false;
			if (errorMessage)
				*errorMessage = QStringLiteral("cannot read source page");
			break;
		}
		const uchar *start = reinterpret_cast<const uchar *>(page.constData());
		const int cipherLength = pageIndex == 0 ? wechat4page::IvOffset - wechat4page::SaltSize : wechat4page::IvOffset;
		const uchar *cipherText = pageIndex == 0 ? start + wechat4page::SaltSize : start;
		const uchar *initialVector = start + wechat4page::IvOffset;
		if (!decryptor.decrypt(initialVector, cipherText, cipherLength, reinterpret_cast<uchar *>(plainText.data())))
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
			if (outputFile.write(outputHeader) != outputHeader.size())
			{
				written = false;
				if (errorMessage)
					*errorMessage = QStringLiteral("cannot write output file");
				break;
			}
		}
		if (outputFile.write(plainText.constData(), cipherLength) != cipherLength || outputFile.write(outputReserve) != wechat4page::ReserveSize)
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
