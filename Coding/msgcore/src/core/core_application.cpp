#include "core/core_application.h"

#include "build/version.h"
#include "decrypt/decryptmanager.h"

JCoreApplication::JCoreApplication()
{
	m_decryptManager.Attach(JUNUO_COM_NEW(JWeChatDBDecryptManager));
}

const char *JCoreApplication::getVersion()
{
	return build::Version();
}

IJWeChatDBDecryptManager *JCoreApplication::getDecryptManager()
{
	return m_decryptManager.Get();
}
