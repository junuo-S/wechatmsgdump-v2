#include "decrypt/hook/hookchannel.h"

#include <vector>

#include "hook_ipc.h"

JHookChannel::JHookChannel(std::uint32_t processId)
    : m_processId(processId)
{
}

JHookChannel::~JHookChannel() = default;

bool JHookChannel::create(SECURITY_ATTRIBUTES *attributes)
{
	return m_pipe.create(hookipc::PipeName(m_processId), attributes);
}

bool JHookChannel::accept(DWORD timeoutMs)
{
	const ULONGLONG deadline = GetTickCount64() + timeoutMs;
	for (;;)
	{
		const ULONGLONG now = GetTickCount64();
		if (now >= deadline)
			return false;
		if (!m_pipe.accept(static_cast<DWORD>(deadline - now)))
			return false;
		if (m_pipe.clientProcessId() == m_processId)
			return true;
		m_pipe.disconnectClient();
	}
}

bool JHookChannel::start(const JHookTarget &target, const std::string &journalName, const std::string &eventName, QString *errorMessage)
{
	const std::int32_t sequenceId = 1;
	hookipc::StartRequest request;
	request.aesRva = static_cast<std::int64_t>(target.aesRva);
	request.prologue.reserve(static_cast<std::size_t>(target.prologue.size()));
	for (const char value : target.prologue)
		request.prologue.push_back(static_cast<std::uint8_t>(value));
	request.journalName = journalName;
	request.eventName = eventName;
	if (!m_pipe.writeFrame(hookipc::EncodeStartCall(sequenceId, request), 5000))
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("Failed to send the start command to the hook module");
		return false;
	}
	std::vector<std::uint8_t> reply;
	if (!m_pipe.readFrame(reply, 20000))
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("The hook module did not answer the start command");
		return false;
	}
	hookipc::Reader reader(reply.data(), reply.size());
	std::string name;
	hookipc::MessageType type = hookipc::MessageType::Call;
	std::int32_t replySequenceId = 0;
	if (!reader.message(name, type, replySequenceId) || type != hookipc::MessageType::Reply || replySequenceId != sequenceId)
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("The hook module answered with an invalid message");
		return false;
	}
	hookipc::StartReply parsed;
	if (!hookipc::DecodeStartReply(reader, parsed))
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("The hook module answered with an invalid start reply");
		return false;
	}
	if (!parsed.ok)
	{
		if (errorMessage)
		{
			const QString detail = QString::fromStdString(parsed.error);
			*errorMessage = detail.isEmpty() ? QStringLiteral("The hook module failed to install the AES hook") : detail;
		}
		return false;
	}
	return true;
}

void JHookChannel::stop()
{
	if (!m_pipe.connected())
		return;
	const std::int32_t sequenceId = 2;
	if (!m_pipe.writeFrame(hookipc::EncodeStopCall(sequenceId), 2000))
		return;
	std::vector<std::uint8_t> reply;
	if (!m_pipe.readFrame(reply, 2000))
		return;
	hookipc::Reader reader(reply.data(), reply.size());
	std::string name;
	hookipc::MessageType type = hookipc::MessageType::Call;
	std::int32_t replySequenceId = 0;
	if (!reader.message(name, type, replySequenceId) || type != hookipc::MessageType::Reply || replySequenceId != sequenceId)
		return;
	bool stopped = false;
	hookipc::DecodeStopReply(reader, stopped);
}
