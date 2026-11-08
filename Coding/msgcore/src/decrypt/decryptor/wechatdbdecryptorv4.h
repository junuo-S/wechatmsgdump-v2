#pragma once

#include "decrypt/decryptor/abstractwechatdbdecryptor.h"

class JWeChatDBDecryptorV4 final : public AbstractWeChatDBDecryptor
{
public:
	bool decryptFile(const QString &sourcePath, const QString &outputPath, const QByteArray &key, QString *errorMessage = nullptr) const override;
};
