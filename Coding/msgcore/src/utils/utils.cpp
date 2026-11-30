#include "utils/utils.h"

#include <windows.h>

#include <openssl/evp.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QThread>

namespace utils
{
namespace
{
constexpr int gs_openAttempts = 4;
constexpr unsigned long gs_openRetryDelayMs = 60;
constexpr int gs_keySize = 32;
constexpr int gs_ivSize = 16;

bool IsTransientOpenError(DWORD error)
{
	return error == ERROR_ACCESS_DENIED || error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION || error == ERROR_FILE_NOT_FOUND ||
	       error == ERROR_PATH_NOT_FOUND;
}
}

JAesCbcDecryptor::JAesCbcDecryptor()
	: m_context(EVP_CIPHER_CTX_new())
{
}

JAesCbcDecryptor::~JAesCbcDecryptor()
{
	if (m_context != nullptr)
		EVP_CIPHER_CTX_free(m_context);
}

bool JAesCbcDecryptor::setKey(const QByteArray &key)
{
	if (m_context == nullptr || key.size() != gs_keySize)
		return false;
	if (EVP_DecryptInit_ex(m_context, EVP_aes_256_cbc(), nullptr, reinterpret_cast<const unsigned char *>(key.constData()), nullptr) != 1)
		return false;
	return EVP_CIPHER_CTX_set_padding(m_context, 0) == 1;
}

bool JAesCbcDecryptor::decrypt(const uchar *iv, const uchar *cipherText, int length, uchar *plainText)
{
	if (m_context == nullptr || iv == nullptr || cipherText == nullptr || plainText == nullptr || length <= 0)
		return false;
	if (EVP_DecryptInit_ex(m_context, nullptr, nullptr, nullptr, iv) != 1)
		return false;
	int written = 0;
	if (EVP_DecryptUpdate(m_context, plainText, &written, cipherText, length) != 1)
		return false;
	int finalWritten = 0;
	if (EVP_DecryptFinal_ex(m_context, plainText + written, &finalWritten) != 1)
		return false;
	return written + finalWritten == length;
}

QByteArray Aes256CbcDecrypt(const QByteArray &key, const QByteArray &iv, const QByteArray &cipherText)
{
	if (cipherText.isEmpty())
		return QByteArray();
	if (key.size() != gs_keySize || iv.size() != gs_ivSize)
		return QByteArray();
	JAesCbcDecryptor decryptor;
	if (!decryptor.setKey(key))
		return QByteArray();
	QByteArray plainBytes(cipherText.length() + 16, 0);
	if (!decryptor.decrypt(reinterpret_cast<const uchar *>(iv.constData()), reinterpret_cast<const uchar *>(cipherText.constData()), cipherText.size(),
	                       reinterpret_cast<uchar *>(plainBytes.data())))
		return QByteArray();
	plainBytes.resize(cipherText.length());
	return plainBytes;
}

bool OpenOutputFile(QFile &file, const QString &outputPath, QString *errorMessage)
{
	const QString directory = QFileInfo(outputPath).absolutePath();
	QDir().mkpath(directory);
	DWORD error = 0;
	for (int attempt = 0; attempt < gs_openAttempts; ++attempt)
	{
		if (file.open(QIODevice::WriteOnly))
			return true;
		error = GetLastError();
		if (attempt + 1 == gs_openAttempts || !IsTransientOpenError(error))
			break;
		QDir().mkpath(directory);
		QThread::msleep(gs_openRetryDelayMs);
	}
	if (errorMessage)
	{
		const QString reason = file.errorString().isEmpty() ? QStringLiteral("unknown") : file.errorString();
		*errorMessage = QStringLiteral("cannot create output file (%1, Windows error %2)").arg(reason).arg(error);
	}
	return false;
}

JFileMapper::~JFileMapper()
{
	if (m_data != nullptr)
	{
		m_file.unmap(m_data);
		m_data = nullptr;
	}
}

bool JFileMapper::open(const QString &sourcePath, QString *errorMessage)
{
	if (!QFileInfo::exists(sourcePath))
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("cannot open source file");
		return false;
	}
	m_file.setFileName(sourcePath);
	if (!m_file.open(QIODevice::ReadOnly))
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("cannot open source file");
		return false;
	}
	m_size = m_file.size();
	m_data = m_file.map(0, m_size);
	m_file.close();
	if (m_data == nullptr)
	{
		if (errorMessage)
			*errorMessage = QStringLiteral("cannot map source file");
		return false;
	}
	return true;
}

const uchar *JFileMapper::data() const
{
	return m_data;
}

qint64 JFileMapper::size() const
{
	return m_size;
}
}