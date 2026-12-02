#include "avatar_image_provider.h"

#include "junuobase/qt_gui.h"

#include <QMutexLocker>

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
	images().insert(userName, junuo::qt::image::Avatar(image));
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
