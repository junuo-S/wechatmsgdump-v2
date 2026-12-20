#pragma once

#include <QImage>
#include <QObject>
#include <QSharedPointer>
#include <QSize>
#include <QUrl>

#include <memory>

#include "imageexporterror.h"

class QQuickItem;
class QQuickItemGrabResult;
class JImageExport;
class ReportImageExporterTest;

class JReportImageExporter : public QObject
{
	Q_OBJECT
	Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
	Q_PROPERTY(bool hasImage READ hasImage NOTIFY imageChanged)
	Q_PROPERTY(QUrl imageUrl READ imageUrl NOTIFY imageChanged)
	Q_PROPERTY(ExportError errorCode READ errorCode NOTIFY errorCodeChanged)
	Q_PROPERTY(QString errorKey READ errorKey NOTIFY errorCodeChanged)

public:
	enum class ExportError
	{
		None,
		NoImage,
		CaptureFailed,
		InvalidTargetSize,
		ClipboardUnavailable,
		InvalidFileUrl,
		UnsupportedFormat,
		WriteFailed
	};
	Q_ENUM(ExportError)

	explicit JReportImageExporter(QObject *parent = nullptr);
	explicit JReportImageExporter(std::unique_ptr<JImageExport> imageExport, QObject *parent = nullptr);
	~JReportImageExporter() override;
	bool busy() const;
	bool hasImage() const;
	QUrl imageUrl() const;
	ExportError errorCode() const;
	QString errorKey() const;
	Q_INVOKABLE void capture(QQuickItem *item, const QSize &targetSize);
	Q_INVOKABLE bool copyToClipboard();
	Q_INVOKABLE bool saveToFile(const QUrl &fileUrl);
	Q_INVOKABLE void clear();

signals:
	void imageChanged();
	void busyChanged();
	void errorCodeChanged();
	void captureFinished(bool success);

private:
	void setBusy(bool busy);
	void setError(ExportError error);
	void handleGrabReady(quint64 generation);
	ExportError mapError(JImageExportError error) const;
	const QSharedPointer<QQuickItemGrabResult> &grabResult() const
	{
		return m_grabResult;
	}
	friend class ReportImageExporterTest;
	std::unique_ptr<JImageExport> m_imageExport;
	QSharedPointer<QQuickItemGrabResult> m_grabResult;
	QUrl m_imageUrl;
	bool m_busy = false;
	ExportError m_error = ExportError::None;
	quint64 m_captureGeneration = 0;
};
