#include <gtest/gtest.h>

#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "hook_ipc.h"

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
