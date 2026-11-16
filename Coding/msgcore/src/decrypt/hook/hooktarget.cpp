#include "decrypt/hook/hooktarget.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

static constexpr int gs_patchSize = 14;

static QByteArray DefaultPrologue()
{
	return QByteArray::fromHex("4883EC0848C7C0FFFFFFFF4885C9");
}

static std::optional<std::uint64_t> ParseOffset(const QJsonValue &value)
{
	if (value.isString())
	{
		bool ok = false;
		const std::uint64_t offset = value.toString().toULongLong(&ok, 0);
		if (ok && offset != 0)
			return offset;
		return std::nullopt;
	}
	if (value.isDouble())
	{
		const double offset = value.toDouble();
		if (offset >= 1.0 && offset <= 9007199254740991.0)
			return static_cast<std::uint64_t>(offset);
	}
	return std::nullopt;
}

std::optional<JHookTarget> JHookTargetResolver::resolve(const QString &versionText)
{
	if (versionText.isEmpty())
		return std::nullopt;
	QFile file(QStringLiteral(":/configs/offsetv4.json"));
	if (!file.open(QIODevice::ReadOnly))
		return std::nullopt;
	const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();
	const QJsonValue entry = root.value(versionText);
	if (!entry.isObject())
		return std::nullopt;
	const QJsonObject object = entry.toObject();
	const std::optional<std::uint64_t> offset = ParseOffset(object.value(QStringLiteral("aes_set_encrypt_key")));
	if (!offset)
		return std::nullopt;
	JHookTarget target;
	target.aesRva = *offset;
	target.prologue = DefaultPrologue();
	const QJsonValue prologue = object.value(QStringLiteral("prologue"));
	if (prologue.isString())
	{
		const QByteArray custom = QByteArray::fromHex(prologue.toString().toLatin1());
		if (custom.size() == gs_patchSize)
			target.prologue = custom;
	}
	return target;
}
