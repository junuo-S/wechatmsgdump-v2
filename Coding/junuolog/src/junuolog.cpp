#include "junuolog/junuolog.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <spdlog/pattern_formatter.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/spdlog.h>

#include <atomic>
#include <cctype>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>

#if defined(_WIN32)
#	include <windows.h>
#elif defined(__APPLE__)
#	include <mach-o/dyld.h>

#	include <cstdint>
#	include <vector>
#else
#	include <unistd.h>
#endif

namespace junuolog
{
namespace
{

constexpr const char *gs_pattern = "%Y-%m-%d %H:%M:%S.%e\t%L\t%t\t%s\t%!|%#\t%n\t%v";
constexpr const char *gs_header = "Time\tLevel\tTid\tFile\tFunction\tModule\tData\r\n";
constexpr const char *gs_defaultModule = "junuolog";

Level FromSpdlogLevel(spdlog::level::level_enum level)
{
	switch (level)
	{
	case spdlog::level::trace:
		return Level::Trace;
	case spdlog::level::debug:
		return Level::Debug;
	case spdlog::level::info:
		return Level::Info;
	case spdlog::level::warn:
		return Level::Warning;
	case spdlog::level::err:
		return Level::Error;
	case spdlog::level::critical:
		return Level::Critical;
	default:
		return Level::Off;
	}
}

spdlog::level::level_enum ToSpdlogLevel(Level level)
{
	switch (level)
	{
	case Level::Trace:
		return spdlog::level::trace;
	case Level::Debug:
		return spdlog::level::debug;
	case Level::Info:
		return spdlog::level::info;
	case Level::Warning:
		return spdlog::level::warn;
	case Level::Error:
		return spdlog::level::err;
	case Level::Critical:
		return spdlog::level::critical;
	default:
		return spdlog::level::off;
	}
}

class JCapitalLevelFormatter final : public spdlog::custom_flag_formatter
{
public:
	void format(const spdlog::details::log_msg &msg, const std::tm &, spdlog::memory_buf_t &dest) override
	{
		const char *name = LevelName(FromSpdlogLevel(msg.level));
		dest.append(name, name + std::strlen(name));
	}

	std::unique_ptr<spdlog::custom_flag_formatter> clone() const override
	{
		return std::make_unique<JCapitalLevelFormatter>();
	}
};

QString ExecutablePath()
{
	if (QCoreApplication::instance() != nullptr)
	{
		const QString path = QCoreApplication::applicationFilePath();
		if (!path.isEmpty())
			return path;
	}
#if defined(_WIN32)
	wchar_t buffer[MAX_PATH]{};
	const DWORD length = ::GetModuleFileNameW(nullptr, buffer, MAX_PATH);
	if (length > 0 && length < MAX_PATH)
		return QString::fromWCharArray(buffer, static_cast<int>(length));
#elif defined(__APPLE__)
	uint32_t size = 0;
	_NSGetExecutablePath(nullptr, &size);
	if (size > 0)
	{
		std::vector<char> buffer(size, '\0');
		if (_NSGetExecutablePath(buffer.data(), &size) == 0)
			return QString::fromLocal8Bit(buffer.data());
	}
#elif defined(__linux__)
	char buffer[4096]{};
	const ssize_t length = ::readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
	if (length > 0)
		return QString::fromLocal8Bit(buffer, static_cast<int>(length));
#endif
	return {};
}

QString ProcessStem(const QString &configured)
{
	if (!configured.isEmpty())
		return configured;

	const QString path = ExecutablePath();
	if (path.isEmpty())
		return QStringLiteral("process");

	const QString stem = QFileInfo(path).completeBaseName();
	return stem.isEmpty() ? QStringLiteral("process") : stem;
}

unsigned long CurrentProcessId()
{
	return static_cast<unsigned long>(QCoreApplication::applicationPid());
}

QString SanitizeFileName(QString value)
{
	for (QChar &character : value)
	{
		if (character.unicode() < 0x20 || QStringLiteral("<>:\"/\\|?*").contains(character))
			character = QLatin1Char('_');
	}
	while (!value.isEmpty() && (value.endsWith(QLatin1Char('.')) || value.endsWith(QLatin1Char(' '))))
		value.chop(1);
	if (value.isEmpty())
		value = QStringLiteral("process");
	return value;
}

QString TimestampForFileName()
{
	return QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMddHHmm"));
}

Level NormalizeLevel(Level level)
{
	const int value = static_cast<int>(level);
	if (value < static_cast<int>(Level::Trace) || value > static_cast<int>(Level::Off))
		return Level::Info;
	return level;
}

bool ReportError(QString *error, const QString &message)
{
	if (error != nullptr)
		*error = message;
	return false;
}

QString CreateLogFile(const QString &directory, const QString &stem, QString *error)
{
	const QString baseName = TimestampForFileName() + QLatin1Char('_') + stem + QLatin1Char('_')
	                         + QString::number(CurrentProcessId());
	QString filePath = directory + QLatin1Char('/') + baseName + QStringLiteral(".txt");
	for (int index = 1; QFileInfo::exists(filePath); ++index)
	{
		filePath = directory + QLatin1Char('/') + baseName + QLatin1Char('_') + QString::number(index)
		           + QStringLiteral(".txt");
	}

	QFile header(filePath);
	if (!header.open(QIODevice::WriteOnly | QIODevice::Truncate))
	{
		ReportError(error, QStringLiteral("cannot create the log file: %1").arg(QDir::toNativeSeparators(filePath)));
		return {};
	}
	header.write(gs_header, static_cast<qint64>(std::strlen(gs_header)));
	header.flush();
	const bool written = header.error() == QFileDevice::NoError;
	header.close();
	if (!written)
	{
		QFile::remove(filePath);
		ReportError(error, QStringLiteral("cannot write the log header: %1").arg(QDir::toNativeSeparators(filePath)));
		return {};
	}
	return filePath;
}

std::shared_ptr<spdlog::sinks::basic_file_sink_mt> CreateSink(const QString &filePath, QString *error)
{
	try
	{
		auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(QFile::encodeName(filePath).toStdString(), false);
		auto formatter = std::make_unique<spdlog::pattern_formatter>();
		formatter->add_flag<JCapitalLevelFormatter>('L').set_pattern(gs_pattern);
		sink->set_formatter(std::move(formatter));
		return sink;
	}
	catch (const std::exception &exception)
	{
		QFile::remove(filePath);
		ReportError(error, QStringLiteral("cannot open the log file: %1").arg(QString::fromUtf8(exception.what())));
		return {};
	}
}

struct JState
{
	std::mutex mutex;
	std::shared_ptr<spdlog::sinks::basic_file_sink_mt> sink;
	std::unordered_map<std::string, std::shared_ptr<spdlog::logger>> loggers;
	QString filePath;
	QString fileName;
	std::atomic<int> level{static_cast<int>(Level::Off)};
	std::atomic<bool> initialized{false};
};

JState &GetState()
{
	static JState state;
	return state;
}

}

bool Init(const JOptions &options, QString *error)
{
	Shutdown();

	if (options.directory.trimmed().isEmpty())
		return ReportError(error, QStringLiteral("log directory is empty"));

	QDir directory(options.directory);
	if (!directory.exists() && !directory.mkpath(QStringLiteral(".")))
	{
		return ReportError(
		    error,
		    QStringLiteral("cannot create the log directory: %1").arg(QDir::toNativeSeparators(options.directory)));
	}

	const QString filePath = CreateLogFile(directory.absolutePath(),
	                                       SanitizeFileName(ProcessStem(options.processName)),
	                                       error);
	if (filePath.isEmpty())
		return false;

	std::shared_ptr<spdlog::sinks::basic_file_sink_mt> sink = CreateSink(filePath, error);
	if (!sink)
		return false;

	JState &state = GetState();
	std::lock_guard<std::mutex> lock(state.mutex);
	state.sink = std::move(sink);
	state.filePath = filePath;
	state.fileName = QFileInfo(filePath).fileName();
	state.level.store(static_cast<int>(NormalizeLevel(options.level)), std::memory_order_relaxed);
	state.initialized.store(true, std::memory_order_release);
	return true;
}

void Shutdown()
{
	JState &state = GetState();
	std::unordered_map<std::string, std::shared_ptr<spdlog::logger>> loggers;
	std::shared_ptr<spdlog::sinks::basic_file_sink_mt> sink;
	{
		std::lock_guard<std::mutex> lock(state.mutex);
		if (!state.initialized.exchange(false, std::memory_order_acq_rel))
			return;
		loggers.swap(state.loggers);
		sink = std::move(state.sink);
		state.filePath.clear();
		state.fileName.clear();
		state.level.store(static_cast<int>(Level::Off), std::memory_order_relaxed);
	}
	for (auto &entry : loggers)
	{
		try
		{
			entry.second->flush();
		}
		catch (...)
		{
		}
	}
	loggers.clear();
	sink.reset();
}

bool IsInitialized()
{
	return GetState().initialized.load(std::memory_order_acquire);
}

bool IsLevelEnabled(Level level)
{
	if (level == Level::Off)
		return false;
	JState &state = GetState();
	if (!state.initialized.load(std::memory_order_acquire))
		return false;
	return static_cast<int>(level) >= state.level.load(std::memory_order_relaxed);
}

void SetLevel(Level level)
{
	const int value = static_cast<int>(level);
	if (value < static_cast<int>(Level::Trace) || value > static_cast<int>(Level::Off))
		return;
	GetState().level.store(value, std::memory_order_relaxed);
}

Level GetLevel()
{
	const int value = GetState().level.load(std::memory_order_relaxed);
	if (value < static_cast<int>(Level::Trace) || value > static_cast<int>(Level::Off))
		return Level::Off;
	return static_cast<Level>(value);
}

bool ParseLevel(std::string_view text, Level *level)
{
	std::string value(text);
	for (char &character : value)
		character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));

	Level parsed = Level::Info;
	if (value == "trace")
		parsed = Level::Trace;
	else if (value == "debug")
		parsed = Level::Debug;
	else if (value == "info")
		parsed = Level::Info;
	else if (value == "warning" || value == "warn")
		parsed = Level::Warning;
	else if (value == "error")
		parsed = Level::Error;
	else if (value == "critical")
		parsed = Level::Critical;
	else if (value == "off")
		parsed = Level::Off;
	else
		return false;
	if (level != nullptr)
		*level = parsed;
	return true;
}

bool ParseLevel(const char *text, Level *level)
{
	if (text == nullptr)
		return false;
	return ParseLevel(std::string_view(text), level);
}

bool ParseLevel(const QString &text, Level *level)
{
	const QByteArray utf8 = text.toUtf8();
	return ParseLevel(std::string_view(utf8.constData(), static_cast<std::size_t>(utf8.size())), level);
}

const char *LevelName(Level level)
{
	switch (level)
	{
	case Level::Trace:
		return "Trace";
	case Level::Debug:
		return "Debug";
	case Level::Info:
		return "Info";
	case Level::Warning:
		return "Warning";
	case Level::Error:
		return "Error";
	case Level::Critical:
		return "Critical";
	case Level::Off:
		return "Off";
	}
	return "Off";
}

QString CurrentFile()
{
	JState &state = GetState();
	std::lock_guard<std::mutex> lock(state.mutex);
	return state.filePath;
}

QString CurrentFileName()
{
	JState &state = GetState();
	std::lock_guard<std::mutex> lock(state.mutex);
	return state.fileName;
}

void Write(Level level, const char *module, const char *file, const char *function, int line,
           std::string_view message)
{
	if (!IsLevelEnabled(level))
		return;

	JState &state = GetState();
	std::shared_ptr<spdlog::logger> logger;
	{
		std::lock_guard<std::mutex> lock(state.mutex);
		if (!state.initialized.load(std::memory_order_relaxed) || !state.sink)
			return;
		const std::string name = (module != nullptr && module[0] != '\0') ? module : gs_defaultModule;
		const auto existing = state.loggers.find(name);
		if (existing != state.loggers.end())
			logger = existing->second;
		else
		{
			logger = std::make_shared<spdlog::logger>(name, state.sink);
			logger->set_level(spdlog::level::trace);
			logger->flush_on(spdlog::level::trace);
			state.loggers.emplace(name, logger);
		}
	}

	const char *sourceFile = (file != nullptr && file[0] != '\0') ? file : "";
	const char *sourceFunction = (function != nullptr && function[0] != '\0') ? function : "";
	std::string sanitized;
	std::string_view payload = message;
	if (message.find_first_of("\t\r\n") != std::string_view::npos)
	{
		sanitized.assign(message);
		for (char &character : sanitized)
		{
			if (character == '\t' || character == '\r' || character == '\n')
				character = ' ';
		}
		payload = sanitized;
	}
	try
	{
		logger->log(spdlog::source_loc{sourceFile, line, sourceFunction},
		            ToSpdlogLevel(level),
		            spdlog::string_view_t(payload.data(), payload.size()));
	}
	catch (...)
	{
	}
}

void Write(Level level, const char *module, const char *file, const char *function, int line, const char *message)
{
	Write(level, module, file, function, line, message != nullptr ? std::string_view(message) : std::string_view{});
}

void Write(Level level, const char *module, const char *file, const char *function, int line, const QString &message)
{
	const QByteArray utf8 = message.toUtf8();
	Write(level,
	      module,
	      file,
	      function,
	      line,
	      std::string_view(utf8.constData(), static_cast<std::size_t>(utf8.size())));
}

}