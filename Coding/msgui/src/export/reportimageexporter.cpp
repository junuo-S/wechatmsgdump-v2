#include "reportimageexporter.h"

#include <QQuickItem>
#include <QQuickItemGrabResult>

#include "imageclipboard.h"
#include "imageexport.h"
#include "imagefilewriter.h"

namespace
{
constexpr int kMaximumDimension = 12000;
constexpr qint64 kMaximumPixelCount = 48000000;
}

JReportImageExporter::JReportImageExporter(QObject *parent)
	: JReportImageExporter(
	      std::make_unique<JImageExport>(std::make_unique<JQtImageClipboard>(), std::make_unique<JQtImageFileWriter>()), parent)
{
}

JReportImageExporter::JReportImageExporter(std::unique_ptr<JImageExport> imageExport, QObject *parent)
	: QObject(parent)
	, m_imageExport(std::move(imageExport))
{
}

JReportImageExporter::~JReportImageExporter() = default;

bool JReportImageExporter::busy() const
{
	return m_busy;
}

bool JReportImageExporter::hasImage() const
{
	return m_imageExport != nullptr && m_imageExport->hasImage();
}

QUrl JReportImageExporter::imageUrl() const
{
	return m_imageUrl;
}

JReportImageExporter::ExportError JReportImageExporter::errorCode() const
{
	return m_error;
}

QString JReportImageExporter::errorKey() const
{
	switch (m_error)
	{
	case ExportError::None:
		return QStringLiteral("none");
	case ExportError::NoImage:
		return QStringLiteral("noImage");
	case ExportError::CaptureFailed:
		return QStringLiteral("captureFailed");
	case ExportError::InvalidTargetSize:
		return QStringLiteral("invalidTargetSize");
	case ExportError::ClipboardUnavailable:
		return QStringLiteral("clipboardUnavailable");
	case ExportError::InvalidFileUrl:
		return QStringLiteral("invalidFileUrl");
	case ExportError::UnsupportedFormat:
		return QStringLiteral("unsupportedFormat");
	case ExportError::WriteFailed:
		return QStringLiteral("writeFailed");
	}
	return QStringLiteral("writeFailed");
}

void JReportImageExporter::capture(QQuickItem *item, const QSize &targetSize)
{
	if (m_busy)
		return;
	++m_captureGeneration;
	m_grabResult.clear();
	m_imageUrl.clear();
	if (m_imageExport != nullptr)
		m_imageExport->clear();
	emit imageChanged();
	if (item == nullptr || item->window() == nullptr)
	{
		setError(ExportError::CaptureFailed);
		emit captureFinished(false);
		return;
	}
	if (targetSize.width() <= 0 || targetSize.height() <= 0 || targetSize.width() > kMaximumDimension
	    || targetSize.height() > kMaximumDimension
	    || static_cast<qint64>(targetSize.width()) * static_cast<qint64>(targetSize.height()) > kMaximumPixelCount)
	{
		setError(ExportError::InvalidTargetSize);
		emit captureFinished(false);
		return;
	}
	setError(ExportError::None);
	setBusy(true);
	emit imageChanged();
	QSharedPointer<QQuickItemGrabResult> result = item->grabToImage(targetSize);
	if (result.isNull())
	{
		setBusy(false);
		setError(ExportError::CaptureFailed);
		emit captureFinished(false);
		return;
	}
	const quint64 generation = m_captureGeneration;
	m_grabResult = result;
	connect(result.data(), &QQuickItemGrabResult::ready, this,
	    [this, generation]() { handleGrabReady(generation); });
}

bool JReportImageExporter::copyToClipboard()
{
	if (m_imageExport == nullptr || !m_imageExport->hasImage())
	{
		setError(ExportError::NoImage);
		return false;
	}
	const ExportError result = mapError(m_imageExport->copyToClipboard());
	setError(result);
	return result == ExportError::None;
}

bool JReportImageExporter::saveToFile(const QUrl &fileUrl)
{
	if (m_imageExport == nullptr || !m_imageExport->hasImage())
	{
		setError(ExportError::NoImage);
		return false;
	}
	const ExportError result = mapError(m_imageExport->saveToFile(fileUrl));
	setError(result);
	return result == ExportError::None;
}

void JReportImageExporter::clear()
{
	++m_captureGeneration;
	m_grabResult.clear();
	m_imageUrl.clear();
	if (m_imageExport != nullptr)
		m_imageExport->clear();
	setBusy(false);
	setError(ExportError::None);
	emit imageChanged();
}

void JReportImageExporter::setBusy(bool busy)
{
	if (m_busy == busy)
		return;
	m_busy = busy;
	emit busyChanged();
}

void JReportImageExporter::setError(ExportError error)
{
	if (m_error == error)
		return;
	m_error = error;
	emit errorCodeChanged();
}

void JReportImageExporter::handleGrabReady(quint64 generation)
{
	if (generation != m_captureGeneration)
		return;
	const QSharedPointer<QQuickItemGrabResult> result = m_grabResult;
	if (result.isNull() || result->image().isNull())
	{
		m_grabResult.clear();
		setBusy(false);
		setError(ExportError::CaptureFailed);
		emit captureFinished(false);
		return;
	}
	if (m_imageExport == nullptr)
	{
		m_grabResult.clear();
		setBusy(false);
		setError(ExportError::CaptureFailed);
		emit captureFinished(false);
		return;
	}
	const JImageExportError stored = m_imageExport->setImage(result->image());
	if (stored != JImageExportError::None)
	{
		m_grabResult.clear();
		setBusy(false);
		setError(mapError(stored));
		emit captureFinished(false);
		return;
	}
	m_imageUrl = result->url();
	setBusy(false);
	emit imageChanged();
	emit captureFinished(true);
}

JReportImageExporter::ExportError JReportImageExporter::mapError(JImageExportError error) const
{
	switch (error)
	{
	case JImageExportError::None:
		return ExportError::None;
	case JImageExportError::NoImage:
		return ExportError::NoImage;
	case JImageExportError::CaptureFailed:
		return ExportError::CaptureFailed;
	case JImageExportError::InvalidTargetSize:
		return ExportError::InvalidTargetSize;
	case JImageExportError::ClipboardUnavailable:
		return ExportError::ClipboardUnavailable;
	case JImageExportError::InvalidFileUrl:
		return ExportError::InvalidFileUrl;
	case JImageExportError::UnsupportedFormat:
		return ExportError::UnsupportedFormat;
	case JImageExportError::WriteFailed:
		return ExportError::WriteFailed;
	}
	return ExportError::WriteFailed;
}
