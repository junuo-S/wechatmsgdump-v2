#pragma once

#include <windows.h>

#include <QByteArray>
#include <QString>

#include <cstdint>
#include <string>
#include <vector>

class JHookSession
{
public:
	JHookSession(std::uint32_t processId, QString modulePath);
	~JHookSession();
	JHookSession(const JHookSession &) = delete;
	JHookSession &operator=(const JHookSession &) = delete;
	bool connect(SECURITY_ATTRIBUTES *attributes, DWORD timeoutMs, QString *errorMessage);
	bool start(std::uint64_t aesRva, const QByteArray &prologue, const std::string &journalName, const std::string &eventName, QString *errorMessage);
	bool stop(QString *errorMessage);

private:
	bool createChannel(SECURITY_ATTRIBUTES *attributes);
	bool injectModule(QString *errorMessage);
	bool acceptClient(DWORD timeoutMs);
	bool readFrame(std::vector<std::uint8_t> &payload, DWORD timeoutMs);
	bool writeFrame(const std::vector<std::uint8_t> &payload, DWORD timeoutMs);
	bool readExact(void *buffer, DWORD size, DWORD timeoutMs);
	bool writeExact(const void *buffer, DWORD size, DWORD timeoutMs);

	std::uint32_t m_processId;
	QString m_modulePath;
	HANDLE m_pipe = INVALID_HANDLE_VALUE;
	HANDLE m_event = nullptr;
	bool m_stopped = false;
};
