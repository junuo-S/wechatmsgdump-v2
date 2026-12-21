#pragma once

#include <QString>

struct JEmojiAsset
{
	QString id;
	QString image;
	QString asset;
};

struct JEmojiSegment
{
	QString text;
	QString id;
	QString asset;

	bool isEmoji() const { return !id.isEmpty(); }
};
