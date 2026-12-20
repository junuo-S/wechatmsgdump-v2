#include "decrypt/decryptor/wechat4wal.h"

#include <cstdint>

#include <QFile>
#include <QFileInfo>
#include <QVector>

#include "junuobase/qt.h"

#include "utils/utils.h"
#include "decrypt/decryptor/wechat4page.h"

static constexpr std::uint32_t gs_walMagicEven = 0x377F0682u;
static constexpr std::uint32_t gs_walMagicOdd = 0x377F0683u;
static constexpr int gs_walHeaderSize = 32;
static constexpr int gs_frameHeaderSize = 24;
static constexpr int gs_frameSize = gs_frameHeaderSize + wechat4page::PageSize;
static constexpr std::uint32_t gs_maxPageNumber = 1u << 24;
static constexpr std::uint32_t gs_walVersion = 3007000u;

static std::uint32_t ReadBigEndian(const char *data)
{
	const auto *bytes = reinterpret_cast<const unsigned char *>(data);
	return (static_cast<std::uint32_t>(bytes[0]) << 24) | (static_cast<std::uint32_t>(bytes[1]) << 16) | (static_cast<std::uint32_t>(bytes[2]) << 8) |
	       static_cast<std::uint32_t>(bytes[3]);
}

static std::uint32_t ReadWord(const char *data, bool bigEndian)
{
	if (bigEndian)
		return ReadBigEndian(data);
	const auto *bytes = reinterpret_cast<const unsigned char *>(data);
	return (static_cast<std::uint32_t>(bytes[3]) << 24) | (static_cast<std::uint32_t>(bytes[2]) << 16) | (static_cast<std::uint32_t>(bytes[1]) << 8) |
	       static_cast<std::uint32_t>(bytes[0]);
}

static void ExtendWalChecksum(const char *data, int size, bool bigEndian, std::uint32_t &first, std::uint32_t &second)
{
	for (int offset = 0; offset < size; offset += 8)
	{
		first += ReadWord(data + offset, bigEndian) + second;
		second += ReadWord(data + offset + 4, bigEndian) + first;
	}
}

static bool IsDatabaseHeader(const QByteArray &page)
{
	const QByteArray header(reinterpret_cast<const char *>(wechat4page::Header), sizeof(wechat4page::Header));
	return page.left(header.size()) == header;
}

static bool DecryptImage(const QByteArray &image, const QByteArray &key, int pageNumber, QByteArray &page)
{
	if (image.size() != wechat4page::PageSize)
		return false;
	const QByteArray iv = image.mid(wechat4page::IvOffset, wechat4page::IvSize);
	if (pageNumber == 1)
	{
		const QByteArray plain = junuo::qt::crypto::Aes256CbcDecrypt(key, iv, image.mid(wechat4page::SaltSize, wechat4page::IvOffset - wechat4page::SaltSize));
		if (plain.size() != wechat4page::IvOffset - wechat4page::SaltSize || !IsDatabaseHeader(plain))
			return false;
		page = QByteArray::fromHex(utils::SqliteHeaderHex) + plain + QByteArray(wechat4page::ReserveSize, 0);
		return page.size() == wechat4page::PageSize;
	}
	const QByteArray plain = junuo::qt::crypto::Aes256CbcDecrypt(key, iv, image.left(wechat4page::IvOffset));
	if (plain.size() != wechat4page::IvOffset)
		return false;
	page = plain + QByteArray(wechat4page::ReserveSize, 0);
	return page.size() == wechat4page::PageSize;
}

static void SetError(QString *errorMessage, const QString &text)
{
	if (errorMessage)
		*errorMessage = text;
}

bool wechat4wal::Merge(QFile &database, const QString &walPath, const QByteArray &key, QString *errorMessage)
{
	const QFileInfo walInfo(walPath);
	if (!walInfo.exists() || walInfo.size() == 0)
		return true;
	QFile wal(walPath);
	if (!wal.open(QIODevice::ReadOnly))
	{
		SetError(errorMessage, QStringLiteral("cannot open the write ahead log"));
		return false;
	}
	const qint64 walSize = walInfo.size();
	if (walSize < gs_walHeaderSize)
	{
		SetError(errorMessage, QStringLiteral("write ahead log is truncated"));
		return false;
	}
	const QByteArray header = wal.read(gs_walHeaderSize);
	if (header.size() != gs_walHeaderSize)
	{
		SetError(errorMessage, QStringLiteral("cannot read the write ahead log header"));
		return false;
	}
	const std::uint32_t magic = ReadBigEndian(header.constData());
	const std::uint32_t version = ReadBigEndian(header.constData() + 4);
	const std::uint32_t pageSize = ReadBigEndian(header.constData() + 8);
	if ((magic != gs_walMagicEven && magic != gs_walMagicOdd) || version != gs_walVersion || pageSize != static_cast<std::uint32_t>(wechat4page::PageSize))
	{
		SetError(errorMessage, QStringLiteral("unsupported write ahead log layout"));
		return false;
	}
	const bool bigEndianWords = magic == gs_walMagicOdd;
	std::uint32_t headerChecksum1 = 0;
	std::uint32_t headerChecksum2 = 0;
	ExtendWalChecksum(header.constData(), 24, bigEndianWords, headerChecksum1, headerChecksum2);
	if (headerChecksum1 != ReadBigEndian(header.constData() + 24) || headerChecksum2 != ReadBigEndian(header.constData() + 28))
	{
		SetError(errorMessage, QStringLiteral("write ahead log header checksum is invalid"));
		return false;
	}
	const QByteArray salt = header.mid(16, 8);
	qint64 committedEnd = gs_walHeaderSize;
	QString failure;
	std::uint32_t frameChecksum1 = headerChecksum1;
	std::uint32_t frameChecksum2 = headerChecksum2;
	for (qint64 offset = gs_walHeaderSize; offset + gs_frameSize <= walSize; offset += gs_frameSize)
	{
		if (!wal.seek(offset))
		{
			SetError(errorMessage, QStringLiteral("cannot seek the write ahead log"));
			return false;
		}
		const QByteArray frameHeader = wal.read(gs_frameHeaderSize);
		if (frameHeader.size() != gs_frameHeaderSize)
			break;
		const std::uint32_t pageNumber = ReadBigEndian(frameHeader.constData());
		const std::uint32_t databasePages = ReadBigEndian(frameHeader.constData() + 4);
		if (pageNumber == 0)
			break;
		if (frameHeader.mid(8, 8) != salt)
		{
			if (committedEnd == gs_walHeaderSize)
				failure = QStringLiteral("write ahead log does not belong to this database");
			else
				failure = QStringLiteral("write ahead log frame salt does not match the current generation");
			break;
		}
		const QByteArray pageImage = wal.read(wechat4page::PageSize);
		if (pageImage.size() != wechat4page::PageSize)
			break;
		std::uint32_t nextChecksum1 = frameChecksum1;
		std::uint32_t nextChecksum2 = frameChecksum2;
		ExtendWalChecksum(frameHeader.constData(), 8, bigEndianWords, nextChecksum1, nextChecksum2);
		ExtendWalChecksum(pageImage.constData(), pageImage.size(), bigEndianWords, nextChecksum1, nextChecksum2);
		if (nextChecksum1 != ReadBigEndian(frameHeader.constData() + 16) || nextChecksum2 != ReadBigEndian(frameHeader.constData() + 20))
		{
			failure = QStringLiteral("write ahead log frame checksum is invalid");
			break;
		}
		if (pageNumber > gs_maxPageNumber)
		{
			failure = QStringLiteral("write ahead log frame has an invalid page number");
			break;
		}
		if (databasePages != 0 && pageNumber > databasePages)
		{
			failure = QStringLiteral("write ahead log frame %1 exceeds the committed database size").arg(pageNumber);
			break;
		}
		frameChecksum1 = nextChecksum1;
		frameChecksum2 = nextChecksum2;
		if (databasePages != 0)
			committedEnd = offset + gs_frameSize;
	}
	if (committedEnd == gs_walHeaderSize)
	{
		if (failure.isEmpty())
			return true;
		SetError(errorMessage, failure);
		return false;
	}
	QVector<int> pendingNumbers;
	QVector<QByteArray> pendingPages;
	for (qint64 offset = gs_walHeaderSize; offset < committedEnd; offset += gs_frameSize)
	{
		if (!wal.seek(offset))
		{
			SetError(errorMessage, QStringLiteral("cannot seek the write ahead log"));
			return false;
		}
		const QByteArray frame = wal.read(gs_frameSize);
		if (frame.size() != gs_frameSize)
		{
			SetError(errorMessage, QStringLiteral("cannot read a write ahead log frame"));
			return false;
		}
		const std::uint32_t pageNumber = ReadBigEndian(frame.constData());
		const std::uint32_t databasePages = ReadBigEndian(frame.constData() + 4);
		if (pageNumber == 0 || pageNumber > gs_maxPageNumber)
		{
			SetError(errorMessage, QStringLiteral("write ahead log frame has an invalid page number"));
			return false;
		}
		QByteArray page;
		if (!DecryptImage(frame.mid(gs_frameHeaderSize), key, static_cast<int>(pageNumber), page))
		{
			SetError(errorMessage, QStringLiteral("write ahead log frame %1 cannot be decrypted").arg(pageNumber));
			return false;
		}
		if (databasePages != 0 && pageNumber > databasePages)
		{
			SetError(errorMessage, QStringLiteral("write ahead log frame %1 exceeds the committed database size").arg(pageNumber));
			return false;
		}
		pendingNumbers.append(static_cast<int>(pageNumber));
		pendingPages.append(page);
		if (databasePages == 0)
			continue;
		for (int index = 0; index < pendingNumbers.size(); ++index)
		{
			if (!database.seek(static_cast<qint64>(pendingNumbers.at(index) - 1) * wechat4page::PageSize) ||
			    database.write(pendingPages.at(index)) != pendingPages.at(index).size())
			{
				SetError(errorMessage, QStringLiteral("cannot write a write ahead log page"));
				return false;
			}
		}
		pendingNumbers.clear();
		pendingPages.clear();
	}
	if (!failure.isEmpty())
	{
		SetError(errorMessage, failure);
		return false;
	}
	return true;
}
