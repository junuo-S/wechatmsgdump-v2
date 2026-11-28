#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "decrypt/hook/capturemonitor.h"

TEST(CaptureSettingsTest, LoadsValues)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-capturesettings-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	QFile file(directory.filePath(QStringLiteral("capture.json")));
	ASSERT_TRUE(file.open(QIODevice::WriteOnly));
	file.write(QByteArrayLiteral("{\"minMatched\": 12, \"settleMs\": 5000}"));
	file.close();
	const JCaptureSettings settings = JCaptureSettings::load(file.fileName());
	EXPECT_EQ(settings.minMatched, 12);
	EXPECT_EQ(settings.settleMs, 5000);
}

TEST(CaptureSettingsTest, UsesDefaultsWhenFileIsMissing)
{
	const JCaptureSettings settings = JCaptureSettings::load(QStringLiteral(":/configs/does-not-exist.json"));
	EXPECT_EQ(settings.minMatched, 37);
	EXPECT_EQ(settings.settleMs, 3000);
}

TEST(CaptureSettingsTest, ClampsValues)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-capturesettings-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	QFile file(directory.filePath(QStringLiteral("capture.json")));
	ASSERT_TRUE(file.open(QIODevice::WriteOnly));
	file.write(QByteArrayLiteral("{\"minMatched\": 0, \"settleMs\": -1}"));
	file.close();
	const JCaptureSettings settings = JCaptureSettings::load(file.fileName());
	EXPECT_EQ(settings.minMatched, 1);
	EXPECT_EQ(settings.settleMs, 0);
}

TEST(CaptureSettleTest, WaitsForSettleAfterMinimumReached)
{
	JCaptureSettle settle(1, 3000);
	EXPECT_FALSE(settle.observe(0, 45, 0));
	EXPECT_FALSE(settle.observe(1, 45, 1000));
	EXPECT_FALSE(settle.observe(1, 45, 3999));
	EXPECT_TRUE(settle.observe(1, 45, 4000));
}

TEST(CaptureSettleTest, MinimumMatchCountBlocksEarlyCompletion)
{
	JCaptureSettle settle(37, 2000);
	EXPECT_FALSE(settle.observe(36, 45, 1000));
	EXPECT_FALSE(settle.observe(37, 45, 2000));
	EXPECT_FALSE(settle.observe(37, 45, 3999));
	EXPECT_TRUE(settle.observe(37, 45, 4000));
}

TEST(CaptureSettleTest, NewMatchRestartsSettleWindow)
{
	JCaptureSettle settle(1, 3000);
	EXPECT_FALSE(settle.observe(1, 45, 0));
	EXPECT_FALSE(settle.observe(37, 45, 2000));
	EXPECT_FALSE(settle.observe(37, 45, 4999));
	EXPECT_TRUE(settle.observe(37, 45, 5000));
}

TEST(CaptureSettleTest, ZeroSettleCompletesImmediately)
{
	JCaptureSettle settle(1, 0);
	EXPECT_TRUE(settle.observe(1, 45, 1000));
}

TEST(CaptureSettleTest, SmallAccountsDoNotWaitForTheDefaultMinimum)
{
	JCaptureSettle settle(37, 2000);
	EXPECT_FALSE(settle.observe(3, 8, 1000));
	EXPECT_FALSE(settle.observe(8, 8, 2000));
	EXPECT_TRUE(settle.observe(8, 8, 4000));
}
