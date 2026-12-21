#include "base/com_base.h"
#include "core/core_entry.h"
#include "core_interface.h"

static IJCoreEntry *CreateEntry()
{
	try
	{
		ComPtr<IJCoreEntry> entry;
		entry.Attach(JUNUO_COM_NEW(JCoreEntry));
		return entry.Detach();
	}
	catch (...)
	{
		return nullptr;
	}
}

extern "C" IJCoreEntry *GetCoreEntry()
{
	__try
	{
		return CreateEntry();
	}
	__except (EXCEPTION_EXECUTE_HANDLER)
	{
		return nullptr;
	}
}
