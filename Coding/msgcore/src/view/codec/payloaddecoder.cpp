#include "view/codec/payloaddecoder.h"

#include "junuobase/qt.h"

static QString DecodeCompressed(const QByteArray &bytes, int compressionType, QString *errorMessage)
{
	if (bytes.isEmpty())
		return QString();
	if (junuo::qt::codec::IsZstdFrame(bytes) || compressionType == 4)
	{
		QByteArray decoded;
		if (!junuo::qt::codec::DecodeZstd(bytes, &decoded, errorMessage))
			return QString();
		return QString::fromUtf8(decoded);
	}
	return QString::fromUtf8(bytes);
}

QString JPayloadDecoder::decodeV3(const QString &content, const QByteArray &compressed, QString *errorMessage)
{
	if (!content.isEmpty())
		return content;
	if (compressed.isEmpty())
		return QString();
	QByteArray decoded;
	if (!junuo::qt::codec::DecodeLz4(compressed, &decoded, errorMessage))
		return QString();
	return QString::fromUtf8(decoded);
}

QString JPayloadDecoder::decodeV4(const QVariant &content, const QVariant &compressed, int compressionType, QString *errorMessage)
{
	if (content.isValid() && !content.isNull())
	{
		if (content.userType() == QMetaType::QString)
			return content.toString();
		const QByteArray bytes = content.toByteArray();
		if (!bytes.isEmpty())
			return DecodeCompressed(bytes, compressionType, errorMessage);
	}
	if (compressed.isValid() && !compressed.isNull())
	{
		const QByteArray bytes = compressed.toByteArray();
		return DecodeCompressed(bytes, compressionType, errorMessage);
	}
	return QString();
}
