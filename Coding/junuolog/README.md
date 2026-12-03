# junuolog

A small, reusable process-wide file logger built on [spdlog](https://github.com/gabime/spdlog)
and Qt Core. It is a normal module of this repository's CMake system, not a
separate project: `Coding/CMakeLists.txt` adds it with `add_subdirectory(junuolog)`
and other modules link it like any other target. It contains only logging
plumbing - no application or business logic - so the same folder can be dropped
into another project that uses this CMake/Qt setup.

## Requirements

- C++20 with `std::format` support (MSVC 19.29+, GCC 13+, Clang 17+ / libc++ 17+)
- Qt 6 Core
- spdlog 1.x from the package manager (compiled library, `spdlog::spdlog`)

## One file per process

`junuolog::Init()` creates exactly one log file for the process, writes the column
header, then appends every record from every module, thread and library. All code
linked against the same library shares one singleton, so the UI layer, the core
layer and any injected helper end up in one file instead of one file each.

File name: `yyyyMMddHHmm_<process>_<pid>.txt`

```
202612011451_wechatmsgdump_23416.txt
```

`<process>` is the executable stem and `<pid>` the OS process id. An existing
name is never reused: the logger appends `_2`, `_3`, ... until the name is free.

## Record layout

The first line is always the header, and every record has exactly seven
tab-separated columns:

```
Time	Level	Tid	File	Function	Module	Data
2026-12-01 14:51:08.881	Info	9188	main.cpp	RunApplication|87	msgui	UI starting: pid=23416
2026-12-01 14:51:08.902	Warning	40984	viewlocator.cpp	locate|99	core.view	no merged database was found
```

| Column | Meaning |
| --- | --- |
| `Time` | Local time, `yyyy-MM-dd HH:mm:ss.SSS` |
| `Level` | `Trace`, `Debug`, `Info`, `Warning`, `Error`, `Critical` |
| `Tid` | OS thread id of the thread that wrote the record |
| `File` | Source file basename |
| `Function` | `function|line` of the call site |
| `Module` | Logger name declared with `JUNUOLOG_MODULE("...")` |
| `Data` | Formatted message; tabs and newlines become spaces |

`Data` keeps the tab-separated layout intact, so the file can be loaded into a
spreadsheet or parsed by column index without special cases.

## Levels

`Level::Trace`, `Debug`, `Info`, `Warning`, `Error`, `Critical`, `Off`. The
default is `Info`. `SetLevel()` changes the threshold at runtime;
`IsLevelEnabled()` lets hot paths skip formatting, and the macros already do
that check before formatting arguments.

## Using it

The public header lives in the shared include directory
(`Coding/include/junuolog/junuolog.h`); the module itself keeps only sources. A
consumer adds that include directory itself, links the module, and otherwise
inherits nothing: junuolog exports no include directories, no compile
definitions and no link dependencies.

```cmake
add_subdirectory(junuolog)
junuo_include_directories(../include)
junuo_link_packages(junuolog)
```

Inside this repository `Coding/CMakeLists.txt` already does the
`add_subdirectory`, and `msgcore`/`msgui` link it with
`junuo_link_packages(junuolog)`. spdlog is pulled the same way as every other
dependency:

```cmake
junuo_use_packages(spdlog)
```

which resolves to `junuo_use_spdlog` (`find_package(spdlog CONFIG REQUIRED)` plus
the private `spdlog::spdlog` target), and the package must also be listed in
`vcpkg.json`:

```json
{ "dependencies": [ "spdlog" ] }
```

The module is built as a shared library (`junuolog.dll`, `libjunuolog.so`,
`libjunuolog.dylib`) so that several DLLs/EXEs in one process share the same
logger instance; a static copy per module would open one file per module. Qt 6
Core is used privately (`junuo_use_packages(Qt6Core)`); the consuming module
already links Qt for its own code, because the public header uses `QString`.

C++:

```cpp
#include "junuolog/junuolog.h"

JUNUOLOG_MODULE("my.module");

junuolog::JOptions options;
options.directory = QStringLiteral("C:/logs");
options.level = junuolog::Level::Info;
options.processName = QStringLiteral("myservice");

QString error;
if (!junuolog::Init(options, &error))
{
}

JUNUOLOG_INFO("started: pid={}, version={}", pid, version);
JUNUOLOG_WARN("retrying after {}", reason);
JUNUOLOG_ERROR("failed to open '{}': {}", path, message);

junuolog::Shutdown();
```

`options.directory` is created when missing, `options.processName` falls back to
the executable stem, and `options.level` defaults to `Info`. `Init` reports a
failure through `error` and returns `false`; `JUNUOLOG_ERROR` accepts `QString`
arguments directly.

Keep logging alive for the whole process lifetime, for example with a guard
declared before the objects whose destructors log:

```cpp
struct LogSessionGuard
{
    ~LogSessionGuard() { junuolog::Shutdown(); }
};
```

## API

| Function | Purpose |
| --- | --- |
| `bool Init(const JOptions&, QString* error)` | Creates the log file and installs the logger. Calling it again replaces the session. |
| `void Shutdown()` | Flushes and closes the file. Safe when not initialized. |
| `bool IsInitialized()` | Whether a session is active. |
| `bool IsLevelEnabled(Level)` | Whether a record at this level would be written. |
| `void SetLevel(Level)` / `Level GetLevel()` | Runtime threshold. |
| `bool ParseLevel(std::string_view / const char* / const QString&, Level*)` | Parses `trace`, `debug`, `info`, `warning`/`warn`, `error`, `critical`, `off` (case insensitive). |
| `const char* LevelName(Level)` | Capitalized name, as written to the file. |
| `QString CurrentFile()` / `CurrentFileName()` | Absolute path / file name of the active log. |
| `void Write(...)` | Low-level record writer; prefer the macros. |
| `std::string Format(fmt, args...)` | `std::format` helper for own wrappers. |

Macros: `JUNUOLOG_TRACE/DEBUG/INFO/WARN/ERROR/CRITICAL`, each also available as
`JUNUOLOG_*_M(module, ...)` to override the module for one record. `WARN` is
spelled out as `Warning` in the file, matching the header column.

Format strings follow `std::format`: `{}` placeholders, and values may be any
formattable type. `QString` has a formatter, so UTF-16 values are written as
UTF-8 without manual conversion.

## Cross-platform notes

- Windows, Linux and macOS are supported. Windows uses `GetModuleFileNameW` to
  find the executable stem; Linux reads `/proc/self/exe`; macOS uses
  `_NSGetExecutablePath`. When a `QCoreApplication` already exists, its
  `applicationFilePath()` is used first.
- The OS thread id column is `%t` from spdlog, which maps to
  `GetCurrentThreadId()` on Windows and `pthread_self()`/`gettid()` on POSIX.
- Path names are converted with `QFile::encodeName`, so non-ASCII directories
  work as long as the platform's narrow file API and locale agree; prefer ASCII
  install paths on systems with a non-UTF-8 locale.
- The shared library sets `CXX_VISIBILITY_PRESET hidden` and exports the API
  through `JUNUOLOG_API`; no `__declspec`-only construct is required.

## Notes

- `Init`/`Shutdown` are meant to be called from one thread at startup and
  shutdown; `Write` and `SetLevel` are thread-safe.
- Logging before `Init` or after `Shutdown` is a no-op, so libraries never have
  to guard calls.
- spdlog is linked as a compiled library (`spdlog::spdlog`); its DLL/SO must be
  deployed next to the consuming executables. The public header exposes no
  spdlog or fmt type.

## Tests

`junuolog_tests` is registered from `Coding/tests/CMakeLists.txt` and runs with
`ctest -C Debug -R junuolog_tests`. It covers the file name pattern, the header,
the seven columns, level filtering, module separation, Unicode payloads
(including `QString` arguments), two threads and the pre-init/post-shutdown
no-op path.
