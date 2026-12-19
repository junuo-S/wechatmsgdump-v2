#include "imageclipboard.h"

#include <QClipboard>
#include <QGuiApplication>

JImageExportError JQtImageClipboard::setImage(const QImage &image)
{
	if (image.isNull())
		return JImageExportError::NoImage;
	QClipboard *clipboard = QGuiApplication::clipboard();
	if (clipboard == nullptr)
		return JImageExportError::ClipboardUnavailable;
	clipboard->setImage(image);
	return JImageExportError::None;
}
