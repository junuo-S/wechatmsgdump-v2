#pragma once

#include "base/com_base.h"
#include "core_interface.h"

class JCoreApplication : public IJCoreApplication
{
public:
	BEGIN_INTERFACE_MAP()
	INTERFACE_ENTRY(IJCoreApplication)
	END_INTERFACE_MAP()

	JCoreApplication();

	const char *getVersion() override;
	IJWeChatDBDecryptManager *getDecryptManager() override;
	IJWeChatDBViewManager *getViewManager() override;
	IJViewPresenter *getViewPresenter() override;

private:
	ComPtr<IJWeChatDBDecryptManager> m_decryptManager;
	ComPtr<IJWeChatDBViewManager> m_viewManager;
	ComPtr<IJViewPresenter> m_viewPresenter;
};
