#include <gtest/gtest.h>

#include <chrono>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "hook_protocol.h"

TEST(HookIpcTest, DerivesProcessScopedNames)
{
	EXPECT_EQ(hookipc::PipeName(42), std::wstring(L"\\\\.\\pipe\\wechatmsgdump_hook_42"));
}

TEST(HookIpcTest, RoundTripsStartCall)
{
	hookipc::StartRequest request;
	request.aesRva = 0x5B5AEE0;
	request.prologue = {0x48, 0x83, 0xEC, 0x08, 0x48, 0xC7, 0xC0, 0xFF, 0xFF, 0xFF, 0xFF, 0x48, 0x85, 0xC9};
	request.journalName = "Local\\wechatmsgdump_keys_test";
	request.eventName = "Local\\wechatmsgdump_keys_event_test";
	const std::vector<std::uint8_t> encoded = hookipc::EncodeStartCall(7, request);
	hookipc::Reader reader(encoded.data(), encoded.size());
	std::string name;
	hookipc::MessageType type = hookipc::MessageType::Reply;
	std::int32_t sequenceId = 0;
	ASSERT_TRUE(reader.message(name, type, sequenceId));
	EXPECT_EQ(name, "start");
	EXPECT_EQ(type, hookipc::MessageType::Call);
	EXPECT_EQ(sequenceId, 7);
	hookipc::StartRequest decoded;
	ASSERT_TRUE(hookipc::DecodeStartCall(reader, decoded));
	EXPECT_EQ(decoded.aesRva, request.aesRva);
	EXPECT_EQ(decoded.prologue, request.prologue);
	EXPECT_EQ(decoded.journalName, request.journalName);
	EXPECT_EQ(decoded.eventName, request.eventName);
}

TEST(HookIpcTest, RoundTripsStartAndStopReplies)
{
	const std::vector<std::uint8_t> encoded = hookipc::EncodeStartReply(3, false, "AES prologue mismatch");
	hookipc::Reader reader(encoded.data(), encoded.size());
	std::string name;
	hookipc::MessageType type = hookipc::MessageType::Call;
	std::int32_t sequenceId = 0;
	ASSERT_TRUE(reader.message(name, type, sequenceId));
	EXPECT_EQ(name, "start");
	EXPECT_EQ(type, hookipc::MessageType::Reply);
	EXPECT_EQ(sequenceId, 3);
	hookipc::StartReply reply;
	ASSERT_TRUE(hookipc::DecodeStartReply(reader, reply));
	EXPECT_FALSE(reply.ok);
	EXPECT_EQ(reply.error, "AES prologue mismatch");
	const std::vector<std::uint8_t> stopReply = hookipc::EncodeStopReply(4, true);
	hookipc::Reader stopReader(stopReply.data(), stopReply.size());
	ASSERT_TRUE(stopReader.message(name, type, sequenceId));
	EXPECT_EQ(name, "stop");
	bool ok = false;
	ASSERT_TRUE(hookipc::DecodeStopReply(stopReader, ok));
	EXPECT_TRUE(ok);
}

TEST(HookIpcTest, RejectsInvalidFrames)
{
	const std::uint8_t oversized[4] = {0x00, 0x01, 0x00, 0x01};
	std::uint32_t size = 0;
	EXPECT_FALSE(hookipc::ParseFrameSize(oversized, size));
	const std::uint8_t empty[4] = {0, 0, 0, 0};
	EXPECT_FALSE(hookipc::ParseFrameSize(empty, size));
	const std::uint8_t valid[4] = {0, 0, 0, 12};
	EXPECT_TRUE(hookipc::ParseFrameSize(valid, size));
	EXPECT_EQ(size, 12u);
}

TEST(HookIpcTest, JournalAppendAndRead)
{
	const std::unique_ptr<hookipc::KeyJournal> journal = std::make_unique<hookipc::KeyJournal>();
	std::uint8_t key[hookipc::KeySize]{};
	for (std::uint32_t index = 0; index < hookipc::KeySize; ++index)
		key[index] = static_cast<std::uint8_t>(index + 1);
	hookipc::JournalAppend(journal.get(), key);
	EXPECT_EQ(hookipc::JournalReserved(journal.get()), 1);
	std::uint8_t read[hookipc::KeySize]{};
	ASSERT_TRUE(hookipc::JournalRead(journal.get(), 0, read));
	EXPECT_EQ(std::memcmp(read, key, hookipc::KeySize), 0);
	EXPECT_FALSE(hookipc::JournalRead(journal.get(), 1, read));
}

TEST(HookIpcTest, RejectsAJournalOfAnotherLayout)
{
	const std::unique_ptr<hookipc::KeyJournal> journal = std::make_unique<hookipc::KeyJournal>();
	EXPECT_FALSE(hookipc::JournalCompatible(journal.get()));
	hookipc::JournalInitialize(journal.get());
	EXPECT_TRUE(hookipc::JournalCompatible(journal.get()));
	EXPECT_EQ(journal->capacity, hookipc::JournalCapacity);
	EXPECT_EQ(offsetof(hookipc::KeyJournal, entries), 32u);
	journal->version = hookipc::JournalVersion + 1;
	EXPECT_FALSE(hookipc::JournalCompatible(journal.get()));
	journal->version = hookipc::JournalVersion;
	journal->magic = 0;
	EXPECT_FALSE(hookipc::JournalCompatible(journal.get()));
}

namespace
{
struct JPipePair
{
	HANDLE server = INVALID_HANDLE_VALUE;
	HANDLE client = INVALID_HANDLE_VALUE;

	~JPipePair()
	{
		if (client != INVALID_HANDLE_VALUE)
			CloseHandle(client);
		if (server != INVALID_HANDLE_VALUE)
			CloseHandle(server);
	}
};

bool OpenPipePair(JPipePair &pair)
{
	const std::wstring name = std::wstring(L"\\\\.\\pipe\\wechatmsgdump_ipc_") + std::to_wstring(GetCurrentProcessId()) + L"_" +
	                          std::to_wstring(GetTickCount64());
	pair.server = CreateNamedPipeW(name.c_str(), PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
	                               PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT, 1, 4096, 4096, 0, nullptr);
	if (pair.server == INVALID_HANDLE_VALUE)
		return false;
	pair.client = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
	return pair.client != INVALID_HANDLE_VALUE;
}

ULONGLONG ElapsedMilliseconds(ULONGLONG start)
{
	return GetTickCount64() - start;
}
}

TEST(HookIpcTest, ReadExactTimedStopsAtTheTotalDeadline)
{
	JPipePair pair;
	ASSERT_TRUE(OpenPipePair(pair));
	std::thread writer(
	    [&pair]()
	    {
		    for (int index = 0; index < 16; ++index)
		    {
			    const std::uint8_t value = static_cast<std::uint8_t>(index);
			    if (!hookipc::WriteExactTimed(pair.server, nullptr, &value, 1, 1000))
				    return;
			    std::this_thread::sleep_for(std::chrono::milliseconds(50));
		    }
	    });
	std::uint8_t buffer[8]{};
	const ULONGLONG start = GetTickCount64();
	const bool completed = hookipc::ReadExactTimed(pair.client, nullptr, buffer, sizeof(buffer), 200);
	const ULONGLONG elapsed = ElapsedMilliseconds(start);
	writer.join();
	EXPECT_FALSE(completed);
	EXPECT_GE(elapsed, 150u);
	EXPECT_LT(elapsed, 800u);
}

TEST(HookIpcTest, ReadExactTimedReturnsTheWholeBuffer)
{
	JPipePair pair;
	ASSERT_TRUE(OpenPipePair(pair));
	const std::uint8_t payload[8] = {1, 2, 3, 4, 5, 6, 7, 8};
	ASSERT_TRUE(hookipc::WriteExactTimed(pair.server, nullptr, payload, sizeof(payload), 1000));
	std::uint8_t buffer[8]{};
	ASSERT_TRUE(hookipc::ReadExactTimed(pair.client, nullptr, buffer, sizeof(buffer), 1000));
	EXPECT_EQ(std::memcmp(buffer, payload, sizeof(payload)), 0);
}

TEST(HookIpcTest, WriteExactTimedDeliversTheWholeBuffer)
{
	JPipePair pair;
	ASSERT_TRUE(OpenPipePair(pair));
	const std::uint8_t payload[16] = {9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 1, 2, 3, 4, 5, 6};
	ASSERT_TRUE(hookipc::WriteExactTimed(pair.client, nullptr, payload, sizeof(payload), 1000));
	std::uint8_t buffer[16]{};
	ASSERT_TRUE(hookipc::ReadExactTimed(pair.server, nullptr, buffer, sizeof(buffer), 1000));
	EXPECT_EQ(std::memcmp(buffer, payload, sizeof(payload)), 0);
}

TEST(HookIpcTest, CountsTheKeysThatDoNotFitInTheJournal)
{
	const std::size_t capacity = hookipc::JournalCapacity;
	std::unique_ptr<hookipc::KeyJournal> journal = std::make_unique<hookipc::KeyJournal>();
	std::uint8_t key[hookipc::KeySize] = {};
	bool appended = true;
	for (std::size_t index = 0; index < capacity; ++index)
		appended = hookipc::JournalAppend(journal.get(), key) && appended;
	EXPECT_TRUE(appended);
	EXPECT_EQ(hookipc::JournalDropped(journal.get()), 0);
	EXPECT_FALSE(hookipc::JournalAppend(journal.get(), key));
	EXPECT_EQ(hookipc::JournalDropped(journal.get()), 1);
	EXPECT_EQ(hookipc::JournalReserved(journal.get()), static_cast<LONG64>(capacity) + 1);
}
