#include "hook_engine.h"

#include <MinHook.h>

bool JHookEngine::install(void *target, void *detour, void **original)
{
	if (!target || m_target)
		return false;
	if (!m_initialized)
	{
		if (MH_Initialize() != MH_OK)
			return false;
		m_initialized = true;
	}
	if (MH_CreateHook(target, detour, original) != MH_OK)
		return false;
	if (MH_EnableHook(target) != MH_OK)
		return false;
	m_target = target;
	return true;
}

void JHookEngine::uninstall()
{
	if (m_target)
	{
		MH_DisableHook(m_target);
		m_target = nullptr;
	}
	if (m_initialized)
	{
		MH_Uninitialize();
		m_initialized = false;
	}
}
