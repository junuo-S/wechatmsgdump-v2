#include <QtTest>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QPointer>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlProperty>
#include <QQuickItem>
#include <QQuickItemGrabResult>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QVariantList>
#include <QVariantMap>
#include <QtMath>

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

QVariantMap reportMap()
{
	QVariantList hours;
	for (int hour = 0; hour < 24; ++hour)
	{
		QVariantMap entry;
		entry.insert(QStringLiteral("hour"), hour);
		entry.insert(QStringLiteral("count"), hour == 9 ? 40 : hour + 1);
		hours.append(entry);
	}
	QVariantList days;
	const int counts[] = {6, 9, 24, 10};
	for (int index = 0; index < 4; ++index)
	{
		QVariantMap entry;
		entry.insert(QStringLiteral("day"), 20240101 + index);
		entry.insert(QStringLiteral("count"), counts[index]);
		days.append(entry);
	}
	QVariantMap report;
	report.insert(QStringLiteral("total"), 120);
	report.insert(QStringLiteral("activeDays"), 4);
	report.insert(QStringLiteral("conversations"), 2);
	report.insert(QStringLiteral("sent"), 70);
	report.insert(QStringLiteral("received"), 50);
	report.insert(QStringLiteral("sentAvailable"), true);
	report.insert(QStringLiteral("maxDayCount"), 40);
	report.insert(QStringLiteral("peakHour"), 9);
	report.insert(QStringLiteral("hours"), hours);
	report.insert(QStringLiteral("days"), days);
	report.insert(QStringLiteral("types"), QVariantList());
	QVariantList keywords;
	QVariantMap firstWord;
	firstWord.insert(QStringLiteral("word"), QStringLiteral("hello"));
	firstWord.insert(QStringLiteral("count"), 50);
	keywords.append(firstWord);
	QVariantMap secondWord;
	secondWord.insert(QStringLiteral("word"), QStringLiteral("world"));
	secondWord.insert(QStringLiteral("count"), 12);
	keywords.append(secondWord);
	QVariantMap thirdWord;
	thirdWord.insert(QStringLiteral("word"), QStringLiteral("report"));
	thirdWord.insert(QStringLiteral("count"), 7);
	keywords.append(thirdWord);
	report.insert(QStringLiteral("keywords"), keywords);
	report.insert(QStringLiteral("keywordsAvailable"), true);
	report.insert(QStringLiteral("keywordsTruncated"), false);
	report.insert(QStringLiteral("topConversations"), QVariantList());
	return report;
}

bool hasAccentPixels(const QImage &image, const QRectF &rect)
{
	const QRect area = rect.intersected(QRectF(image.rect())).toAlignedRect();
	for (int y = area.top(); y <= area.bottom(); ++y)
	{
		for (int x = area.left(); x <= area.right(); ++x)
		{
			const QColor color = image.pixelColor(x, y);
			if (color.green() > color.red() + 20 && color.green() > color.blue() + 10 && color.green() > 80)
				return true;
		}
	}
	return false;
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
	void capturesAnalyticsCharts();
	void releasesReplacedGrabResult();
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
	const QSize expectedSize = QSize(200, 160) * window.devicePixelRatio();
	QCOMPARE(captured.size(), expectedSize);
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

void ReportImageExporterTest::capturesAnalyticsCharts()
{
	QQmlEngine engine;
	QQuickWindow window;
	window.resize(240, 160);
	window.show();
	QVERIFY(QTest::qWaitForWindowExposed(&window));
	QQmlComponent component(&engine, QUrl::fromLocalFile(QStringLiteral(MSGUI_QML_SOURCE_DIR) + QStringLiteral("/components/AnalyticsReportContent.qml")));
	QScopedPointer<QObject> object(component.create());
	QVERIFY2(object != nullptr, qPrintable(component.errorString()));
	QQuickItem *content = qobject_cast<QQuickItem *>(object.data());
	QVERIFY(content != nullptr);
	content->setParentItem(window.contentItem());
	content->setWidth(1060);
	content->setX(-20000);
	const QVariantMap report = reportMap();
	QVERIFY(QQmlProperty::write(content, QStringLiteral("report"), report));
	QVERIFY(QQmlProperty::write(content, QStringLiteral("hasReport"), true));
	QVERIFY(QQmlProperty::write(content, QStringLiteral("includeKeywords"), true));
	QVERIFY(QQmlProperty::write(content, QStringLiteral("dailySeries"), report.value(QStringLiteral("days"))));
	QVERIFY(QQmlProperty::write(content, QStringLiteral("hourItems"), report.value(QStringLiteral("hours"))));
	QVERIFY(QQmlProperty::write(content, QStringLiteral("keywordItems"), report.value(QStringLiteral("keywords"))));
	QTRY_VERIFY_WITH_TIMEOUT(content->height() > 200, 2000);
	QTRY_VERIFY_WITH_TIMEOUT(QQmlProperty::read(content, QStringLiteral("wordCloudPainted")).toBool(), 2000);
	QTest::qWait(50);
	QQuickItem *dailyCard = content->findChild<QQuickItem *>(QStringLiteral("dailyCard"));
	QQuickItem *hourlyCard = content->findChild<QQuickItem *>(QStringLiteral("hourlyCard"));
	QQuickItem *wordCloud = content->findChild<QQuickItem *>(QStringLiteral("wordCloud"));
	QVERIFY(dailyCard != nullptr);
	QVERIFY(hourlyCard != nullptr);
	QVERIFY(wordCloud != nullptr);
	const QRectF dailyRect = dailyCard->mapRectToItem(content, QRectF(0, 0, dailyCard->width(), dailyCard->height()));
	const QRectF hourlyRect = hourlyCard->mapRectToItem(content, QRectF(0, 0, hourlyCard->width(), hourlyCard->height()));
	const QRectF cloudRect = wordCloud->mapRectToItem(content, QRectF(0, 0, wordCloud->width(), wordCloud->height()));
	JReportImageExporter exporter;
	QSignalSpy finished(&exporter, &JReportImageExporter::captureFinished);
	const int targetWidth = 960;
	const int targetHeight = qCeil(content->height() * targetWidth / content->width());
	exporter.capture(content, QSize(targetWidth, targetHeight));
	QVERIFY(finished.wait(5000));
	QCOMPARE(finished.first().first().toBool(), true);
	const QString filePath = QDir(QCoreApplication::applicationDirPath())
	    .filePath(QStringLiteral("report-chart-test-%1.png").arg(QCoreApplication::applicationPid()));
	QFile::remove(filePath);
	QVERIFY(exporter.saveToFile(QUrl::fromLocalFile(filePath)));
	const QImage image(filePath);
	QFile::remove(filePath);
	QVERIFY(!image.isNull());
	const QSize expectedImageSize = QSize(targetWidth, targetHeight) * window.devicePixelRatio();
	QCOMPARE(image.size(), expectedImageSize);
	const qreal scaleX = image.width() / content->width();
	const qreal scaleY = image.height() / content->height();
	const QRectF scaledDailyRect(dailyRect.x() * scaleX, dailyRect.y() * scaleY, dailyRect.width() * scaleX, dailyRect.height() * scaleY);
	const QRectF scaledHourlyRect(hourlyRect.x() * scaleX, hourlyRect.y() * scaleY, hourlyRect.width() * scaleX, hourlyRect.height() * scaleY);
	const QRectF scaledCloudRect(cloudRect.x() * scaleX, cloudRect.y() * scaleY, cloudRect.width() * scaleX, cloudRect.height() * scaleY);
	QVERIFY(hasAccentPixels(image, scaledDailyRect));
	QVERIFY(hasAccentPixels(image, scaledHourlyRect));
	QVERIFY(hasAccentPixels(image, scaledCloudRect));
}

void ReportImageExporterTest::releasesReplacedGrabResult()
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
	QPointer<QObject> firstResult(exporter.grabResult().data());
	QVERIFY(!firstResult.isNull());
	exporter.capture(item.get(), QSize(120, 80));
	QVERIFY(firstResult.isNull());
	QVERIFY(finished.wait(5000));
	QCOMPARE(finished.last().first().toBool(), true);
}

QTEST_MAIN(ReportImageExporterTest)
#include "reportimageexporter_test.moc"
