#pragma once

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace hookipc
{
inline constexpr std::uint32_t KeySize = 32;
inline constexpr std::uint32_t JournalCapacity = 1u << 18;
inline constexpr std::uint32_t JournalMagic = 0x4a4b4a31u;
inline constexpr std::uint32_t JournalVersion = 2u;
inline constexpr std::uint32_t MaxFrameSize = 64u * 1024u;
inline constexpr std::uint32_t MaxBlobSize = 4096u;
inline constexpr std::uint32_t MaxNameSize = 256u;
inline constexpr std::size_t MaxMessageNameSize = 64;

enum class ThriftType : std::uint8_t
{
	Stop = 0,
	Boolean = 2,
	Byte = 3,
	Double = 4,
	I16 = 6,
	I32 = 8,
	I64 = 10,
	String = 11,
	Struct = 12
};

enum class MessageType : std::uint32_t
{
	Call = 1,
	Reply = 2,
	Exception = 3,
	Oneway = 4
};

enum class FieldStatus
{
	Value,
	Stop,
	Error
};

struct StartRequest
{
	std::int64_t aesRva = 0;
	std::vector<std::uint8_t> prologue;
	std::string journalName;
	std::string eventName;
};

struct StartReply
{
	bool ok = false;
	std::string error;
};

class Reader
{
public:
	Reader(const std::uint8_t *data, std::size_t size);
	~Reader();
	Reader(const Reader &) = delete;
	Reader &operator=(const Reader &) = delete;
	bool ok() const;
	bool message(std::string &name, MessageType &type, std::int32_t &sequenceId);
	FieldStatus field(ThriftType &type, std::int16_t &id);
	bool boolean(bool &value);
	bool i32(std::int32_t &value);
	bool i64(std::int64_t &value);
	bool blob(std::vector<std::uint8_t> &value, std::size_t maxSize);
	bool string(std::string &value, std::size_t maxSize);
	bool skip(ThriftType type);

private:
	struct JState;
	std::unique_ptr<JState> m_state;
};

std::wstring PipeName(std::uint32_t processId);
std::vector<std::uint8_t> EncodeStartCall(std::int32_t sequenceId, const StartRequest &request);
bool DecodeStartCall(Reader &reader, StartRequest &request);
std::vector<std::uint8_t> EncodeStartReply(std::int32_t sequenceId, bool ok, const std::string &error);
bool DecodeStartReply(Reader &reader, StartReply &reply);
std::vector<std::uint8_t> EncodeStopCall(std::int32_t sequenceId);
bool DecodeStopCall(Reader &reader);
std::vector<std::uint8_t> EncodeStopReply(std::int32_t sequenceId, bool ok);
bool DecodeStopReply(Reader &reader, bool &ok);
std::vector<std::uint8_t> Frame(std::vector<std::uint8_t> payload);
bool ParseFrameSize(const std::uint8_t *header, std::uint32_t &size);
bool ReadBlocking(HANDLE pipe, std::uint8_t *data, std::size_t size);
bool WriteBlocking(HANDLE pipe, const std::uint8_t *data, std::size_t size);
DWORD RemainingMilliseconds(ULONGLONG deadline);
bool ReadExactTimed(HANDLE pipe, HANDLE completion, std::uint8_t *data, std::size_t size, DWORD timeoutMs);
bool WriteExactTimed(HANDLE pipe, HANDLE completion, const std::uint8_t *data, std::size_t size, DWORD timeoutMs);
bool ReadBlockingFrame(HANDLE pipe, std::vector<std::uint8_t> &payload);
bool WriteBlockingFrame(HANDLE pipe, const std::vector<std::uint8_t> &payload);

#pragma pack(push, 8)
struct KeySlot
{
	volatile LONG64 committed;
	std::uint8_t key[KeySize];
};

struct KeyJournal
{
	std::uint32_t magic;
	std::uint32_t version;
	std::uint64_t capacity;
	volatile LONG64 reserved;
	volatile LONG64 dropped;
	KeySlot entries[JournalCapacity];
};
#pragma pack(pop)

static_assert(sizeof(KeySlot) == 8 + KeySize, "unexpected key slot layout");
static_assert(offsetof(KeyJournal, entries) == 32, "unexpected key journal layout");

void JournalInitialize(KeyJournal *journal);
bool JournalCompatible(const KeyJournal *journal);
bool JournalAppend(KeyJournal *journal, const std::uint8_t *key);
LONG64 JournalReserved(const KeyJournal *journal);
LONG64 JournalDropped(const KeyJournal *journal);
bool JournalRead(const KeyJournal *journal, LONG64 index, std::uint8_t *key);
}
