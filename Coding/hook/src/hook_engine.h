#pragma once

#include <windows.h>

class JHookEngine
{
public:
	bool install(void *target, void *detour, void **original);
	void uninstall();

private:
	bool m_initialized = false;
	void *m_target = nullptr;
};
