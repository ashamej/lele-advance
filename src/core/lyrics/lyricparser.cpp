#include "core/lyrics/lyricparser.h"

#include "core/metadata/localmetadatareader.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringConverter>
#include <QStringDecoder>
#include <algorithm>

QString LyricParser::findLocalLyricFile(const QString &audioFilePath)
{
    const QFileInfo fi(audioFilePath);
    if (!fi.exists()) {
        return {};
    }
    const QDir dir = fi.dir();
    const QString base = fi.completeBaseName();
    const QString lower = dir.filePath(base + QStringLiteral(".lrc"));
    if (QFileInfo::exists(lower)) {
        return lower;
    }
    const QString upper = dir.filePath(base + QStringLiteral(".LRC"));
    if (QFileInfo::exists(upper)) {
        return upper;
    }
    return {};
}

QString LyricParser::loadTextWithAutoEncoding(const QString &filePath, QString &outEncoding)
{
    outEncoding.clear();
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray raw = f.readAll();
    f.close();
    if (raw.isEmpty()) {
        return {};
    }

    if (raw.size() >= 2) {
        const uchar b0 = uchar(raw[0]);
        const uchar b1 = uchar(raw[1]);
        if (b0 == 0xFF && b1 == 0xFE) {
            outEncoding = QStringLiteral("UTF-16LE");
            QStringDecoder dec(QStringConverter::Utf16LE);
            return dec.decode(raw.mid(2));
        }
        if (b0 == 0xFE && b1 == 0xFF) {
            outEncoding = QStringLiteral("UTF-16BE");
            QStringDecoder dec(QStringConverter::Utf16BE);
            return dec.decode(raw.mid(2));
        }
    }

    QByteArray body = raw;
    bool hasUtf8Bom = false;
    if (body.size() >= 3 && uchar(body[0]) == 0xEF && uchar(body[1]) == 0xBB && uchar(body[2]) == 0xBF) {
        body = body.mid(3);
        hasUtf8Bom = true;
    }

    if (LocalMetadataReader::isValidStrictUtf8(body)) {
        outEncoding = hasUtf8Bom ? QStringLiteral("UTF-8 BOM") : QStringLiteral("UTF-8");
        return QString::fromUtf8(body);
    }

    outEncoding = QStringLiteral("GBK/GB18030");
    return LocalMetadataReader::decodeGbkFallback(body);
}

LyricParseResult LyricParser::parseText(const QString &content, int extraOffsetMs)
{
    LyricParseResult res;
    if (content.trimmed().isEmpty()) {
        res.errorMessage = QStringLiteral("E3102：所选歌词文件为空或编码无法识别");
        return res;
    }

    static const QRegularExpression offsetRe(QStringLiteral(R"(\[offset:\s*([+-]?\d+)\s*\])"),
                                             QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression timeRe(QStringLiteral(R"(\[(\d{1,2}):(\d{1,2})(?:[:\.](\d{1,3}))?\])"));

    int fileOffsetMs = 0;
    const QStringList rawLines = content.split(QRegularExpression(QStringLiteral(R"(\r\n|\n|\r)")));
    for (const QString &line : rawLines) {
        const auto om = offsetRe.match(line);
        if (om.hasMatch()) {
            fileOffsetMs = om.captured(1).toInt();
        }
    }

    const int totalOffset = fileOffsetMs + extraOffsetMs;
    res.offsetMs = totalOffset;

    for (const QString &line : rawLines) {
        auto it = timeRe.globalMatch(line);
        QVector<int> timestamps;
        while (it.hasNext()) {
            const auto m = it.next();
            const int minutes = m.captured(1).toInt();
            const int seconds = m.captured(2).toInt();
            int millis = 0;
            const QString frac = m.captured(3);
            if (!frac.isEmpty()) {
                if (frac.size() == 1) {
                    millis = frac.toInt() * 100;
                } else if (frac.size() == 2) {
                    millis = frac.toInt() * 10;
                } else {
                    millis = frac.left(3).toInt();
                }
            }
            const int rawMs = minutes * 60000 + seconds * 1000 + millis + totalOffset;
            timestamps.append(std::max(0, rawMs));
        }
        if (timestamps.isEmpty()) {
            continue;
        }
        QString text = line;
        text.remove(timeRe);
        text = text.trimmed();
        if (text.isEmpty()) {
            continue;
        }
        for (int ts : timestamps) {
            res.lines.append({ts, text});
        }
    }

    std::stable_sort(res.lines.begin(), res.lines.end(), [](const LyricLine &a, const LyricLine &b) {
        return a.timeMs < b.timeMs;
    });

    res.found = !res.lines.isEmpty();
    if (!res.found) {
        res.errorMessage = QStringLiteral("E3101：暂无可显示的同步歌词");
    }
    return res;
}

LyricParseResult LyricParser::loadFromFile(const QString &lrcFilePath, int extraOffsetMs)
{
    QString encoding;
    const QString text = loadTextWithAutoEncoding(lrcFilePath, encoding);
    LyricParseResult res = parseText(text, extraOffsetMs);
    res.sourcePath = lrcFilePath;
    res.encoding = encoding;
    return res;
}

LyricParseResult LyricParser::loadForAudio(const QString &audioFilePath, int extraOffsetMs)
{
    const QString lrcPath = findLocalLyricFile(audioFilePath);
    if (lrcPath.isEmpty()) {
        LyricParseResult empty;
        empty.errorMessage = QStringLiteral("E3101：暂无可显示的同步歌词");
        return empty;
    }
    return loadFromFile(lrcPath, extraOffsetMs);
}

int LyricParser::findActiveLineIndex(const QVector<LyricLine> &lines, qint64 positionMs)
{
    if (lines.isEmpty()) {
        return -1;
    }
    if (positionMs < lines.first().timeMs) {
        return -1;
    }
    int lo = 0;
    int hi = lines.size() - 1;
    int ans = -1;
    while (lo <= hi) {
        const int mid = lo + (hi - lo) / 2;
        if (lines[mid].timeMs <= positionMs) {
            ans = mid;
            lo = mid + 1;
        } else {
            hi = mid - 1;
        }
    }
    return ans;
}
