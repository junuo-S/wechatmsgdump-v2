#include "view/codec/zstddecoder.h"

#include <zstd.h>

#include <cstddef>
#include <vector>

static const std::size_t kMaxDecodedBytes = 64U * 1024U * 1024U;

bool JZstdDecoder::isZstdFrame(const QByteArray &data)
{
	if (data.size() < 4)
		return false;
	const unsigned char *bytes = reinterpret_cast<const unsigned char *>(data.constData());
	return bytes[0] == 0x28 && bytes[1] == 0xB5 && bytes[2] == 0x2F && bytes[3] == 0xFD;
}

bool JZstdDecoder::decode(const QByteArray &data, QByteArray *output, QString *errorMessage)
{
	if (output == nullptr)
		return false;
	output->clear();
	if (!isZstdFrame(data))
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("不是有效的 zstd 数据");
		return false;
	}
	ZSTD_DStream *stream = ZSTD_createDStream();
	if (stream == nullptr)
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("无法创建 zstd 解压上下文");
		return false;
	}
	const std::size_t initResult = ZSTD_initDStream(stream);
	if (ZSTD_isError(initResult))
	{
		ZSTD_freeDStream(stream);
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("zstd 解压初始化失败");
		return false;
	}
	ZSTD_inBuffer input = {data.constData(), static_cast<std::size_t>(data.size()), 0};
	const std::size_t chunkSize = 256U * 1024U;
	std::vector<char> chunk(chunkSize);
	bool finished = false;
	while (input.pos < input.size)
	{
		ZSTD_outBuffer buffer = {chunk.data(), chunk.size(), 0};
		const std::size_t result = ZSTD_decompressStream(stream, &buffer, &input);
		if (ZSTD_isError(result))
		{
			ZSTD_freeDStream(stream);
			output->clear();
			if (errorMessage != nullptr)
				*errorMessage = QStringLiteral("zstd 解压失败");
			return false;
		}
		if (buffer.pos > 0)
		{
			if (static_cast<std::size_t>(output->size()) + buffer.pos > kMaxDecodedBytes)
			{
				ZSTD_freeDStream(stream);
				output->clear();
				if (errorMessage != nullptr)
					*errorMessage = QStringLiteral("消息内容解压后超过大小上限");
				return false;
			}
			output->append(chunk.data(), static_cast<int>(buffer.pos));
		}
		if (result == 0)
		{
			finished = true;
			break;
		}
	}
	ZSTD_freeDStream(stream);
	if (!finished && input.pos >= input.size)
		finished = true;
	if (!finished)
	{
		output->clear();
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("zstd 数据不完整");
		return false;
	}
	return true;
}
