#include "avatar_image_provider.h"

#include <QMutexLocker>
#include <QPainter>
#include <QPainterPath>

static QImage MakeRoundImage(const QImage &source)
{
	QImage result(source.size(), QImage::Format_ARGB32_Premultiplied);
	result.fill(Qt::transparent);
	const qreal radius = qMax<qreal>(3.0, source.width() / 8.0);
	QPainter painter(&result);
	painter.setRenderHint(QPainter::Antialiasing, true);
	QPainterPath path;
	path.addRoundedRect(QRectF(0.5, 0.5, source.width() - 1.0, source.height() - 1.0), radius, radius);
	painter.setClipPath(path);
	painter.drawImage(0, 0, source);
	return result;
}
JAvatarImageProvider::JAvatarImageProvider()
	: QQuickImageProvider(QQuickImageProvider::Image)
{
}

QImage JAvatarImageProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
	QString userName = id;
	const int queryIndex = userName.indexOf(QLatin1Char('?'));
	if (queryIndex >= 0)
		userName = userName.left(queryIndex);
	QMutexLocker locker(&lock());
	const QImage image = images().value(userName);
	if (image.isNull())
	{
		QImage placeholder(1, 1, QImage::Format_ARGB32_Premultiplied);
		placeholder.fill(Qt::transparent);
		if (size != nullptr)
			*size = placeholder.size();
		return placeholder;
	}
	if (size != nullptr)
		*size = image.size();
	if (requestedSize.isEmpty() || !requestedSize.isValid())
		return image;
	if (requestedSize.width() >= image.width() && requestedSize.height() >= image.height())
		return image;
	return image.scaled(requestedSize, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

void JAvatarImageProvider::setImage(const QString &userName, const QImage &image)
{
	if (userName.isEmpty() || image.isNull())
		return;
	QMutexLocker locker(&lock());
	images().insert(userName, MakeRoundImage(image));
}

void JAvatarImageProvider::clear()
{
	QMutexLocker locker(&lock());
	images().clear();
}

QHash<QString, QImage> &JAvatarImageProvider::images()
{
	static QHash<QString, QImage> cache;
	return cache;
}

QMutex &JAvatarImageProvider::lock()
{
	static QMutex mutex;
	return mutex;
}
