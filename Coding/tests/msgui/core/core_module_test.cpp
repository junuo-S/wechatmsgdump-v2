#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

#include "core/core_module.h"

static QString CoreModulePath()
{
	return QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(QStringLiteral("msgcore.dll"));
}

TEST(JCoreModuleTest, LoadsApplicationServicesFromCoreLibrary)
{
	JCoreModule module(CoreModulePath());
	ASSERT_TRUE(module.load());
	EXPECT_TRUE(module.isLoaded());
	EXPECT_TRUE(module.errorString().isEmpty());
	EXPECT_FALSE(module.version().isEmpty());
	const ComPtr<IJWeChatDBDecryptManager> decryptManager = module.decryptManager();
	const ComPtr<IJWeChatDBViewManager> viewManager = module.viewManager();
	const ComPtr<IJViewPresenter> presenter = module.viewPresenter();
	EXPECT_NE(decryptManager.Get(), nullptr);
	EXPECT_NE(viewManager.Get(), nullptr);
	EXPECT_NE(presenter.Get(), nullptr);
}

TEST(JCoreModuleTest, RepeatedLoadKeepsTheSameServices)
{
	JCoreModule module(CoreModulePath());
	ASSERT_TRUE(module.load());
	const ComPtr<IJWeChatDBDecryptManager> firstDecryptManager = module.decryptManager();
	const ComPtr<IJWeChatDBViewManager> firstViewManager = module.viewManager();
	const ComPtr<IJViewPresenter> firstPresenter = module.viewPresenter();
	ASSERT_TRUE(module.load());
	EXPECT_EQ(firstDecryptManager.Get(), module.decryptManager().Get());
	EXPECT_EQ(firstViewManager.Get(), module.viewManager().Get());
	EXPECT_EQ(firstPresenter.Get(), module.viewPresenter().Get());
}

TEST(JCoreModuleTest, SeparateModulesOwnIndependentServices)
{
	JCoreModule first(CoreModulePath());
	JCoreModule second(CoreModulePath());
	ASSERT_TRUE(first.load());
	ASSERT_TRUE(second.load());
	const ComPtr<IJWeChatDBDecryptManager> firstDecryptManager = first.decryptManager();
	const ComPtr<IJWeChatDBDecryptManager> secondDecryptManager = second.decryptManager();
	const ComPtr<IJWeChatDBViewManager> firstViewManager = first.viewManager();
	const ComPtr<IJWeChatDBViewManager> secondViewManager = second.viewManager();
	const ComPtr<IJViewPresenter> firstPresenter = first.viewPresenter();
	const ComPtr<IJViewPresenter> secondPresenter = second.viewPresenter();
	EXPECT_NE(firstDecryptManager.Get(), nullptr);
	EXPECT_NE(secondDecryptManager.Get(), nullptr);
	EXPECT_NE(firstDecryptManager.Get(), secondDecryptManager.Get());
	EXPECT_NE(firstViewManager.Get(), secondViewManager.Get());
	EXPECT_NE(firstPresenter.Get(), secondPresenter.Get());
}

TEST(JCoreModuleTest, MissingLibraryReportsLoadError)
{
	const QString missingPath = QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(QStringLiteral("wmd-missing-msgcore-module.dll"));
	ASSERT_FALSE(QFileInfo::exists(missingPath));
	JCoreModule module(missingPath);
	EXPECT_FALSE(module.load());
	EXPECT_FALSE(module.isLoaded());
	EXPECT_FALSE(module.errorString().isEmpty());
	EXPECT_TRUE(module.version().isEmpty());
	EXPECT_EQ(module.decryptManager().Get(), nullptr);
	EXPECT_EQ(module.viewManager().Get(), nullptr);
	EXPECT_EQ(module.viewPresenter().Get(), nullptr);
}

TEST(JCoreModuleTest, NonLibraryPathReportsLoadError)
{
	JCoreModule module(QCoreApplication::applicationFilePath());
	EXPECT_FALSE(module.load());
	EXPECT_FALSE(module.isLoaded());
	EXPECT_FALSE(module.errorString().isEmpty());
}

int main(int argc, char **argv)
{
	QCoreApplication application(argc, argv);
	testing::InitGoogleTest(&argc, argv);
	return RUN_ALL_TESTS();
}
