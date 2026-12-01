#include "junuolog/junuolog.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>

#include <gtest/gtest.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <regex>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
#	include <windows.h>
#else
#	include <unistd.h>
#endif

namespace
{

constexpr const char *gs_header = "Time\tLevel\tTid\tFile\tFunction\tModule\tData";

struct JRecord
{
	std::string time;
	std::string level;
	std::string tid;
	std::string file;
	std::string function;
	std::string module;
	std::string data;
};

std::string ReadAll(const QString &path)
{
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly))
		return {};
	const QByteArray data = file.readAll();
	return std::string(data.constData(), static_cast<std::size_t>(data.size()));
}

std::vector<std::string> SplitLines(const std::string &text)
{
	std::vector<std::string> lines;
	std::size_t start = 0;
	while (start < text.size())
	{
		const std::size_t end = text.find("\r\n", start);
		if (end == std::string::npos)
		{
			lines.push_back(text.substr(start));
			break;
		}
		lines.push_back(text.substr(start, end - start));
		start = end + 2;
	}
	return lines;
}

std::vector<JRecord> ReadRecords(const QString &path)
{
	const std::vector<std::string> lines = SplitLines(ReadAll(path));
	std::vector<JRecord> records;
	for (std::size_t index = 1; index < lines.size(); ++index)
	{
		const std::string &line = lines.at(index);
		std::vector<std::string> fields;
		std::size_t start = 0;
		while (true)
		{
			const std::size_t tab = line.find('\t', start);
			if (tab == std::string::npos)
			{
				fields.push_back(line.substr(start));
				break;
			}
			fields.push_back(line.substr(start, tab - start));
			start = tab + 1;
		}
		if (fields.size() != 7u)
		{
			ADD_FAILURE() << "unexpected column count in line: " << line;
			continue;
		}
		records.push_back(JRecord{fields.at(0),
		                          fields.at(1),
		                          fields.at(2),
		                          fields.at(3),
		                          fields.at(4),
		                          fields.at(5),
		                          fields.at(6)});
	}
	return records;
}

unsigned long ProcessId()
{
#if defined(_WIN32)
	return static_cast<unsigned long>(::GetCurrentProcessId());
#else
	return static_cast<unsigned long>(::getpid());
#endif
}

QString UniqueDirectoryName()
{
	static std::atomic<std::uint64_t> seed{0};
	return QStringLiteral("junuolog_test_%1_%2").arg(ProcessId()).arg(seed.fetch_add(1));
}

class JunuologTest : public ::testing::Test
{
protected:
	QString m_directory;

	void SetUp() override
	{
		m_directory = QDir::current().absoluteFilePath(UniqueDirectoryName());
		QDir(m_directory).removeRecursively();
		ASSERT_TRUE(QDir().mkpath(m_directory));
	}

	void TearDown() override
	{
		junuolog::Shutdown();
		QDir(m_directory).removeRecursively();
	}

	bool InitLogger(junuolog::Level level)
	{
		junuolog::JOptions options;
		options.directory = m_directory;
		options.processName = QStringLiteral("junuolog_tests");
		options.level = level;
		QString error;
		const bool initialized = junuolog::Init(options, &error);
		EXPECT_TRUE(initialized) << error.toStdString();
		return initialized;
	}

	bool InitLogger()
	{
		return InitLogger(junuolog::Level::Trace);
	}
};

TEST_F(JunuologTest, CreatesFileWithExpectedNameAndHeader)
{
	ASSERT_TRUE(InitLogger());
	EXPECT_TRUE(junuolog::IsInitialized());
	const QString path = junuolog::CurrentFile();
	const QString fileName = junuolog::CurrentFileName();
	ASSERT_FALSE(path.isEmpty());
	ASSERT_FALSE(fileName.isEmpty());
	EXPECT_TRUE(QFileInfo::exists(path));

	const std::string name = fileName.toStdString();
	EXPECT_TRUE(std::regex_match(name, std::regex("^[0-9]{12}_junuolog_tests_[0-9]+(_[0-9]+)?\\.txt$"))) << name;
	EXPECT_NE(name.find("_" + std::to_string(ProcessId())), std::string::npos) << name;

	const std::vector<std::string> lines = SplitLines(ReadAll(path));
	ASSERT_FALSE(lines.empty());
	EXPECT_EQ(lines.front(), gs_header);
}

TEST_F(JunuologTest, WritesSevenColumnsForEveryLevel)
{
	ASSERT_TRUE(InitLogger(junuolog::Level::Trace));
	JUNUOLOG_MODULE("unit.test");
	JUNUOLOG_INFO("info message");
	JUNUOLOG_WARN("warning message");
	JUNUOLOG_ERROR("error message");
	JUNUOLOG_CRITICAL("critical message");
	JUNUOLOG_DEBUG("debug message");
	const QString path = junuolog::CurrentFile();
	junuolog::Shutdown();

	const std::vector<JRecord> records = ReadRecords(path);
	ASSERT_EQ(records.size(), 5u);
	EXPECT_EQ(records.at(0).level, "Info");
	EXPECT_EQ(records.at(1).level, "Warning");
	EXPECT_EQ(records.at(2).level, "Error");
	EXPECT_EQ(records.at(3).level, "Critical");
	EXPECT_EQ(records.at(4).level, "Debug");
	const std::regex timePattern("^[0-9]{4}-[0-9]{2}-[0-9]{2} [0-9]{2}:[0-9]{2}:[0-9]{2}\\.[0-9]{3}$");
	for (const JRecord &record : records)
	{
		EXPECT_TRUE(std::regex_match(record.time, timePattern)) << record.time;
		EXPECT_FALSE(record.tid.empty());
		EXPECT_EQ(record.file, "test_junuolog.cpp");
		EXPECT_EQ(record.module, "unit.test");
		EXPECT_EQ(record.function.rfind("TestBody", 0), 0) << record.function;
		EXPECT_NE(record.function.find('|'), std::string::npos) << record.function;
	}
	EXPECT_EQ(records.at(0).data, "info message");
	EXPECT_EQ(records.at(3).data, "critical message");
}

TEST_F(JunuologTest, FiltersByConfiguredAndRuntimeLevel)
{
	ASSERT_TRUE(InitLogger(junuolog::Level::Info));
	JUNUOLOG_MODULE("filter");
	JUNUOLOG_DEBUG("hidden debug");
	JUNUOLOG_INFO("visible info");
	junuolog::SetLevel(junuolog::Level::Warning);
	JUNUOLOG_INFO("hidden info");
	JUNUOLOG_WARN("visible warning");
	junuolog::SetLevel(junuolog::Level::Debug);
	JUNUOLOG_DEBUG("visible debug");
	const QString path = junuolog::CurrentFile();
	junuolog::Shutdown();

	const std::vector<JRecord> records = ReadRecords(path);
	ASSERT_EQ(records.size(), 3u);
	EXPECT_EQ(records.at(0).data, "visible info");
	EXPECT_EQ(records.at(1).data, "visible warning");
	EXPECT_EQ(records.at(2).data, "visible debug");
}

TEST_F(JunuologTest, KeepsModulesAndSessionsSeparate)
{
	ASSERT_TRUE(InitLogger());
	const QString first = junuolog::CurrentFile();
	JUNUOLOG_MODULE("module.first");
	JUNUOLOG_INFO("first session");
	junuolog::Shutdown();

	ASSERT_TRUE(InitLogger());
	const QString second = junuolog::CurrentFile();
	JUNUOLOG_INFO_M("module.second", "second session");
	junuolog::Shutdown();

	ASSERT_NE(first, second);
	const std::vector<JRecord> firstRecords = ReadRecords(first);
	const std::vector<JRecord> secondRecords = ReadRecords(second);
	ASSERT_EQ(firstRecords.size(), 1u);
	ASSERT_EQ(secondRecords.size(), 1u);
	EXPECT_EQ(firstRecords.at(0).module, "module.first");
	EXPECT_EQ(secondRecords.at(0).module, "module.second");
	EXPECT_EQ(secondRecords.at(0).data, "second session");
}

TEST_F(JunuologTest, FormatsArgumentsAndUnicode)
{
	ASSERT_TRUE(InitLogger());
	JUNUOLOG_MODULE("format");
	JUNUOLOG_INFO("value={} text={} tail={}", 42, "中文", "{}");
	JUNUOLOG_INFO("qstring={} inner={}", QStringLiteral("中文值"), QStringLiteral("路径"));
	const QString path = junuolog::CurrentFile();
	junuolog::Shutdown();

	const std::vector<JRecord> records = ReadRecords(path);
	ASSERT_EQ(records.size(), 2u);
	EXPECT_EQ(records.at(0).data, "value=42 text=中文 tail={}");
	EXPECT_EQ(records.at(1).data, "qstring=中文值 inner=路径");
}

TEST_F(JunuologTest, RecordsConcurrentThreadIds)
{
	ASSERT_TRUE(InitLogger());
	JUNUOLOG_MODULE("threads");
	std::mutex mutex;
	std::condition_variable condition;
	int ready = 0;
	auto worker = [&](int index)
	{
		{
			std::unique_lock<std::mutex> lock(mutex);
			++ready;
			condition.notify_all();
			condition.wait(lock, [&ready]() { return ready >= 2; });
		}
		JUNUOLOG_INFO("thread message {}", index);
	};
	std::thread first(worker, 1);
	std::thread second(worker, 2);
	first.join();
	second.join();
	const QString path = junuolog::CurrentFile();
	junuolog::Shutdown();

	const std::vector<JRecord> records = ReadRecords(path);
	ASSERT_EQ(records.size(), 2u);
	EXPECT_NE(records.at(0).tid, records.at(1).tid);
}

TEST_F(JunuologTest, IgnoresWritesBeforeInitAndAfterShutdown)
{
	EXPECT_FALSE(junuolog::IsInitialized());
	junuolog::Write(junuolog::Level::Info, "early", __FILE__, __func__, __LINE__, "ignored");
	junuolog::Write(junuolog::Level::Info, "early", __FILE__, __func__, __LINE__, QStringLiteral("ignored"));
	junuolog::Shutdown();
	junuolog::Shutdown();
	EXPECT_FALSE(junuolog::IsInitialized());
}

TEST_F(JunuologTest, RejectsEmptyDirectory)
{
	junuolog::JOptions options;
	options.processName = QStringLiteral("junuolog_tests");
	QString error;
	EXPECT_FALSE(junuolog::Init(options, &error));
	EXPECT_FALSE(error.isEmpty());
}

TEST_F(JunuologTest, ParsesLevelNames)
{
	junuolog::Level level = junuolog::Level::Info;
	EXPECT_TRUE(junuolog::ParseLevel("TRACE", &level));
	EXPECT_EQ(level, junuolog::Level::Trace);
	EXPECT_TRUE(junuolog::ParseLevel("debug", &level));
	EXPECT_EQ(level, junuolog::Level::Debug);
	EXPECT_TRUE(junuolog::ParseLevel(QStringLiteral("Info"), &level));
	EXPECT_EQ(level, junuolog::Level::Info);
	EXPECT_TRUE(junuolog::ParseLevel("warn", &level));
	EXPECT_EQ(level, junuolog::Level::Warning);
	EXPECT_TRUE(junuolog::ParseLevel(QStringLiteral("warning"), &level));
	EXPECT_EQ(level, junuolog::Level::Warning);
	EXPECT_TRUE(junuolog::ParseLevel("error", &level));
	EXPECT_EQ(level, junuolog::Level::Error);
	EXPECT_TRUE(junuolog::ParseLevel("critical", &level));
	EXPECT_EQ(level, junuolog::Level::Critical);
	EXPECT_TRUE(junuolog::ParseLevel("off", &level));
	EXPECT_EQ(level, junuolog::Level::Off);

	level = junuolog::Level::Info;
	EXPECT_FALSE(junuolog::ParseLevel("verbose", &level));
	EXPECT_FALSE(junuolog::ParseLevel("", &level));
	EXPECT_EQ(level, junuolog::Level::Info);

	EXPECT_STREQ(junuolog::LevelName(junuolog::Level::Warning), "Warning");
	EXPECT_STREQ(junuolog::LevelName(junuolog::Level::Critical), "Critical");
}

}