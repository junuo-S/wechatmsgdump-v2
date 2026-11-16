#pragma once

#include <openssl/evp.h>

#include <QByteArray>

class JPageProbe
{
public:
	JPageProbe();
	~JPageProbe();
	JPageProbe(const JPageProbe &) = delete;
	JPageProbe &operator=(const JPageProbe &) = delete;
	bool matches(const QByteArray &page, const QByteArray &key);

private:
	EVP_CIPHER_CTX *m_cipher = nullptr;
};
