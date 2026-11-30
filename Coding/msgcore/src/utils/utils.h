#pragma once

#include <QByteArray>
#include <QFile>
#include <QString>

struct evp_cipher_ctx_st;

namespace utils
{
inline constexpr char SqliteHeaderHex[] = "53514c69746520666f726d6174203300";

QByteArray Aes256CbcDecrypt(const QByteArray &key, const QByteArray &iv, const QByteArray &cipherText);
bool OpenOutputFile(QFile &file, const QString &outputPath, QString *errorMessage);

class JAesCbcDecryptor
{
public:
	JAesCbcDecryptor();
	~JAesCbcDecryptor();

	JAesCbcDecryptor(const JAesCbcDecryptor &) = delete;
	JAesCbcDecryptor &operator=(const JAesCbcDecryptor &) = delete;

	bool setKey(const QByteArray &key);
	bool decrypt(const uchar *iv, const uchar *cipherText, int length, uchar *plainText);

private:
	evp_cipher_ctx_st *m_context = nullptr;
};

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
}