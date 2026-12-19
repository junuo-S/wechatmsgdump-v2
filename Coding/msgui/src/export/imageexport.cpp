#include "imageexport.h"

#include "imageclipboard.h"
#include "imagefilewriter.h"

JImageExport::JImageExport(std::unique_ptr<IImageClipboard> clipboard, std::unique_ptr<IImageFileWriter> writer)
	: m_clipboard(std::move(clipboard))
	, m_writer(std::move(writer))
{
}

JImageExport::~JImageExport() = default;

JImageExportError JImageExport::setImage(const QImage &image)
{
	if (image.isNull())
		return JImageExportError::CaptureFailed;
	m_image = image;
	return JImageExportError::None;
}

bool JImageExport::hasImage() const
{
	return !m_image.isNull();
}

const QImage &JImageExport::image() const
{
	return m_image;
}

JImageExportError JImageExport::copyToClipboard()
{
	if (m_image.isNull())
		return JImageExportError::NoImage;
	if (m_clipboard == nullptr)
		return JImageExportError::ClipboardUnavailable;
	return m_clipboard->setImage(m_image);
}

JImageExportError JImageExport::saveToFile(const QUrl &fileUrl)
{
	if (m_image.isNull())
		return JImageExportError::NoImage;
	if (m_writer == nullptr)
		return JImageExportError::WriteFailed;
	return m_writer->write(m_image, fileUrl);
}

void JImageExport::clear()
{
	m_image = QImage();
}
