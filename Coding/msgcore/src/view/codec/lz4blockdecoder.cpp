#include "view/codec/lz4blockdecoder.h"

#include <lz4.h>

#include <cstddef>

static const std::size_t kMaxDecodedBytes = 64U * 1024U * 1024U;
static const std::size_t kInitialCapacity = 64U * 1024U;

bool JLz4BlockDecoder::decode(const QByteArray &data, QByteArray *output, QString *errorMessage)
{
	if (output == nullptr)
		return false;
	output->clear();
	if (data.isEmpty())
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("压缩内容为空");
		return false;
	}
	std::size_t capacity = kInitialCapacity;
	while (capacity <= kMaxDecodedBytes)
	{
		QByteArray buffer(static_cast<int>(capacity), Qt::Uninitialized);
		const int decoded = LZ4_decompress_safe(data.constData(), buffer.data(), data.size(), static_cast<int>(capacity));
		if (decoded >= 0)
		{
			buffer.resize(decoded);
			*output = buffer;
			return true;
		}
		capacity *= 2;
	}
	if (errorMessage != nullptr)
		*errorMessage = QStringLiteral("LZ4 解压失败或解压后超过大小上限");
	return false;
}
