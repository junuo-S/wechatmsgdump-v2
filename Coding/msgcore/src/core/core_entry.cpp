#include "core/core_entry.h"

#include "core/core_application.h"

JCoreEntry::JCoreEntry()
{
	m_coreApplication.Attach(JUNUO_COM_NEW(JCoreApplication));
}

IJCoreApplication *JCoreEntry::getCoreApplication()
{
	return m_coreApplication.Get();
}
