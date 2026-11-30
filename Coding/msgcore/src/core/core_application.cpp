#include "core/core_application.h"

#include "build/version.h"
#include "decrypt/decryptmanager.h"
#include "view/manager/viewmanager.h"

JCoreApplication::JCoreApplication()
{
	m_decryptManager.Attach(JUNUO_COM_NEW(JWeChatDBDecryptManager));
	m_viewManager.Attach(JUNUO_COM_NEW(JWeChatDBViewManager));
}

const char *JCoreApplication::getVersion()
{
	return build::Version();
}

IJWeChatDBDecryptManager *JCoreApplication::getDecryptManager()
{
	return m_decryptManager.Get();
}

IJWeChatDBViewManager *JCoreApplication::getViewManager()
{
	return m_viewManager.Get();
}
