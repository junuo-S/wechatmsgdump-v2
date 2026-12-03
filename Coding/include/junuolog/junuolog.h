#pragma once

#include <QByteArray>
#include <QString>

#include <format>
#include <string>
#include <string_view>
#include <utility>

#if defined(_WIN32)
#	if defined(JUNUOLOG_SHARED)
#		if defined(JUNUOLOG_BUILD)
#			define JUNUOLOG_API __declspec(dllexport)
#		else
#			define JUNUOLOG_API __declspec(dllimport)
#		endif
#	else
#		define JUNUOLOG_API
#	endif
#else
#	if defined(JUNUOLOG_SHARED)
#		define JUNUOLOG_API __attribute__((visibility("default")))
#	else
#		define JUNUOLOG_API
#	endif
#endif

namespace junuolog
{

enum class Level
{
	Trace = 0,
	Debug = 1,
	Info = 2,
	Warning = 3,
	Error = 4,
	Critical = 5,
	Off = 6,
};

struct JOptions
{
	QString directory;
	QString processName;
	Level level = Level::Info;
};

JUNUOLOG_API bool Init(const JOptions &options, QString *error);

JUNUOLOG_API void Shutdown();

JUNUOLOG_API bool IsInitialized();

JUNUOLOG_API bool IsLevelEnabled(Level level);

JUNUOLOG_API void SetLevel(Level level);

JUNUOLOG_API Level GetLevel();

JUNUOLOG_API bool ParseLevel(std::string_view text, Level *level);
JUNUOLOG_API bool ParseLevel(const char *text, Level *level);
JUNUOLOG_API bool ParseLevel(const QString &text, Level *level);

JUNUOLOG_API const char *LevelName(Level level);

JUNUOLOG_API QString CurrentFile();

JUNUOLOG_API QString CurrentFileName();

JUNUOLOG_API void Write(Level level, const char *module, const char *file, const char *function, int line,
                        std::string_view message);
JUNUOLOG_API void Write(Level level, const char *module, const char *file, const char *function, int line,
                        const char *message);
JUNUOLOG_API void Write(Level level, const char *module, const char *file, const char *function, int line,
                        const QString &message);

template <typename ... Args>
std::string Format(std::format_string<Args...> format, Args &&...args)
{
	return std::format(format, std::forward<Args>(args)...);
}

}

namespace std
{

template <>
struct formatter<QString, char>
{
	constexpr auto parse(format_parse_context &context)
	{
		return context.begin();
	}

	auto format(const QString &value, format_context &context) const
	{
		const QByteArray utf8 = value.toUtf8();
		auto output = context.out();
		for (const char character : utf8)
			*output++ = character;
		return output;
	}
};

}

#define JUNUOLOG_MODULE(name) [[maybe_unused]] static constexpr const char *junuolog_module_name = name

#define JUNUOLOG_LOG(levelValue, moduleName, ...) \
	do \
	{ \
		if (::junuolog::IsLevelEnabled(levelValue)) \
			::junuolog::Write(levelValue, moduleName, __FILE__, __func__, __LINE__, ::junuolog::Format(__VA_ARGS__)); \
	} while (false)

#define JUNUOLOG_TRACE(...) JUNUOLOG_LOG(::junuolog::Level::Trace, junuolog_module_name, __VA_ARGS__)
#define JUNUOLOG_DEBUG(...) JUNUOLOG_LOG(::junuolog::Level::Debug, junuolog_module_name, __VA_ARGS__)
#define JUNUOLOG_INFO(...) JUNUOLOG_LOG(::junuolog::Level::Info, junuolog_module_name, __VA_ARGS__)
#define JUNUOLOG_WARN(...) JUNUOLOG_LOG(::junuolog::Level::Warning, junuolog_module_name, __VA_ARGS__)
#define JUNUOLOG_ERROR(...) JUNUOLOG_LOG(::junuolog::Level::Error, junuolog_module_name, __VA_ARGS__)
#define JUNUOLOG_CRITICAL(...) JUNUOLOG_LOG(::junuolog::Level::Critical, junuolog_module_name, __VA_ARGS__)

#define JUNUOLOG_TRACE_M(module, ...) JUNUOLOG_LOG(::junuolog::Level::Trace, module, __VA_ARGS__)
#define JUNUOLOG_DEBUG_M(module, ...) JUNUOLOG_LOG(::junuolog::Level::Debug, module, __VA_ARGS__)
#define JUNUOLOG_INFO_M(module, ...) JUNUOLOG_LOG(::junuolog::Level::Info, module, __VA_ARGS__)
#define JUNUOLOG_WARN_M(module, ...) JUNUOLOG_LOG(::junuolog::Level::Warning, module, __VA_ARGS__)
#define JUNUOLOG_ERROR_M(module, ...) JUNUOLOG_LOG(::junuolog::Level::Error, module, __VA_ARGS__)
#define JUNUOLOG_CRITICAL_M(module, ...) JUNUOLOG_LOG(::junuolog::Level::Critical, module, __VA_ARGS__)
