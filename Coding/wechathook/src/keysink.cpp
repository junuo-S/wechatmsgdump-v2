#include "keysink.h"

JKeySink::~JKeySink()
{
	detach();
}

bool JKeySink::attach(const std::wstring &journalName, const std::wstring &eventName, std::string &error)
{
	detach();
	HANDLE mapping = OpenFileMappingW(FILE_MAP_WRITE | FILE_MAP_READ, FALSE, journalName.c_str());
	if (mapping == nullptr)
	{
		error = "key journal is not available";
		return false;
	}
	void *view = MapViewOfFile(mapping, FILE_MAP_WRITE | FILE_MAP_READ, 0, 0, sizeof(hookipc::KeyJournal));
	CloseHandle(mapping);
	if (view == nullptr)
	{
		error = "key journal view is not available";
		return false;
	}
	hookipc::KeyJournal *journal = static_cast<hookipc::KeyJournal *>(view);
	HANDLE event = OpenEventW(EVENT_MODIFY_STATE, FALSE, eventName.c_str());
	if (event == nullptr)
	{
		UnmapViewOfFile(journal);
		error = "key event is not available";
		return false;
	}
	m_journal = journal;
	m_event = event;
	return true;
}

void JKeySink::append(const std::uint8_t *key)
{
	if (m_journal == nullptr || m_event == nullptr || key == nullptr)
		return;
	hookipc::JournalAppend(m_journal, key);
	SetEvent(m_event);
}

void JKeySink::wipe()
{
	if (m_journal != nullptr)
		SecureZeroMemory(m_journal, sizeof(hookipc::KeyJournal));
}

void JKeySink::detach()
{
	if (m_journal != nullptr)
	{
		UnmapViewOfFile(m_journal);
		m_journal = nullptr;
	}
	if (m_event != nullptr)
	{
		CloseHandle(m_event);
		m_event = nullptr;
	}
}
