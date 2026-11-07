#include <gtest/gtest.h>

#include <string>

#include "core_interface.h"

TEST(ComEntryTest, ProvidesApplicationAndManager)
{
	IJCoreEntry *entry = GetCoreEntry();
	ASSERT_NE(entry, nullptr);
	IJCoreApplication *application = entry->GetCoreApplication();
	ASSERT_NE(application, nullptr);
	EXPECT_FALSE(std::string(application->GetVersion()).empty());
	IJWeChatDBDecryptManager *manager = application->GetDecryptManager();
	ASSERT_NE(manager, nullptr);
	IJCoreSubject *subject = nullptr;
	ASSERT_EQ(manager->QueryInterface(__uuidof(IJCoreSubject), reinterpret_cast<void **>(&subject)), S_OK);
	ASSERT_NE(subject, nullptr);
	subject->Release();
	EXPECT_FALSE(manager->StartReadWeChatProcess());
	EXPECT_FALSE(manager->StartDecryptDataBase(DecryptOptions{}));
}

TEST(ComEntryTest, SurvivesRepeatedQueries)
{
	for (int i = 0; i < 100; ++i)
	{
		IJCoreEntry *entry = GetCoreEntry();
		ASSERT_NE(entry, nullptr);
		IJCoreApplication *application = entry->GetCoreApplication();
		ASSERT_NE(application, nullptr);
		EXPECT_NE(application->GetDecryptManager(), nullptr);
	}
}
