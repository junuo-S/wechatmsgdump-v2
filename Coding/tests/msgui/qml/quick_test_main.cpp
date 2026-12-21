#include <QtQuickTest/quicktest.h>

#include <QLibrary>

static void RegisterResourceModules()
{
	static QLibrary module(QStringLiteral("msgui"));
	if (!module.load())
		qWarning("msgui_qml_tests: cannot load the msgui module: %s", qPrintable(module.errorString()));
	static QLibrary coreModule(QStringLiteral("msgcore"));
	if (!coreModule.load())
		qWarning("msgui_qml_tests: cannot load the msgcore module: %s", qPrintable(coreModule.errorString()));
}

Q_CONSTRUCTOR_FUNCTION(RegisterResourceModules)

QUICK_TEST_MAIN(msgui_qml_tests)
