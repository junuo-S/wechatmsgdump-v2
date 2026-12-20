#include "view/service/viewdataset.h"

#include <QFileInfo>

#include "view/parser/parserfactory.h"

JViewDataset::JViewDataset() = default;

JViewDataset::~JViewDataset()
{
	close();
}

bool JViewDataset::open(const QString &path, JViewDatabaseInfo *info, QString *errorMessage)
{
	close();
	if (!m_connection.open(path, errorMessage))
		return false;
	if (!JSchemaProber::probe(m_connection, &m_profile, errorMessage))
	{
		close();
		return false;
	}
	m_parser = JParserFactory::createInstance(m_profile.version, &m_connection);
	if (!m_parser)
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("暂不支持该数据库版本");
		close();
		return false;
	}
	if (!m_parser->initialize(errorMessage))
	{
		if (m_parser->isCancelled() && errorMessage != nullptr)
			*errorMessage = QStringLiteral("操作已取消");
		close();
		return false;
	}
	if (m_parser->isCancelled())
	{
		if (errorMessage != nullptr)
			*errorMessage = QStringLiteral("操作已取消");
		close();
		return false;
	}
	if (info != nullptr)
	{
		info->version = m_profile.version;
		info->versionLabel = m_profile.versionLabel;
		info->databasePath = m_connection.filePath();
		info->fileSize = QFileInfo(m_connection.filePath()).size();
		info->tableCount = static_cast<std::uint32_t>(m_profile.tables.size());
		info->messageTableCount = m_profile.messageTableCount;
		info->hasAvatars = m_profile.hasAvatars;
		info->hasSessions = m_profile.hasSessions;
		info->hasGroupMembers = m_profile.hasGroupMembers;
		info->hasSearch = m_profile.hasSearch;
	}
	return true;
}

void JViewDataset::close()
{
	m_parser.reset();
	m_connection.close();
	m_profile = JSchemaProfile();
}

bool JViewDataset::isOpen() const
{
	return m_parser != nullptr && m_connection.isOpen();
}

JDatabaseParser *JViewDataset::parser() const
{
	return m_parser.get();
}

const JSchemaProfile &JViewDataset::profile() const
{
	return m_profile;
}
