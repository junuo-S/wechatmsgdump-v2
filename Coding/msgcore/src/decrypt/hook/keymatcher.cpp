#include "decrypt/hook/keymatcher.h"

#include <QByteArrayView>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QStringList>

#include <utility>

#include "decrypt/decryptor/wechat4page.h"

static constexpr int gs_keySize = 32;

JDatabaseKeyMatcher::~JDatabaseKeyMatcher()
{
	wipe();
}

void JDatabaseKeyMatcher::setDataPath(const QString &dataPath)
{
	if (m_dataPath == dataPath)
		return;
	m_dataPath = dataPath;
	for (JDatabase &database : m_databases)
	{
		database.page.fill(0);
		database.relativePath.clear();
	}
	m_databases.clear();
	for (auto iterator = m_keys.begin(); iterator != m_keys.end(); ++iterator)
		iterator.value().fill(0);
	m_keys.clear();
	m_matchCount = 0;
}

bool JDatabaseKeyMatcher::hasDataPath() const
{
	return !m_dataPath.isEmpty();
}

const QString &JDatabaseKeyMatcher::dataPath() const
{
	return m_dataPath;
}

bool JDatabaseKeyMatcher::refresh()
{
	if (m_dataPath.isEmpty())
		return false;
	bool added = false;
	const QDir root(m_dataPath);
	QDirIterator iterator(m_dataPath, QStringList{QStringLiteral("*.db")}, QDir::Files, QDirIterator::Subdirectories);
	while (iterator.hasNext())
	{
		const QString path = iterator.next();
		const QString relativePath = root.relativeFilePath(path);
		QFile file(path);
		if (!file.open(QIODevice::ReadOnly))
			continue;
		const QByteArray page = file.read(wechat4page::PageSize);
		file.close();
		if (page.size() != wechat4page::PageSize)
			continue;
		JDatabase *existing = findDatabase(relativePath);
		if (existing != nullptr)
		{
			if (page.left(wechat4page::SaltSize) == existing->page.left(wechat4page::SaltSize))
				continue;
			if (existing->matched)
			{
				auto keyIterator = m_keys.find(existing->relativePath);
				if (keyIterator != m_keys.end())
				{
					keyIterator.value().fill(0);
					m_keys.erase(keyIterator);
				}
				--m_matchCount;
				existing->matched = false;
			}
			existing->page = page;
			for (const QByteArray &candidate : m_candidates)
				matchDatabase(*existing, candidate);
			added = true;
			continue;
		}
		JDatabase database{relativePath, page, false};
		for (const QByteArray &candidate : m_candidates)
			matchDatabase(database, candidate);
		m_databases.append(std::move(database));
		added = true;
	}
	return added;
}

void JDatabaseKeyMatcher::addKey(const std::uint8_t *key)
{
	if (key == nullptr)
		return;
	const QByteArray digest = QCryptographicHash::hash(QByteArrayView(reinterpret_cast<const char *>(key), gs_keySize), QCryptographicHash::Sha256);
	if (m_seenHashes.contains(digest))
		return;
	m_seenHashes.insert(digest);
	const QByteArray candidate(reinterpret_cast<const char *>(key), static_cast<qsizetype>(gs_keySize));
	m_candidates.append(candidate);
	for (JDatabase &database : m_databases)
		matchDatabase(database, candidate);
}

int JDatabaseKeyMatcher::matchedCount() const
{
	return m_matchCount;
}

int JDatabaseKeyMatcher::databaseCount() const
{
	return static_cast<int>(m_databases.size());
}

QHash<QString, QByteArray> JDatabaseKeyMatcher::takeKeys()
{
	QHash<QString, QByteArray> keys = std::move(m_keys);
	m_keys.clear();
	return keys;
}

void JDatabaseKeyMatcher::wipe()
{
	for (QByteArray &candidate : m_candidates)
		candidate.fill(0);
	m_candidates.clear();
	m_seenHashes.clear();
	for (auto iterator = m_keys.begin(); iterator != m_keys.end(); ++iterator)
		iterator.value().fill(0);
	m_keys.clear();
	for (JDatabase &database : m_databases)
	{
		database.page.fill(0);
		database.relativePath.clear();
	}
	m_databases.clear();
	m_matchCount = 0;
}

JDatabaseKeyMatcher::JDatabase *JDatabaseKeyMatcher::findDatabase(const QString &relativePath)
{
	for (JDatabase &database : m_databases)
	{
		if (database.relativePath == relativePath)
			return &database;
	}
	return nullptr;
}

void JDatabaseKeyMatcher::matchDatabase(JDatabase &database, const QByteArray &key)
{
	if (database.matched || !m_probe.matches(database.page, key))
		return;
	database.matched = true;
	m_keys.insert(database.relativePath, key);
	++m_matchCount;
}
