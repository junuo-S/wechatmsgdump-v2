#include <QtQuickTest/quicktest.h>

#include <QLibrary>

namespace
{

void registerUiResources()
{
	static QLibrary module(QStringLiteral("msgui"));
	if (!module.load())
		qWarning("msgui_qml_tests: cannot load the msgui module: %s", qPrintable(module.errorString()));
}

}

Q_CONSTRUCTOR_FUNCTION(registerUiResources)

QUICK_TEST_MAIN(msgui_qml_tests)
