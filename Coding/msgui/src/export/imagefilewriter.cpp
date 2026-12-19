#include "imagefilewriter.h"

#include <QFileInfo>
#include <QImageWriter>
#include <QSaveFile>

JImageExportError JQtImageFileWriter::write(const QImage &image, const QUrl &fileUrl)
{
	if (image.isNull())
		return JImageExportError::NoImage;
	if (!fileUrl.isLocalFile())
		return JImageExportError::InvalidFileUrl;
	QString targetPath = fileUrl.toLocalFile();
	if (targetPath.isEmpty())
		return JImageExportError::InvalidFileUrl;
	const QString suffix = QFileInfo(targetPath).suffix();
	if (suffix.isEmpty())
		targetPath += QStringLiteral(".png");
	else if (suffix.compare(QStringLiteral("png"), Qt::CaseInsensitive) != 0)
		return JImageExportError::UnsupportedFormat;
	QSaveFile file(targetPath);
	if (!file.open(QIODevice::WriteOnly))
		return JImageExportError::WriteFailed;
	QImageWriter writer(&file, QByteArrayLiteral("png"));
	if (!writer.write(image))
	{
		file.cancelWriting();
		return JImageExportError::WriteFailed;
	}
	if (!file.commit())
		return JImageExportError::WriteFailed;
	return JImageExportError::None;
}
