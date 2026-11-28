#pragma once

#include <openssl/evp.h>

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QSet>
#include <QString>

#include <cstdint>

class JDatabaseKeyMatcher
{
public:
	JDatabaseKeyMatcher();
	~JDatabaseKeyMatcher();
	JDatabaseKeyMatcher(const JDatabaseKeyMatcher &) = delete;
	JDatabaseKeyMatcher &operator=(const JDatabaseKeyMatcher &) = delete;
	void setDataPath(const QString &dataPath);
	bool hasDataPath() const;
	const QString &dataPath() const;
	bool refresh();
	void addKey(const std::uint8_t *key);
	int matchedCount() const;
	int databaseCount() const;
	QHash<QString, QByteArray> takeKeys();
	void wipe();

private:
	struct JDatabase
	{
		QString relativePath;
		QByteArray page;
		bool matched = false;
	};
	JDatabase *findDatabase(const QString &relativePath);
	void matchDatabase(JDatabase &database, const QByteArray &key);
	bool matchesPage(const QByteArray &page, const QByteArray &key);

	QString m_dataPath;
	QList<JDatabase> m_databases;
	QList<QByteArray> m_candidates;
	QSet<QByteArray> m_seenHashes;
	QHash<QString, QByteArray> m_keys;
	EVP_CIPHER_CTX *m_cipher = nullptr;
	int m_matchCount = 0;
};
