#include "base/com_base.h"
#include "core/core_entry.h"
#include "core_interface.h"

extern "C" __declspec(dllexport) IJCoreEntry *GetCoreEntry()
{
	static ComPtr<IJCoreEntry> entry = []()
	{
		ComPtr<IJCoreEntry> value;
		value.Attach(JUNUO_COM_NEW(JCoreEntry));
		return value;
	}();
	return entry.Get();
}
