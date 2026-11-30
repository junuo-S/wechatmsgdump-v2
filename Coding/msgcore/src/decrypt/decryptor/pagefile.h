#pragma once

#include <QByteArray>
#include <QFile>
#include <QString>

inline constexpr char SqliteHeaderHex[] = "53514c69746520666f726d6174203300";

QByteArray Aes256CbcDecrypt(const QByteArray &key, const QByteArray &iv, const QByteArray &cipherText);
bool OpenOutputFile(QFile &file, const QString &outputPath, QString *errorMessage);

class JFileMapper
{
public:
	JFileMapper() = default;
	~JFileMapper();

	JFileMapper(const JFileMapper &) = delete;
	JFileMapper &operator=(const JFileMapper &) = delete;

	bool open(const QString &sourcePath, QString *errorMessage);
	const uchar *data() const;
	qint64 size() const;

private:
	QFile m_file;
	uchar *m_data = nullptr;
	qint64 m_size = 0;
};