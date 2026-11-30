#include "decrypt/decryptor/wechat4wal.h"

#include <cstdint>

#include <QFile>
#include <QFileInfo>

#include "utils/utils.h"
#include "decrypt/decryptor/wechat4page.h"

namespace
{
constexpr std::uint32_t WalMagicEven = 0x377F0682u;
constexpr std::uint32_t WalMagicOdd = 0x377F0683u;
constexpr int WalHeaderSize = 32;
constexpr int FrameHeaderSize = 24;
constexpr int FrameSize = FrameHeaderSize + wechat4page::PageSize;

std::uint32_t ReadBigEndian(const char *data)
{
	const auto *bytes = reinterpret_cast<const unsigned char *>(data);
	return (static_cast<std::uint32_t>(bytes[0]) << 24) | (static_cast<std::uint32_t>(bytes[1]) << 16) | (static_cast<std::uint32_t>(bytes[2]) << 8) |
	       static_cast<std::uint32_t>(bytes[3]);
}

bool IsDatabaseHeader(const QByteArray &page)
{
	const QByteArray header(reinterpret_cast<const char *>(wechat4page::Header), sizeof(wechat4page::Header));
	return page.left(header.size()) == header;
}

bool DecryptImage(const QByteArray &image, const QByteArray &key, int pageNumber, QByteArray &page)
{
	if (image.size() != wechat4page::PageSize)
		return false;
	const QByteArray iv = image.mid(wechat4page::IvOffset, wechat4page::IvSize);
	if (pageNumber == 1)
	{
		const QByteArray plain = utils::Aes256CbcDecrypt(key, iv, image.mid(wechat4page::SaltSize, wechat4page::IvOffset - wechat4page::SaltSize));
		if (plain.size() != wechat4page::IvOffset - wechat4page::SaltSize || !IsDatabaseHeader(plain))
			return false;
		page = QByteArray::fromHex(utils::SqliteHeaderHex) + plain + QByteArray(wechat4page::ReserveSize, 0);
		return page.size() == wechat4page::PageSize;
	}
	const QByteArray plain = utils::Aes256CbcDecrypt(key, iv, image.left(wechat4page::IvOffset));
	if (plain.size() != wechat4page::IvOffset)
		return false;
	page = plain + QByteArray(wechat4page::ReserveSize, 0);
	return page.size() == wechat4page::PageSize;
}

void SetError(QString *errorMessage, const QString &text)
{
	if (errorMessage)
		*errorMessage = text;
}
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
	if (walSize < WalHeaderSize)
	{
		SetError(errorMessage, QStringLiteral("write ahead log is truncated"));
		return false;
	}
	const QByteArray header = wal.read(WalHeaderSize);
	if (header.size() != WalHeaderSize)
	{
		SetError(errorMessage, QStringLiteral("cannot read the write ahead log header"));
		return false;
	}
	const std::uint32_t magic = ReadBigEndian(header.constData());
	const std::uint32_t pageSize = ReadBigEndian(header.constData() + 8);
	if ((magic != WalMagicEven && magic != WalMagicOdd) || pageSize != static_cast<std::uint32_t>(wechat4page::PageSize))
	{
		SetError(errorMessage, QStringLiteral("unsupported write ahead log layout"));
		return false;
	}
	qint64 committedEnd = WalHeaderSize;
	const QByteArray salt = header.mid(16, 4);
	bool stale = false;
	for (qint64 offset = WalHeaderSize; offset + FrameSize <= walSize; offset += FrameSize)
	{
		if (!wal.seek(offset))
			break;
		const QByteArray frameHeader = wal.read(FrameHeaderSize);
		if (frameHeader.size() != FrameHeaderSize)
			break;
		if (ReadBigEndian(frameHeader.constData()) == 0)
			break;
		if (frameHeader.mid(8, 4) != salt)
		{
			stale = true;
			break;
		}
		if (ReadBigEndian(frameHeader.constData() + 4) != 0)
			committedEnd = offset + FrameSize;
	}
	if (stale)
	{
		SetError(errorMessage, QStringLiteral("write ahead log does not belong to this database"));
		return false;
	}
	if (committedEnd == WalHeaderSize)
		return true;
	int skipped = 0;
	for (qint64 offset = WalHeaderSize; offset < committedEnd; offset += FrameSize)
	{
		if (!wal.seek(offset))
		{
			SetError(errorMessage, QStringLiteral("cannot seek the write ahead log"));
			return false;
		}
		const QByteArray frame = wal.read(FrameSize);
		if (frame.size() != FrameSize)
		{
			SetError(errorMessage, QStringLiteral("cannot read a write ahead log frame"));
			return false;
		}
		const int pageNumber = static_cast<int>(ReadBigEndian(frame.constData()));
		if (pageNumber <= 0)
			break;
		QByteArray page;
		if (!DecryptImage(frame.mid(FrameHeaderSize), key, pageNumber, page))
		{
			++skipped;
			continue;
		}
		if (!database.seek(static_cast<qint64>(pageNumber - 1) * wechat4page::PageSize) || database.write(page) != page.size())
		{
			SetError(errorMessage, QStringLiteral("cannot write a write ahead log page"));
			return false;
		}
	}
	if (skipped > 0)
	{
		SetError(errorMessage, QStringLiteral("skipped %1 write ahead log pages").arg(skipped));
		return false;
	}
	return true;
}