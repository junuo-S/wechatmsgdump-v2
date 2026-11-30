#include "base/com_base.h"
#include "core/core_entry.h"
#include "core_interface.h"

static IJCoreEntry *CreateEntry()
{
	try
	{
		static IJCoreEntry *entry = []()
		{
			ComPtr<IJCoreEntry> value;
			value.Attach(JUNUO_COM_NEW(JCoreEntry));
			return value.Detach();
		}();
		return entry;
	}
	catch (...)
	{
		return nullptr;
	}
}

extern "C" __declspec(dllexport) IJCoreEntry *GetCoreEntry()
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