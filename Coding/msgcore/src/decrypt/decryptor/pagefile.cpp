#include "decrypt/decryptor/pagefile.h"

#include <windows.h>

#include <openssl/evp.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QThread>

static constexpr int gs_openAttempts = 4;
static constexpr unsigned long gs_openRetryDelayMs = 60;
static constexpr int gs_keySize = 32;
static constexpr int gs_ivSize = 16;

static bool IsTransientOpenError(DWORD error)
{
	return error == ERROR_ACCESS_DENIED || error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION || error == ERROR_FILE_NOT_FOUND ||
	       error == ERROR_PATH_NOT_FOUND;
}

QByteArray Aes256CbcDecrypt(const QByteArray &key, const QByteArray &iv, const QByteArray &cipherText)
{
	if (cipherText.isEmpty())
		return QByteArray();
	if (key.size() != gs_keySize || iv.size() != gs_ivSize)
		return QByteArray();
	EVP_CIPHER_CTX *context = EVP_CIPHER_CTX_new();
	if (!context)
		return QByteArray();
	QByteArray plainBytes(cipherText.length() + 16, 0);
	int written = 0;
	int finalWritten = 0;
	const bool ok = EVP_DecryptInit_ex(context, EVP_aes_256_cbc(), nullptr, reinterpret_cast<const unsigned char *>(key.constData()),
	                                   reinterpret_cast<const unsigned char *>(iv.constData())) == 1 &&
	                EVP_CIPHER_CTX_set_padding(context, 0) == 1 &&
	                EVP_DecryptUpdate(context, reinterpret_cast<unsigned char *>(plainBytes.data()), &written,
	                                  reinterpret_cast<const unsigned char *>(cipherText.constData()), cipherText.size()) == 1 &&
	                EVP_DecryptFinal_ex(context, reinterpret_cast<unsigned char *>(plainBytes.data()) + written, &finalWritten) == 1;
	EVP_CIPHER_CTX_free(context);
	if (!ok)
		return QByteArray();
	plainBytes.resize(written + finalWritten);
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
