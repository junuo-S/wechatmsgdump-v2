#include <gtest/gtest.h>

#include <string>

#include <QDir>
#include <QFile>

#include "core_interface.h"

TEST(ComEntryTest, ProvidesApplicationAndManager)
{
	ComPtr<IJCoreEntry> entry(GetCoreEntry());
	ASSERT_NE(entry, nullptr);
	const ComPtr<IJCoreApplication> application(entry->getCoreApplication());
	ASSERT_NE(application, nullptr);
	EXPECT_FALSE(std::string(application->getVersion()).empty());
	const ComPtr<IJWeChatDBDecryptManager> manager(application->getDecryptManager());
	ASSERT_NE(manager, nullptr);
	ComPtr<IJCoreSubject> subject;
	ASSERT_EQ(manager.As(&subject), S_OK);
	ASSERT_NE(subject, nullptr);
	if (QFile::exists(QDir::currentPath() + QStringLiteral("/run_integration.flag")))
		EXPECT_FALSE(manager->startDecryptDataBase(DecryptOptions{}));
}

TEST(ComEntryTest, SurvivesRepeatedQueries)
{
	for (int i = 0; i < 100; ++i)
	{
		ComPtr<IJCoreEntry> entry(GetCoreEntry());
		ASSERT_NE(entry, nullptr);
		const ComPtr<IJCoreApplication> application(entry->getCoreApplication());
		ASSERT_NE(application, nullptr);
		EXPECT_NE(application->getDecryptManager(), nullptr);
	}
}
