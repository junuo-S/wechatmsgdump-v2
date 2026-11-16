#include "decrypt/hook/injector.h"

#include <windows.h>

#include <QDir>
#include <QFileInfo>

#include <string>

bool JProcessInjector::inject(std::uint32_t processId, const QString &modulePath, QString *errorMessage)
{
	const QFileInfo moduleInfo(modulePath);
	if (!moduleInfo.exists())
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("Hook module not found: %1").arg(QDir::toNativeSeparators(modulePath));
		return false;
	}
	const DWORD access = PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION | PROCESS_VM_WRITE;
	HANDLE process = OpenProcess(access, FALSE, processId);
	if (process == nullptr)
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("Failed to open WeChat (%1)").arg(GetLastError());
		return false;
	}
	const std::wstring path = QDir::toNativeSeparators(moduleInfo.absoluteFilePath()).toStdWString();
	const SIZE_T size = (path.size() + 1) * sizeof(wchar_t);
	void *remote = VirtualAllocEx(process, nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	if (remote == nullptr)
	{
		const DWORD error = GetLastError();
		CloseHandle(process);
		if (errorMessage)
			*errorMessage = QStringLiteral("Failed to allocate memory in WeChat (%1)").arg(error);
		return false;
	}
	bool injected = false;
	bool finished = true;
	QString failure = QStringLiteral("WeChat rejected the hook module");
	if (!WriteProcessMemory(process, remote, path.c_str(), size, nullptr))
		failure = QStringLiteral("Failed to write the hook module path into WeChat (%1)").arg(GetLastError());
	else
	{
		const auto loadLibrary = reinterpret_cast<LPTHREAD_START_ROUTINE>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW"));
		if (loadLibrary == nullptr)
			failure = QStringLiteral("LoadLibraryW is not available");
		else
		{
			HANDLE thread = CreateRemoteThread(process, nullptr, 0, loadLibrary, remote, 0, nullptr);
			if (thread == nullptr)
				failure = QStringLiteral("Failed to create the injection thread (%1)").arg(GetLastError());
			else
			{
				if (WaitForSingleObject(thread, 20000) != WAIT_OBJECT_0)
				{
					finished = false;
					failure = QStringLiteral("The injection thread timed out");
				}
				else
				{
					DWORD exitCode = 0;
					if (GetExitCodeThread(thread, &exitCode) == FALSE || exitCode == 0)
						failure = QStringLiteral("WeChat rejected the hook module");
					else
						injected = true;
				}
				CloseHandle(thread);
			}
		}
	}
	if (finished)
		VirtualFreeEx(process, remote, 0, MEM_RELEASE);
	CloseHandle(process);
	if (!injected && errorMessage)
		*errorMessage = failure;
	return injected;
}
