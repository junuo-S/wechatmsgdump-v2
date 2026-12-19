#include <QtTest>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QTemporaryDir>
#include <QUrl>

#include <memory>

#include "export/imageclipboard.h"
#include "export/imageexport.h"
#include "export/imagefilewriter.h"

namespace
{
QImage makeImage()
{
	QImage image(4, 4, QImage::Format_ARGB32);
	image.fill(QColor(32, 160, 96));
	return image;
}

std::unique_ptr<QTemporaryDir> makeTempDir()
{
	return std::make_unique<QTemporaryDir>(QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("image-export-XXXXXX")));
}

class FakeClipboard final : public IImageClipboard
{
public:
	JImageExportError result = JImageExportError::None;
	QImage image;
	int calls = 0;

	JImageExportError setImage(const QImage &value) override
	{
		image = value;
		++calls;
		return result;
	}
};

class FakeWriter final : public IImageFileWriter
{
public:
	JImageExportError result = JImageExportError::None;
	QUrl url;
	QImage image;
	int calls = 0;

	JImageExportError write(const QImage &value, const QUrl &fileUrl) override
	{
		image = value;
		url = fileUrl;
		++calls;
		return result;
	}
};
}

class ImageExportTest : public QObject
{
	Q_OBJECT

private slots:
	void rejectsNullImage();
	void storesAndClearsImage();
	void delegatesClipboardCopy();
	void delegatesFileSave();
	void reportsMissingDependencies();
	void propagatesDependencyFailures();
	void realWriterRejectsInvalidRequests();
	void realWriterWritesPngAndAppendsSuffix();
	void realWriterReportsMissingParent();
};

void ImageExportTest::rejectsNullImage()
{
	auto clipboard = std::make_unique<FakeClipboard>();
	auto writer = std::make_unique<FakeWriter>();
	JImageExport imageExport(std::move(clipboard), std::move(writer));
	QCOMPARE(imageExport.setImage(QImage()), JImageExportError::CaptureFailed);
	QVERIFY(!imageExport.hasImage());
	QVERIFY(imageExport.image().isNull());
}

void ImageExportTest::storesAndClearsImage()
{
	auto clipboard = std::make_unique<FakeClipboard>();
	auto writer = std::make_unique<FakeWriter>();
	JImageExport imageExport(std::move(clipboard), std::move(writer));
	const QImage image = makeImage();
	QCOMPARE(imageExport.setImage(image), JImageExportError::None);
	QVERIFY(imageExport.hasImage());
	QVERIFY(imageExport.image() == image);
	imageExport.clear();
	QVERIFY(!imageExport.hasImage());
	QCOMPARE(imageExport.copyToClipboard(), JImageExportError::NoImage);
	QCOMPARE(imageExport.saveToFile(QUrl::fromLocalFile(QStringLiteral("report.png"))), JImageExportError::NoImage);
}

void ImageExportTest::delegatesClipboardCopy()
{
	auto clipboard = std::make_unique<FakeClipboard>();
	FakeClipboard *clipboardPtr = clipboard.get();
	auto writer = std::make_unique<FakeWriter>();
	JImageExport imageExport(std::move(clipboard), std::move(writer));
	const QImage image = makeImage();
	QCOMPARE(imageExport.setImage(image), JImageExportError::None);
	QCOMPARE(imageExport.copyToClipboard(), JImageExportError::None);
	QCOMPARE(clipboardPtr->calls, 1);
	QVERIFY(clipboardPtr->image == image);
}

void ImageExportTest::delegatesFileSave()
{
	auto clipboard = std::make_unique<FakeClipboard>();
	auto writer = std::make_unique<FakeWriter>();
	FakeWriter *writerPtr = writer.get();
	JImageExport imageExport(std::move(clipboard), std::move(writer));
	const QImage image = makeImage();
	const QUrl url = QUrl::fromLocalFile(QStringLiteral("report.png"));
	QCOMPARE(imageExport.setImage(image), JImageExportError::None);
	QCOMPARE(imageExport.saveToFile(url), JImageExportError::None);
	QCOMPARE(writerPtr->calls, 1);
	QCOMPARE(writerPtr->url, url);
	QVERIFY(writerPtr->image == image);
}

void ImageExportTest::reportsMissingDependencies()
{
	JImageExport noClipboard(nullptr, std::make_unique<FakeWriter>());
	JImageExport noWriter(std::make_unique<FakeClipboard>(), nullptr);
	const QImage image = makeImage();
	QCOMPARE(noClipboard.setImage(image), JImageExportError::None);
	QCOMPARE(noClipboard.copyToClipboard(), JImageExportError::ClipboardUnavailable);
	QCOMPARE(noWriter.setImage(image), JImageExportError::None);
	QCOMPARE(noWriter.saveToFile(QUrl::fromLocalFile(QStringLiteral("report.png"))), JImageExportError::WriteFailed);
}

void ImageExportTest::propagatesDependencyFailures()
{
	auto clipboard = std::make_unique<FakeClipboard>();
	FakeClipboard *clipboardPtr = clipboard.get();
	clipboardPtr->result = JImageExportError::ClipboardUnavailable;
	auto writer = std::make_unique<FakeWriter>();
	FakeWriter *writerPtr = writer.get();
	writerPtr->result = JImageExportError::WriteFailed;
	JImageExport imageExport(std::move(clipboard), std::move(writer));
	QCOMPARE(imageExport.setImage(makeImage()), JImageExportError::None);
	QCOMPARE(imageExport.copyToClipboard(), JImageExportError::ClipboardUnavailable);
	QCOMPARE(imageExport.saveToFile(QUrl::fromLocalFile(QStringLiteral("report.png"))), JImageExportError::WriteFailed);
}

void ImageExportTest::realWriterRejectsInvalidRequests()
{
	JQtImageFileWriter writer;
	const auto directory = makeTempDir();
	QVERIFY(directory->isValid());
	const QImage image = makeImage();
	QCOMPARE(writer.write(QImage(), QUrl::fromLocalFile(directory->filePath(QStringLiteral("report.png")))), JImageExportError::NoImage);
	QCOMPARE(writer.write(image, QUrl(QStringLiteral("https://example.com/report.png"))), JImageExportError::InvalidFileUrl);
	QCOMPARE(writer.write(image, QUrl::fromLocalFile(directory->filePath(QStringLiteral("report.jpg")))), JImageExportError::UnsupportedFormat);
	QVERIFY(!QFileInfo::exists(directory->filePath(QStringLiteral("report.jpg"))));
}

void ImageExportTest::realWriterWritesPngAndAppendsSuffix()
{
	JQtImageFileWriter writer;
	const auto directory = makeTempDir();
	QVERIFY(directory->isValid());
	const QImage image = makeImage();
	const QString target = directory->filePath(QStringLiteral("report"));
	QCOMPARE(writer.write(image, QUrl::fromLocalFile(target)), JImageExportError::None);
	const QString writtenPath = target + QStringLiteral(".png");
	QVERIFY(QFileInfo::exists(writtenPath));
	const QImage saved(writtenPath);
	QVERIFY(!saved.isNull());
	QCOMPARE(saved.size(), image.size());
	QCOMPARE(saved.pixelColor(0, 0), image.pixelColor(0, 0));
}

void ImageExportTest::realWriterReportsMissingParent()
{
	JQtImageFileWriter writer;
	const auto directory = makeTempDir();
	QVERIFY(directory->isValid());
	const QString target = directory->filePath(QStringLiteral("missing/report.png"));
	QCOMPARE(writer.write(makeImage(), QUrl::fromLocalFile(target)), JImageExportError::WriteFailed);
	QVERIFY(!QFileInfo::exists(target));
}

QTEST_MAIN(ImageExportTest)
#include "imageexport_test.moc"
