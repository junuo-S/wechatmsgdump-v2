#include <QtTest>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>

#include <memory>
#include <utility>

#include "export/reportimageexporter.h"

namespace
{
std::unique_ptr<QQuickItem> makeItem(QQuickWindow &window, QQmlEngine &engine)
{
	QQmlComponent component(&engine);
	component.setData("import QtQuick\nRectangle { width: 120; height: 80; color: '#20a060' }", QUrl());
	QObject *object = component.create();
	if (object == nullptr)
		return nullptr;
	QQuickItem *item = qobject_cast<QQuickItem *>(object);
	if (item == nullptr)
	{
		delete object;
		return nullptr;
	}
	item->setParentItem(window.contentItem());
	item->setX(-20000);
	item->setY(0);
	return std::unique_ptr<QQuickItem>(item);
}
}

class ReportImageExporterTest : public QObject
{
	Q_OBJECT

private slots:
	void rejectsMissingWindow();
	void capturesVisibleItem();
	void ignoresSecondCaptureWhileBusy();
	void clearDiscardsPendingCapture();
};

void ReportImageExporterTest::rejectsMissingWindow()
{
	JReportImageExporter exporter;
	QSignalSpy finished(&exporter, &JReportImageExporter::captureFinished);
	exporter.capture(nullptr, QSize(200, 160));
	QCOMPARE(exporter.errorCode(), JReportImageExporter::ExportError::CaptureFailed);
	QCOMPARE(finished.count(), 1);
	QCOMPARE(finished.first().first().toBool(), false);
	QQuickItem item;
	exporter.capture(&item, QSize(200, 160));
	QCOMPARE(exporter.errorCode(), JReportImageExporter::ExportError::CaptureFailed);
	QCOMPARE(finished.count(), 2);
}

void ReportImageExporterTest::capturesVisibleItem()
{
	QQmlEngine engine;
	QQuickWindow window;
	window.resize(240, 160);
	window.show();
	QVERIFY(QTest::qWaitForWindowExposed(&window));
	const auto item = makeItem(window, engine);
	QVERIFY(item != nullptr);
	JReportImageExporter exporter;
	QSignalSpy finished(&exporter, &JReportImageExporter::captureFinished);
	exporter.capture(item.get(), QSize(200, 160));
	QVERIFY(finished.wait(5000));
	QCOMPARE(finished.first().first().toBool(), true);
	QVERIFY(exporter.hasImage());
	QCOMPARE(exporter.errorCode(), JReportImageExporter::ExportError::None);
	QVERIFY(!exporter.imageUrl().isEmpty());
	const QString filePath = QDir(QCoreApplication::applicationDirPath())
	    .filePath(QStringLiteral("report-image-test-%1.png").arg(QCoreApplication::applicationPid()));
	QFile::remove(filePath);
	QVERIFY(exporter.saveToFile(QUrl::fromLocalFile(filePath)));
	const QImage captured(filePath);
	QFile::remove(filePath);
	QVERIFY(!captured.isNull());
	QCOMPARE(captured.size(), QSize(200, 160));
	QVERIFY(captured.pixelColor(20, 20).green() > captured.pixelColor(20, 20).red());
	exporter.capture(item.get(), QSize(0, 160));
	QCOMPARE(exporter.errorCode(), JReportImageExporter::ExportError::InvalidTargetSize);
	QCOMPARE(finished.count(), 2);
	QVERIFY(!exporter.hasImage());
	QVERIFY(exporter.imageUrl().isEmpty());
}

void ReportImageExporterTest::ignoresSecondCaptureWhileBusy()
{
	QQmlEngine engine;
	QQuickWindow window;
	window.resize(240, 160);
	window.show();
	QVERIFY(QTest::qWaitForWindowExposed(&window));
	const auto item = makeItem(window, engine);
	QVERIFY(item != nullptr);
	JReportImageExporter exporter;
	QSignalSpy finished(&exporter, &JReportImageExporter::captureFinished);
	exporter.capture(item.get(), QSize(200, 160));
	QVERIFY(exporter.busy());
	exporter.capture(item.get(), QSize(100, 80));
	QVERIFY(finished.wait(5000));
	QCOMPARE(finished.count(), 1);
	QVERIFY(!exporter.busy());
}

void ReportImageExporterTest::clearDiscardsPendingCapture()
{
	QQmlEngine engine;
	QQuickWindow window;
	window.resize(240, 160);
	window.show();
	QVERIFY(QTest::qWaitForWindowExposed(&window));
	const auto item = makeItem(window, engine);
	QVERIFY(item != nullptr);
	JReportImageExporter exporter;
	QSignalSpy finished(&exporter, &JReportImageExporter::captureFinished);
	exporter.capture(item.get(), QSize(200, 160));
	exporter.clear();
	QVERIFY(!exporter.busy());
	QVERIFY(!exporter.hasImage());
	QVERIFY(!finished.wait(200));
	QCOMPARE(finished.count(), 0);
}

QTEST_MAIN(ReportImageExporterTest)
#include "reportimageexporter_test.moc"
