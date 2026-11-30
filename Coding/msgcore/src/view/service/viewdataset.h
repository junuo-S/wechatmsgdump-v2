#pragma once

#include <memory>

#include "view_types.h"
#include "view/database/schemaprober.h"
#include "view/database/sqliteconnection.h"
#include "view/parser/databaseparser.h"

class JViewDataset
{
public:
	JViewDataset();
	~JViewDataset();

	JViewDataset(const JViewDataset &) = delete;
	JViewDataset &operator=(const JViewDataset &) = delete;

	bool open(const QString &path, JViewDatabaseInfo *info, QString *errorMessage);
	void close();
	bool isOpen() const;
	JDatabaseParser *parser() const;
	const JSchemaProfile &profile() const;

private:
	JSqliteConnection m_connection;
	std::unique_ptr<JDatabaseParser> m_parser;
	JSchemaProfile m_profile;
};
