#pragma once

#include <QImage>

#include "imageexporterror.h"

class IImageClipboard
{
public:
	virtual ~IImageClipboard() = default;
	virtual JImageExportError setImage(const QImage &image) = 0;
};

class JQtImageClipboard : public IImageClipboard
{
public:
	JImageExportError setImage(const QImage &image) override;
};
