#pragma once

#include <QImage>
#include <QUrl>

#include "imageexporterror.h"

class IImageFileWriter
{
public:
	virtual ~IImageFileWriter() = default;
	virtual JImageExportError write(const QImage &image, const QUrl &fileUrl) = 0;
};

class JQtImageFileWriter : public IImageFileWriter
{
public:
	JImageExportError write(const QImage &image, const QUrl &fileUrl) override;
};
