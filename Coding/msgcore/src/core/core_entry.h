#pragma once

#include "base/com_base.h"
#include "core_interface.h"

class JCoreEntry : public IJCoreEntry
{
public:
	BEGIN_INTERFACE_MAP()
	INTERFACE_ENTRY(IJCoreEntry)
	END_INTERFACE_MAP()

	JCoreEntry();

	IJCoreApplication *getCoreApplication() override;

private:
	ComPtr<IJCoreApplication> m_coreApplication;
};
