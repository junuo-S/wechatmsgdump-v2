#include <gtest/gtest.h>

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include "decrypt/hook/captureconfig.h"

TEST(CaptureConfigTest, LoadsValues)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-captureconfig-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	QFile file(directory.filePath(QStringLiteral("capture.json")));
	ASSERT_TRUE(file.open(QIODevice::WriteOnly));
	file.write(QByteArrayLiteral("{\"minMatched\": 12, \"settleMs\": 5000}"));
	file.close();
	const JCaptureConfig config = JCaptureConfig::load(file.fileName());
	EXPECT_EQ(config.minMatched, 12);
	EXPECT_EQ(config.settleMs, 5000);
}

TEST(CaptureConfigTest, UsesDefaultsWhenFileIsMissing)
{
	const JCaptureConfig config = JCaptureConfig::load(QStringLiteral(":/configs/does-not-exist.json"));
	EXPECT_EQ(config.minMatched, 37);
	EXPECT_EQ(config.settleMs, 3000);
}

TEST(CaptureConfigTest, ClampsValues)
{
	QTemporaryDir directory(QDir::currentPath() + QStringLiteral("/msgcore-captureconfig-XXXXXX"));
	ASSERT_TRUE(directory.isValid());
	QFile file(directory.filePath(QStringLiteral("capture.json")));
	ASSERT_TRUE(file.open(QIODevice::WriteOnly));
	file.write(QByteArrayLiteral("{\"minMatched\": 0, \"settleMs\": -1}"));
	file.close();
	const JCaptureConfig config = JCaptureConfig::load(file.fileName());
	EXPECT_EQ(config.minMatched, 1);
	EXPECT_EQ(config.settleMs, 0);
}
