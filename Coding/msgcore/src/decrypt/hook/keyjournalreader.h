#pragma once

#include <windows.h>

#include <QString>

#include <cstdint>
#include <string>

#include "hook_ipc.h"

class JKeyJournalReader
{
public:
	JKeyJournalReader() = default;
	~JKeyJournalReader();
	JKeyJournalReader(const JKeyJournalReader &) = delete;
	JKeyJournalReader &operator=(const JKeyJournalReader &) = delete;
	bool create(SECURITY_ATTRIBUTES *attributes, QString *errorMessage);
	HANDLE dataEvent() const;
	LONG64 reserved() const;
	bool read(LONG64 index, std::uint8_t *key) const;
	void wipe();
	const std::string &journalName() const;
	const std::string &eventName() const;

private:
	HANDLE m_mapping = nullptr;
	hookipc::KeyJournal *m_journal = nullptr;
	HANDLE m_event = nullptr;
	std::string m_journalName;
	std::string m_eventName;
};
