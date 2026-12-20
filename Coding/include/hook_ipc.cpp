#include "hook_protocol.h"

#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace hookipc
{
namespace
{
class Writer
{
public:
	void message(const std::string &name, MessageType type, std::int32_t sequenceId)
	{
		appendU32(0x80010000u | static_cast<std::uint32_t>(type));
		appendString(name);
		appendI32(sequenceId);
	}

	void field(ThriftType type, std::int16_t id)
	{
		appendU8(static_cast<std::uint8_t>(type));
		appendI16(id);
	}

	void stop()
	{
		appendU8(static_cast<std::uint8_t>(ThriftType::Stop));
	}

	void boolean(bool value)
	{
		appendU8(value ? 1u : 0u);
	}

	void i64(std::int64_t value)
	{
		appendI64(value);
	}

	void blob(const void *data, std::size_t size)
	{
		appendU32(static_cast<std::uint32_t>(size));
		if (size == 0)
			return;
		const auto *bytes = static_cast<const std::uint8_t *>(data);
		m_data.insert(m_data.end(), bytes, bytes + size);
	}

	void string(const std::string &value)
	{
		blob(value.data(), value.size());
	}

	std::vector<std::uint8_t> take()
	{
		return std::move(m_data);
	}

private:
	void appendU8(std::uint8_t value)
	{
		m_data.push_back(value);
	}

	void appendU16(std::uint16_t value)
	{
		m_data.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFFu));
		m_data.push_back(static_cast<std::uint8_t>(value & 0xFFu));
	}

	void appendU32(std::uint32_t value)
	{
		m_data.push_back(static_cast<std::uint8_t>((value >> 24) & 0xFFu));
		m_data.push_back(static_cast<std::uint8_t>((value >> 16) & 0xFFu));
		m_data.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFFu));
		m_data.push_back(static_cast<std::uint8_t>(value & 0xFFu));
	}

	void appendI16(std::int16_t value)
	{
		appendU16(static_cast<std::uint16_t>(value));
	}

	void appendI32(std::int32_t value)
	{
		appendU32(static_cast<std::uint32_t>(value));
	}

	void appendI64(std::int64_t value)
	{
		const std::uint64_t bits = static_cast<std::uint64_t>(value);
		appendU32(static_cast<std::uint32_t>((bits >> 32) & 0xFFFFFFFFull));
		appendU32(static_cast<std::uint32_t>(bits & 0xFFFFFFFFull));
	}

	void appendString(const std::string &value)
	{
		appendU32(static_cast<std::uint32_t>(value.size()));
		m_data.insert(m_data.end(), value.begin(), value.end());
	}

	std::vector<std::uint8_t> m_data;
};

class JReaderImpl
{
public:
	JReaderImpl(const std::uint8_t *data, std::size_t size)
	    : m_data(data)
	    , m_size(size)
	{
	}

	bool ok() const
	{
		return m_ok;
	}

	bool message(std::string &name, MessageType &type, std::int32_t &sequenceId)
	{
		std::uint32_t header = 0;
		if (!readU32(header))
			return fail();
		if ((header & 0xFFFF0000u) != 0x80010000u)
			return fail();
		type = static_cast<MessageType>(header & 0xFFu);
		if (!string(name, MaxMessageNameSize))
			return false;
		return readI32(sequenceId);
	}

	FieldStatus field(ThriftType &type, std::int16_t &id)
	{
		std::uint8_t raw = 0;
		if (!readU8(raw))
			return FieldStatus::Error;
		if (raw == static_cast<std::uint8_t>(ThriftType::Stop))
			return FieldStatus::Stop;
		type = static_cast<ThriftType>(raw);
		if (!readI16(id))
			return FieldStatus::Error;
		return FieldStatus::Value;
	}

	bool boolean(bool &value)
	{
		std::uint8_t raw = 0;
		if (!readU8(raw))
			return false;
		value = raw != 0;
		return true;
	}

	bool i32(std::int32_t &value)
	{
		std::uint32_t bits = 0;
		if (!readU32(bits))
			return false;
		value = static_cast<std::int32_t>(bits);
		return true;
	}

	bool i64(std::int64_t &value)
	{
		std::uint64_t bits = 0;
		if (!readU64(bits))
			return false;
		value = static_cast<std::int64_t>(bits);
		return true;
	}

	bool blob(std::vector<std::uint8_t> &value, std::size_t maxSize)
	{
		std::int32_t length = 0;
		if (!readI32(length))
			return false;
		if (length < 0)
			return fail();
		const auto size = static_cast<std::size_t>(length);
		if (size > maxSize || !ensure(size))
			return fail();
		value.assign(m_data + m_offset, m_data + m_offset + size);
		m_offset += size;
		return true;
	}

	bool string(std::string &value, std::size_t maxSize)
	{
		std::int32_t length = 0;
		if (!readI32(length))
			return false;
		if (length < 0)
			return fail();
		const auto size = static_cast<std::size_t>(length);
		if (size > maxSize || !ensure(size))
			return fail();
		value.assign(reinterpret_cast<const char *>(m_data + m_offset), size);
		m_offset += size;
		return true;
	}

	bool skip(ThriftType type)
	{
		switch (type)
		{
		case ThriftType::Boolean:
		case ThriftType::Byte:
		{
			std::uint8_t ignored = 0;
			return readU8(ignored);
		}
		case ThriftType::I16:
		{
			std::int16_t ignored = 0;
			return readI16(ignored);
		}
		case ThriftType::I32:
		{
			std::int32_t ignored = 0;
			return readI32(ignored);
		}
		case ThriftType::I64:
		{
			std::int64_t ignored = 0;
			return readI64(ignored);
		}
		case ThriftType::Double:
		{
			if (!ensure(8))
				return fail();
			m_offset += 8;
			return true;
		}
		case ThriftType::String:
		{
			std::vector<std::uint8_t> ignored;
			return blob(ignored, MaxBlobSize);
		}
		case ThriftType::Struct:
		{
			for (;;)
			{
				ThriftType inner = ThriftType::Stop;
				std::int16_t id = 0;
				const FieldStatus status = field(inner, id);
				if (status == FieldStatus::Stop)
					return true;
				if (status == FieldStatus::Error)
					return false;
				if (!skip(inner))
					return false;
			}
		}
		default:
			return fail();
		}
	}

private:
	bool fail()
	{
		m_ok = false;
		return false;
	}

	bool ensure(std::size_t size)
	{
		if (!m_ok)
			return false;
		if (size > m_size - m_offset)
			return fail();
		return true;
	}

	bool readU8(std::uint8_t &value)
	{
		if (!ensure(1))
			return false;
		value = m_data[m_offset];
		++m_offset;
		return true;
	}

	bool readU16(std::uint16_t &value)
	{
		if (!ensure(2))
			return false;
		value = static_cast<std::uint16_t>((static_cast<std::uint16_t>(m_data[m_offset]) << 8) | static_cast<std::uint16_t>(m_data[m_offset + 1]));
		m_offset += 2;
		return true;
	}

	bool readU32(std::uint32_t &value)
	{
		if (!ensure(4))
			return false;
		value = (static_cast<std::uint32_t>(m_data[m_offset]) << 24) | (static_cast<std::uint32_t>(m_data[m_offset + 1]) << 16) |
		        (static_cast<std::uint32_t>(m_data[m_offset + 2]) << 8) | static_cast<std::uint32_t>(m_data[m_offset + 3]);
		m_offset += 4;
		return true;
	}

	bool readU64(std::uint64_t &value)
	{
		std::uint32_t high = 0;
		std::uint32_t low = 0;
		if (!readU32(high) || !readU32(low))
			return false;
		value = (static_cast<std::uint64_t>(high) << 32) | static_cast<std::uint64_t>(low);
		return true;
	}

	bool readI16(std::int16_t &value)
	{
		std::uint16_t bits = 0;
		if (!readU16(bits))
			return false;
		value = static_cast<std::int16_t>(bits);
		return true;
	}

	bool readI32(std::int32_t &value)
	{
		std::uint32_t bits = 0;
		if (!readU32(bits))
			return false;
		value = static_cast<std::int32_t>(bits);
		return true;
	}

	bool readI64(std::int64_t &value)
	{
		std::uint64_t bits = 0;
		if (!readU64(bits))
			return false;
		value = static_cast<std::int64_t>(bits);
		return true;
	}

	const std::uint8_t *m_data;
	std::size_t m_size;
	std::size_t m_offset = 0;
	bool m_ok = true;
};

}
std::wstring PipeName(std::uint32_t processId)
{
	return L"\\\\.\\pipe\\wechatmsgdump_hook_" + std::to_wstring(processId);
}

std::vector<std::uint8_t> EncodeStartCall(std::int32_t sequenceId, const StartRequest &request)
{
	Writer writer;
	writer.message("start", MessageType::Call, sequenceId);
	writer.field(ThriftType::I64, 1);
	writer.i64(request.aesRva);
	writer.field(ThriftType::String, 2);
	writer.blob(request.prologue.data(), request.prologue.size());
	writer.field(ThriftType::String, 3);
	writer.string(request.journalName);
	writer.field(ThriftType::String, 4);
	writer.string(request.eventName);
	writer.stop();
	return writer.take();
}

bool DecodeStartCall(Reader &reader, StartRequest &request)
{
	ThriftType type = ThriftType::Stop;
	std::int16_t id = 0;
	for (;;)
	{
		const FieldStatus status = reader.field(type, id);
		if (status == FieldStatus::Stop)
			return reader.ok();
		if (status == FieldStatus::Error)
			return false;
		if (type == ThriftType::I64 && id == 1)
		{
			if (!reader.i64(request.aesRva))
				return false;
			continue;
		}
		if (type == ThriftType::String && id == 2)
		{
			if (!reader.blob(request.prologue, MaxBlobSize))
				return false;
			continue;
		}
		if (type == ThriftType::String && id == 3)
		{
			if (!reader.string(request.journalName, MaxNameSize))
				return false;
			continue;
		}
		if (type == ThriftType::String && id == 4)
		{
			if (!reader.string(request.eventName, MaxNameSize))
				return false;
			continue;
		}
		if (!reader.skip(type))
			return false;
	}
}

std::vector<std::uint8_t> EncodeStartReply(std::int32_t sequenceId, bool ok, const std::string &error)
{
	Writer writer;
	writer.message("start", MessageType::Reply, sequenceId);
	writer.field(ThriftType::Boolean, 1);
	writer.boolean(ok);
	writer.field(ThriftType::String, 2);
	writer.string(error);
	writer.stop();
	return writer.take();
}

bool DecodeStartReply(Reader &reader, StartReply &reply)
{
	ThriftType type = ThriftType::Stop;
	std::int16_t id = 0;
	for (;;)
	{
		const FieldStatus status = reader.field(type, id);
		if (status == FieldStatus::Stop)
			return reader.ok();
		if (status == FieldStatus::Error)
			return false;
		if (type == ThriftType::Boolean && id == 1)
		{
			if (!reader.boolean(reply.ok))
				return false;
			continue;
		}
		if (type == ThriftType::String && id == 2)
		{
			if (!reader.string(reply.error, MaxBlobSize))
				return false;
			continue;
		}
		if (!reader.skip(type))
			return false;
	}
}

std::vector<std::uint8_t> EncodeStopCall(std::int32_t sequenceId)
{
	Writer writer;
	writer.message("stop", MessageType::Call, sequenceId);
	writer.stop();
	return writer.take();
}

bool DecodeStopCall(Reader &reader)
{
	ThriftType type = ThriftType::Stop;
	std::int16_t id = 0;
	for (;;)
	{
		const FieldStatus status = reader.field(type, id);
		if (status == FieldStatus::Stop)
			return reader.ok();
		if (status == FieldStatus::Error)
			return false;
		if (!reader.skip(type))
			return false;
	}
}

std::vector<std::uint8_t> EncodeStopReply(std::int32_t sequenceId, bool ok)
{
	Writer writer;
	writer.message("stop", MessageType::Reply, sequenceId);
	writer.field(ThriftType::Boolean, 1);
	writer.boolean(ok);
	writer.stop();
	return writer.take();
}

bool DecodeStopReply(Reader &reader, bool &ok)
{
	ThriftType type = ThriftType::Stop;
	std::int16_t id = 0;
	for (;;)
	{
		const FieldStatus status = reader.field(type, id);
		if (status == FieldStatus::Stop)
			return reader.ok();
		if (status == FieldStatus::Error)
			return false;
		if (type == ThriftType::Boolean && id == 1)
		{
			if (!reader.boolean(ok))
				return false;
			continue;
		}
		if (!reader.skip(type))
			return false;
	}
}

std::vector<std::uint8_t> Frame(std::vector<std::uint8_t> payload)
{
	std::vector<std::uint8_t> frame;
	frame.reserve(payload.size() + 4);
	const auto size = static_cast<std::uint32_t>(payload.size());
	frame.push_back(static_cast<std::uint8_t>((size >> 24) & 0xFFu));
	frame.push_back(static_cast<std::uint8_t>((size >> 16) & 0xFFu));
	frame.push_back(static_cast<std::uint8_t>((size >> 8) & 0xFFu));
	frame.push_back(static_cast<std::uint8_t>(size & 0xFFu));
	frame.insert(frame.end(), payload.begin(), payload.end());
	return frame;
}

bool ParseFrameSize(const std::uint8_t *header, std::uint32_t &size)
{
	size = (static_cast<std::uint32_t>(header[0]) << 24) | (static_cast<std::uint32_t>(header[1]) << 16) | (static_cast<std::uint32_t>(header[2]) << 8) |
	       static_cast<std::uint32_t>(header[3]);
	return size > 0 && size <= MaxFrameSize;
}

bool ReadBlocking(HANDLE pipe, std::uint8_t *data, std::size_t size)
{
	std::size_t offset = 0;
	while (offset < size)
	{
		DWORD read = 0;
		const DWORD chunk = static_cast<DWORD>(size - offset);
		if (!ReadFile(pipe, data + offset, chunk, &read, nullptr))
			return false;
		if (read == 0)
			return false;
		offset += read;
	}
	return true;
}

bool WriteBlocking(HANDLE pipe, const std::uint8_t *data, std::size_t size)
{
	std::size_t offset = 0;
	while (offset < size)
	{
		DWORD written = 0;
		const DWORD chunk = static_cast<DWORD>(size - offset);
		if (!WriteFile(pipe, data + offset, chunk, &written, nullptr))
			return false;
		if (written == 0)
			return false;
		offset += written;
	}
	return true;
}

DWORD RemainingMilliseconds(ULONGLONG deadline)
{
	const ULONGLONG now = GetTickCount64();
	if (now >= deadline)
		return 0;
	const ULONGLONG remaining = deadline - now;
	return remaining > 0xFFFFFFFFull ? 0xFFFFFFFFu : static_cast<DWORD>(remaining);
}

bool ReadExactTimed(HANDLE pipe, HANDLE completion, std::uint8_t *data, std::size_t size, DWORD timeoutMs)
{
	const ULONGLONG deadline = GetTickCount64() + timeoutMs;
	HANDLE event = completion;
	if (event == nullptr)
	{
		event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		if (event == nullptr)
			return false;
	}
	std::size_t offset = 0;
	bool completed = true;
	while (offset < size)
	{
		const DWORD remaining = RemainingMilliseconds(deadline);
		if (remaining == 0)
		{
			completed = false;
			break;
		}
		OVERLAPPED overlapped{};
		overlapped.hEvent = event;
		ResetEvent(event);
		DWORD read = 0;
		const DWORD chunk = static_cast<DWORD>(size - offset);
		if (!ReadFile(pipe, data + offset, chunk, &read, &overlapped))
		{
			const DWORD error = GetLastError();
			if (error != ERROR_IO_PENDING)
			{
				completed = false;
				break;
			}
			if (WaitForSingleObject(event, remaining) != WAIT_OBJECT_0)
			{
				CancelIoEx(pipe, &overlapped);
				DWORD ignored = 0;
				GetOverlappedResult(pipe, &overlapped, &ignored, TRUE);
				completed = false;
				break;
			}
			if (!GetOverlappedResult(pipe, &overlapped, &read, FALSE))
			{
				completed = false;
				break;
			}
		}
		if (read == 0)
		{
			completed = false;
			break;
		}
		offset += read;
	}
	if (completion == nullptr)
		CloseHandle(event);
	return completed;
}

bool WriteExactTimed(HANDLE pipe, HANDLE completion, const std::uint8_t *data, std::size_t size, DWORD timeoutMs)
{
	const ULONGLONG deadline = GetTickCount64() + timeoutMs;
	HANDLE event = completion;
	if (event == nullptr)
	{
		event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		if (event == nullptr)
			return false;
	}
	std::size_t offset = 0;
	bool completed = true;
	while (offset < size)
	{
		const DWORD remaining = RemainingMilliseconds(deadline);
		if (remaining == 0)
		{
			completed = false;
			break;
		}
		OVERLAPPED overlapped{};
		overlapped.hEvent = event;
		ResetEvent(event);
		DWORD written = 0;
		const DWORD chunk = static_cast<DWORD>(size - offset);
		if (!WriteFile(pipe, data + offset, chunk, &written, &overlapped))
		{
			const DWORD error = GetLastError();
			if (error != ERROR_IO_PENDING)
			{
				completed = false;
				break;
			}
			if (WaitForSingleObject(event, remaining) != WAIT_OBJECT_0)
			{
				CancelIoEx(pipe, &overlapped);
				DWORD ignored = 0;
				GetOverlappedResult(pipe, &overlapped, &ignored, TRUE);
				completed = false;
				break;
			}
			if (!GetOverlappedResult(pipe, &overlapped, &written, FALSE))
			{
				completed = false;
				break;
			}
		}
		if (written == 0)
		{
			completed = false;
			break;
		}
		offset += written;
	}
	if (completion == nullptr)
		CloseHandle(event);
	return completed;
}

bool ReadBlockingFrame(HANDLE pipe, std::vector<std::uint8_t> &payload)
{
	std::uint8_t header[4]{};
	if (!ReadBlocking(pipe, header, sizeof(header)))
		return false;
	std::uint32_t size = 0;
	if (!ParseFrameSize(header, size))
		return false;
	payload.assign(size, 0);
	return ReadBlocking(pipe, payload.data(), payload.size());
}

bool WriteBlockingFrame(HANDLE pipe, const std::vector<std::uint8_t> &payload)
{
	const std::vector<std::uint8_t> frame = Frame(payload);
	return WriteBlocking(pipe, frame.data(), frame.size());
}

void JournalInitialize(KeyJournal *journal)
{
	std::memset(journal, 0, sizeof(KeyJournal));
	journal->magic = JournalMagic;
	journal->version = JournalVersion;
	journal->capacity = JournalCapacity;
}

bool JournalCompatible(const KeyJournal *journal)
{
	return journal != nullptr && journal->magic == JournalMagic && journal->version == JournalVersion && journal->capacity == JournalCapacity;
}

bool JournalAppend(KeyJournal *journal, const std::uint8_t *key)
{
	const LONG64 index = InterlockedIncrement64(&journal->reserved) - 1;
	if (index < 0 || index >= static_cast<LONG64>(JournalCapacity))
	{
		InterlockedIncrement64(&journal->dropped);
		return false;
	}
	KeySlot &slot = journal->entries[index];
	std::memcpy(slot.key, key, KeySize);
	MemoryBarrier();
	InterlockedExchange64(&slot.committed, 1);
	return true;
}

LONG64 JournalReserved(const KeyJournal *journal)
{
	return static_cast<LONG64>(journal->reserved);
}

LONG64 JournalDropped(const KeyJournal *journal)
{
	return static_cast<LONG64>(journal->dropped);
}

bool JournalRead(const KeyJournal *journal, LONG64 index, std::uint8_t *key)
{
	if (index < 0 || index >= static_cast<LONG64>(JournalCapacity))
		return false;
	const KeySlot &slot = journal->entries[index];
	if (InterlockedCompareExchange64(const_cast<volatile LONG64 *>(&slot.committed), 1, 1) != 1)
		return false;
	std::memcpy(key, slot.key, KeySize);
	return true;
}

struct Reader::JState
{
	JState(const std::uint8_t *data, std::size_t size)
	    : impl(data, size)
	{
	}

	JReaderImpl impl;
};

Reader::Reader(const std::uint8_t *data, std::size_t size)
    : m_state(std::make_unique<JState>(data, size))
{
}

Reader::~Reader() = default;

bool Reader::ok() const
{
	return m_state->impl.ok();
}

bool Reader::message(std::string &name, MessageType &type, std::int32_t &sequenceId)
{
	return m_state->impl.message(name, type, sequenceId);
}

FieldStatus Reader::field(ThriftType &type, std::int16_t &id)
{
	return m_state->impl.field(type, id);
}

bool Reader::boolean(bool &value)
{
	return m_state->impl.boolean(value);
}

bool Reader::i32(std::int32_t &value)
{
	return m_state->impl.i32(value);
}

bool Reader::i64(std::int64_t &value)
{
	return m_state->impl.i64(value);
}

bool Reader::blob(std::vector<std::uint8_t> &value, std::size_t maxSize)
{
	return m_state->impl.blob(value, maxSize);
}

bool Reader::string(std::string &value, std::size_t maxSize)
{
	return m_state->impl.string(value, maxSize);
}

bool Reader::skip(ThriftType type)
{
	return m_state->impl.skip(type);
}
}
