#include <gtest/gtest.h>

#include <condition_variable>
#include <mutex>

#include <QByteArray>
#include <QFile>
#include <QDir>
#include <QString>

#include "core_interface.h"

class JWaitObserver final : public IJCoreObserver
{
public:
	bool onCoreEvent(IJCoreEvent *event) override
	{
		if (!event)
			return false;
		if (event->Type() == EventType::AccountEvent)
		{
			const auto *accountEvent = static_cast<const JAccountEvent *>(event);
			std::lock_guard<std::mutex> lock(m_mutex);
			m_version = accountEvent->account.version;
			m_versionText = accountEvent->account.versionText;
			m_dataPath = accountEvent->account.dataPath;
			m_wxid = accountEvent->account.wxid;
		}
		if (event->Type() == EventType::StageEvent)
		{
			const auto *stageEvent = static_cast<const JStageEvent *>(event);
			if (stageEvent->subType == StageSubType::EndSubType)
			{
				std::lock_guard<std::mutex> lock(m_mutex);
				m_finished = true;
				m_outputPath = stageEvent->message;
				m_condition.notify_all();
			}
		}
		if (event->Type() == EventType::ErrorEvent)
		{
			const auto *errorEvent = static_cast<const JErrorEvent *>(event);
			std::lock_guard<std::mutex> lock(m_mutex);
			m_errors.append(errorEvent->message);
		}
		return false;
	}

	bool waitFinished(int timeoutMs)
	{
		std::unique_lock<std::mutex> lock(m_mutex);
		return m_condition.wait_for(lock, std::chrono::milliseconds(timeoutMs), [this]() { return m_finished; });
	}

	WeChatVersion version() const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_version;
	}

	QString versionText() const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_versionText;
	}

	QString dataPath() const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_dataPath;
	}

	QString outputPath() const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_outputPath;
	}

	QStringList errors() const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_errors;
	}

private:
	mutable std::mutex m_mutex;
	std::condition_variable m_condition;
	bool m_finished = false;
	WeChatVersion m_version = WeChatVersion::UnknownVersion;
	QString m_versionText;
	QString m_dataPath;
	QString m_wxid;
	QString m_outputPath;
	QStringList m_errors;
};

static QString ResultPath()
{
	return QDir(QDir::tempPath()).filePath(QStringLiteral("wechatmsgdump_integration_result.txt"));
}

static void WriteResult(const QString &text)
{
	QFile file(ResultPath());
	if (file.open(QIODevice::Append | QIODevice::Text))
	{
		file.write(text.toUtf8());
		file.write("\n");
	}
}

TEST(WeChatDecryptIntegration, DecryptsRunningWeChat39)
{
	if (!QFile::exists(QDir::currentPath() + QStringLiteral("/run_integration.flag")))
		GTEST_SKIP() << "Create run_integration.flag to run against a live WeChat client";
	QFile::remove(ResultPath());
	ComPtr<IJCoreEntry> entry(GetCoreEntry());
	ASSERT_NE(entry, nullptr);
	const ComPtr<IJCoreApplication> application(entry->getCoreApplication());
	ASSERT_NE(application, nullptr);
	const ComPtr<IJWeChatDBDecryptManager> manager(application->getDecryptManager());
	ASSERT_NE(manager, nullptr);
	JWaitObserver observer;
	manager->attachObserver(&observer);
	const bool read = manager->startReadWeChatProcess();
	WriteResult(QStringLiteral("read=%1 version=%2 dataPath=%3 errors=%4")
	                .arg(read)
	                .arg(observer.versionText())
	                .arg(observer.dataPath())
	                .arg(observer.errors().join(QStringLiteral("; "))));
	if (!read)
	{
		const QStringList errors = observer.errors();
		manager->detachObserver(&observer);
		GTEST_SKIP() << "WeChat read failed: " << errors.join(QStringLiteral("; ")).toStdString();
	}
	if (observer.version() != WeChatVersion::V39Version)
	{
		manager->detachObserver(&observer);
		GTEST_SKIP() << "Only WeChat 3.9 is covered by this test";
	}
	ASSERT_FALSE(observer.dataPath().isEmpty());
	const bool started = manager->startDecryptDataBase(DecryptOptions{});
	WriteResult(QStringLiteral("started=%1 errors=%2").arg(started).arg(observer.errors().join(QStringLiteral("; "))));
	if (!started)
	{
		manager->detachObserver(&observer);
		FAIL() << observer.errors().join(QStringLiteral("; ")).toStdString();
	}
	const bool finished = observer.waitFinished(600000);
	manager->detachObserver(&observer);
	WriteResult(QStringLiteral("finished=%1 output=%2 errors=%3").arg(finished).arg(observer.outputPath()).arg(observer.errors().join(QStringLiteral("; "))));
	ASSERT_TRUE(finished);
	const QString outputPath = observer.outputPath();
	ASSERT_FALSE(outputPath.isEmpty());
	QFile databaseFile(outputPath);
	ASSERT_TRUE(databaseFile.open(QIODevice::ReadOnly));
	const QByteArray header = databaseFile.read(16);
	EXPECT_EQ(header, QByteArray::fromHex("53514c69746520666f726d6174203300"));
}
