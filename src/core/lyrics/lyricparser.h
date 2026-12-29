#pragma once

#include <QString>
#include <QVector>

struct LyricLine {
    int timeMs = 0;
    QString text;
};

struct LyricParseResult {
    QVector<LyricLine> lines;
    QString sourcePath;
    QString encoding;
    int offsetMs = 0;
    bool found = false;
    QString errorMessage;
};

class LyricParser {
public:
    static QString findLocalLyricFile(const QString &audioFilePath);
    static QString loadTextWithAutoEncoding(const QString &filePath, QString &outEncoding);
    static LyricParseResult parseText(const QString &content, int extraOffsetMs = 0);
    static LyricParseResult loadForAudio(const QString &audioFilePath, int extraOffsetMs = 0);
    static LyricParseResult loadFromFile(const QString &lrcFilePath, int extraOffsetMs = 0);
    static int findActiveLineIndex(const QVector<LyricLine> &lines, qint64 positionMs);
};
