#pragma once

#include <QByteArray>
#include <QString>

class QFile;

inline constexpr char SqliteHeaderHex[] = "53514c69746520666f726d6174203300";

QByteArray Aes256CbcDecrypt(const QByteArray &key, const QByteArray &iv, const QByteArray &cipherText);
bool OpenOutputFile(QFile &file, const QString &outputPath, QString *errorMessage);
