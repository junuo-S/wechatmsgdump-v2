#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <utility>

#include "decrypt/processreader/processreaderfactory.h"
#include "decrypt/processreader/wechatprocessreaderv3.h"
#include <windows.h>
#include <tlhelp32.h>

#include <QStringList>

#include "decrypt/processreader/wechatprocessreaderv4.h"

class JTestProcessReaderV4 final : public JWeChatProcessReaderV4
{
public:
	static JTestProcessReaderV4 Make(std::uint32_t pid, QString executable, QString fileVersion, QStringList openFiles)
	{
		ProcessCapture capture;
		capture.pid = pid;
		capture.executable = std::move(executable);
		capture.fileVersion = std::move(fileVersion);
		capture.openFiles = std::move(openFiles);
		return JTestProcessReaderV4(std::move(capture));
	}

protected:
	std::optional<ProcessCapture> capture() const override
	{
		return m_capture;
	}

private:
	explicit JTestProcessReaderV4(ProcessCapture capture)
	    : m_capture(std::move(capture))
	{
	}

	ProcessCapture m_capture;
};

class JTestProcessReaderV3 final : public JWeChatProcessReaderV3
{
public:
	static JTestProcessReaderV3 Make(std::uint32_t pid, QString executable, QString fileVersion, QStringList openFiles)
	{
		ProcessCapture capture;
		capture.pid = pid;
		capture.executable = std::move(executable);
		capture.fileVersion = std::move(fileVersion);
		capture.openFiles = std::move(openFiles);
		return JTestProcessReaderV3(std::move(capture));
	}

protected:
	std::optional<ProcessCapture> capture() const override
	{
		return m_capture;
	}

private:
	explicit JTestProcessReaderV3(ProcessCapture capture)
	    : m_capture(std::move(capture))
	{
	}

	ProcessCapture m_capture;
};

TEST(WeChatProcessReaderFactoryTest, RegistersVersionReaders)
{
	EXPECT_NE(JWeChatProcessReaderFactory::createInstance(WeChatVersion::V39Version), nullptr);
	EXPECT_NE(JWeChatProcessReaderFactory::createInstance(WeChatVersion::V41Version), nullptr);
	EXPECT_NE(JWeChatProcessReaderFactory::createInstance(WeChatVersion::V42Version), nullptr);
	EXPECT_EQ(JWeChatProcessReaderFactory::createInstance(WeChatVersion::UnknownVersion), nullptr);
}

TEST(WeChatProcessReaderTest, ReadsVersion4Environment)
{
	const JTestProcessReaderV4 reader = JTestProcessReaderV4::Make(42, QStringLiteral("C:\\Tencent\\Weixin\\4.2.0.9\\Weixin.exe"), QString(),
	                                                               {QStringLiteral("C:\\xwechat_files\\wxid_abc123_1a2b\\db_storage\\message\\message_0.db")});
	const std::optional<WeChatProcessInfo> info = reader.read();
	ASSERT_TRUE(info.has_value());
	EXPECT_EQ(info->version, WeChatVersion::V42Version);
	EXPECT_EQ(info->versionText, QStringLiteral("4.2.0.9"));
	EXPECT_EQ(info->installPath, QStringLiteral("C:\\Tencent\\Weixin"));
	EXPECT_EQ(info->dataPath, QStringLiteral("C:\\xwechat_files\\wxid_abc123_1a2b"));
	EXPECT_EQ(info->wxid, QStringLiteral("wxid_abc123"));
}

TEST(WeChatProcessReaderTest, ReadsVersion3Environment)
{
	const JTestProcessReaderV3 reader = JTestProcessReaderV3::Make(7, QStringLiteral("C:\\Tencent\\WeChat\\WeChat.exe"), QStringLiteral("3.9.12.45"),
	                                                               {QStringLiteral("C:\\Users\\user\\Documents\\WeChat Files\\wxid_xyz\\Msg\\Multi\\MSG0.db")});
	const std::optional<WeChatProcessInfo> info = reader.read();
	ASSERT_TRUE(info.has_value());
	EXPECT_EQ(info->version, WeChatVersion::V39Version);
	EXPECT_EQ(info->versionText, QStringLiteral("3.9.12.45"));
	EXPECT_EQ(info->installPath, QStringLiteral("C:\\Tencent\\WeChat"));
	EXPECT_EQ(info->dataPath, QStringLiteral("C:\\Users\\user\\Documents\\WeChat Files\\wxid_xyz"));
	EXPECT_EQ(info->wxid, QStringLiteral("wxid_xyz"));
}
