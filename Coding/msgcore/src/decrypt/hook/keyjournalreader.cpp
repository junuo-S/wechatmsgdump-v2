#include "decrypt/hook/keyjournalreader.h"

#include <QUuid>

JKeyJournalReader::~JKeyJournalReader()
{
	wipe();
	if (m_journal != nullptr)
	{
		UnmapViewOfFile(m_journal);
		m_journal = nullptr;
	}
	if (m_mapping != nullptr)
	{
		CloseHandle(m_mapping);
		m_mapping = nullptr;
	}
	if (m_event != nullptr)
	{
		CloseHandle(m_event);
		m_event = nullptr;
	}
}

bool JKeyJournalReader::create(SECURITY_ATTRIBUTES *attributes, QString *errorMessage)
{
	const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
	const QString journalName = QStringLiteral("Local\\wechatmsgdump_keys_%1").arg(id);
	const QString eventName = QStringLiteral("Local\\wechatmsgdump_keys_event_%1").arg(id);
	const std::wstring journalWide = journalName.toStdWString();
	const std::wstring eventWide = eventName.toStdWString();
	const auto size = static_cast<DWORD>(sizeof(hookipc::KeyJournal));
	m_mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, attributes, PAGE_READWRITE, 0, size, journalWide.c_str());
	if (m_mapping == nullptr)
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("Failed to create the key journal (%1)").arg(GetLastError());
		return false;
	}
	m_journal = static_cast<hookipc::KeyJournal *>(MapViewOfFile(m_mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(hookipc::KeyJournal)));
	if (m_journal == nullptr)
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("Failed to map the key journal (%1)").arg(GetLastError());
		return false;
	}
	SecureZeroMemory(m_journal, sizeof(hookipc::KeyJournal));
	m_event = CreateEventW(attributes, FALSE, FALSE, eventWide.c_str());
	if (m_event == nullptr)
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("Failed to create the key event (%1)").arg(GetLastError());
		return false;
	}
	ResetEvent(m_event);
	m_journalName = journalName.toUtf8().toStdString();
	m_eventName = eventName.toUtf8().toStdString();
	return true;
}

HANDLE JKeyJournalReader::dataEvent() const
{
	return m_event;
}

LONG64 JKeyJournalReader::reserved() const
{
	if (m_journal == nullptr)
		return 0;
	return hookipc::JournalReserved(m_journal);
}

bool JKeyJournalReader::read(LONG64 index, std::uint8_t *key) const
{
	if (m_journal == nullptr)
		return false;
	return hookipc::JournalRead(m_journal, index, key);
}

void JKeyJournalReader::wipe()
{
	if (m_journal != nullptr)
		SecureZeroMemory(m_journal, sizeof(hookipc::KeyJournal));
}

const std::string &JKeyJournalReader::journalName() const
{
	return m_journalName;
}

const std::string &JKeyJournalReader::eventName() const
{
	return m_eventName;
}
