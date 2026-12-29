#pragma once

#include "core/models/track.h"

#include <QImage>
#include <QString>

struct MetadataResult {
    Track track;
    QImage coverImage;
    bool ok = false;
    QString warning;
};

class LocalMetadataReader {
public:
    static constexpr qint64 kMaxTagReadBytes = 20LL * 1024LL * 1024LL; // 20 MB

    static bool isSupportedAudioFile(const QString &filePath);
    static QStringList supportedExtensions();
    static MetadataResult read(const QString &filePath, int folderId = -1);
    static QImage findExternalCover(const QString &audioFilePath);
    static QString decodeTextBytes(const QByteArray &bytes, int encodingByte = -1);
    static QString decodeGbkFallback(const QByteArray &bytes);
    static bool isValidStrictUtf8(const QByteArray &bytes);

private:
    static void parseMp3(QByteArrayView data, qint64 fileSize, MetadataResult &res);
    static void parseId3v1(QByteArrayView tail, MetadataResult &res);
    static void parseFlac(QByteArrayView data, MetadataResult &res);
    static void parseMp4(QByteArrayView data, MetadataResult &res);
    static void parseWav(QByteArrayView data, MetadataResult &res);
};
