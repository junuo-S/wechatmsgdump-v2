#include "decrypt/hook/pageprobe.h"

#include <cstring>

#include "decrypt/decryptor/wechat4page.h"

static constexpr int gs_keySize = 32;
static constexpr int gs_blockSize = 16;

JPageProbe::JPageProbe()
    : m_cipher(EVP_CIPHER_CTX_new())
{
}

JPageProbe::~JPageProbe()
{
	if (m_cipher != nullptr)
		EVP_CIPHER_CTX_free(m_cipher);
}

bool JPageProbe::matches(const QByteArray &page, const QByteArray &key)
{
	if (m_cipher == nullptr || page.size() != wechat4page::PageSize || key.size() != gs_keySize)
		return false;
	const auto *iv = reinterpret_cast<const unsigned char *>(page.constData() + wechat4page::IvOffset);
	const auto *cipherText = reinterpret_cast<const unsigned char *>(page.constData() + wechat4page::SaltSize);
	const auto *keyBytes = reinterpret_cast<const unsigned char *>(key.constData());
	if (EVP_DecryptInit_ex(m_cipher, EVP_aes_256_cbc(), nullptr, keyBytes, iv) != 1)
		return false;
	if (EVP_CIPHER_CTX_set_padding(m_cipher, 0) != 1)
		return false;
	unsigned char plain[gs_blockSize]{};
	int written = 0;
	if (EVP_DecryptUpdate(m_cipher, plain, &written, cipherText, gs_blockSize) != 1 || written != gs_blockSize)
		return false;
	return std::memcmp(plain, wechat4page::Header, sizeof(wechat4page::Header)) == 0;
}
