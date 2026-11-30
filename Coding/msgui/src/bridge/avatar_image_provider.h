#pragma once

#include <QHash>
#include <QImage>
#include <QMutex>
#include <QQuickImageProvider>

class JAvatarImageProvider : public QQuickImageProvider
{
public:
	JAvatarImageProvider();

	QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

	static void setImage(const QString &userName, const QImage &image);
	static void clear();

private:
	static QHash<QString, QImage> &images();
	static QMutex &lock();
};
