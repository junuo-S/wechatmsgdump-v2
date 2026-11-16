#include "controlsession.h"

#include <vector>

#include "hookservice.h"

JControlSession::JControlSession(HANDLE pipe, JHookService &service) : m_pipe(pipe), m_service(service)
{
}

JControlSession::~JControlSession()
{
	if (m_pipe != nullptr && m_pipe != INVALID_HANDLE_VALUE)
		CloseHandle(m_pipe);
}

bool JControlSession::serve()
{
	for (;;)
	{
		std::vector<std::uint8_t> frame;
		if (!hookipc::ReadBlockingFrame(m_pipe, frame))
			return false;
		hookipc::Reader reader(frame.data(), frame.size());
		std::string name;
		hookipc::MessageType type = hookipc::MessageType::Call;
		std::int32_t sequenceId = 0;
		if (!reader.message(name, type, sequenceId) || type != hookipc::MessageType::Call)
			return false;
		if (name == "start")
		{
			if (!handleStart(reader, sequenceId))
				return false;
			continue;
		}
		if (name == "stop")
		{
			if (!handleStop(reader, sequenceId))
				return false;
			continue;
		}
		return false;
	}
}

bool JControlSession::handleStart(hookipc::Reader &reader, std::int32_t sequenceId)
{
	hookipc::StartRequest request;
	if (!hookipc::DecodeStartCall(reader, request))
		return false;
	std::string error;
	const bool ok = m_service.startCapture(request, error);
	return hookipc::WriteBlockingFrame(m_pipe, hookipc::EncodeStartReply(sequenceId, ok, error));
}

bool JControlSession::handleStop(hookipc::Reader &reader, std::int32_t sequenceId)
{
	if (!hookipc::DecodeStopCall(reader))
		return false;
	m_service.stopCapture();
	return hookipc::WriteBlockingFrame(m_pipe, hookipc::EncodeStopReply(sequenceId, true));
}
