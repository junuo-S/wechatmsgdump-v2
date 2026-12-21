#include <gtest/gtest.h>

#include <string>

#include <QDir>
#include <QFile>

#include "../support/coreaccess.h"

TEST(ComEntryTest, ProvidesApplicationAndManager)
{
	const ComPtr<IJCoreEntry> entry = JTestCore::CreateEntry();
	ASSERT_NE(entry, nullptr);
	const ComPtr<IJCoreApplication> application(entry->getCoreApplication());
	ASSERT_NE(application, nullptr);
	const char *version = application->getVersion();
	ASSERT_NE(version, nullptr);
	EXPECT_FALSE(std::string(version).empty());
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
		const ComPtr<IJCoreEntry> entry = JTestCore::CreateEntry();
		ASSERT_NE(entry, nullptr);
		const ComPtr<IJCoreApplication> application(entry->getCoreApplication());
		ASSERT_NE(application, nullptr);
		EXPECT_NE(application->getDecryptManager(), nullptr);
		EXPECT_NE(application->getViewManager(), nullptr);
		EXPECT_NE(application->getViewPresenter(), nullptr);
	}
}

TEST(ComEntryTest, CreatesIndependentEntriesWithOwnApplication)
{
	const ComPtr<IJCoreEntry> first = JTestCore::CreateEntry();
	const ComPtr<IJCoreEntry> second = JTestCore::CreateEntry();
	ASSERT_NE(first, nullptr);
	ASSERT_NE(second, nullptr);
	EXPECT_NE(first.Get(), second.Get());
	const ComPtr<IJCoreApplication> firstApplication(first->getCoreApplication());
	const ComPtr<IJCoreApplication> secondApplication(second->getCoreApplication());
	ASSERT_NE(firstApplication, nullptr);
	ASSERT_NE(secondApplication, nullptr);
	EXPECT_EQ(firstApplication.Get(), first->getCoreApplication());
	EXPECT_EQ(secondApplication.Get(), second->getCoreApplication());
	EXPECT_NE(firstApplication.Get(), secondApplication.Get());
	EXPECT_NE(firstApplication->getDecryptManager(), secondApplication->getDecryptManager());
	EXPECT_NE(firstApplication->getViewManager(), secondApplication->getViewManager());
	EXPECT_NE(firstApplication->getViewPresenter(), secondApplication->getViewPresenter());
}
