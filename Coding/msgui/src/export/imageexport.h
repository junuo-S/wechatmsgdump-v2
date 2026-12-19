#pragma once

#include <QImage>
#include <QUrl>

#include <memory>

#include "imageexporterror.h"

class IImageClipboard;
class IImageFileWriter;

class JImageExport
{
public:
	JImageExport(std::unique_ptr<IImageClipboard> clipboard, std::unique_ptr<IImageFileWriter> writer);
	~JImageExport();
	JImageExportError setImage(const QImage &image);
	bool hasImage() const;
	const QImage &image() const;
	JImageExportError copyToClipboard();
	JImageExportError saveToFile(const QUrl &fileUrl);
	void clear();

private:
	std::unique_ptr<IImageClipboard> m_clipboard;
	std::unique_ptr<IImageFileWriter> m_writer;
	QImage m_image;
};
