#include "core/metadata/localmetadatareader.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringConverter>
#include <QStringDecoder>
#include <algorithm>
#include <cstring>

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace {

quint32 readBE32(const uchar *p)
{
    return (quint32(p[0]) << 24) | (quint32(p[1]) << 16) | (quint32(p[2]) << 8) | quint32(p[3]);
}

quint64 readBE64(const uchar *p)
{
    return (quint64(readBE32(p)) << 32) | quint64(readBE32(p + 4));
}

quint32 readLE32(const uchar *p)
{
    return quint32(p[0]) | (quint32(p[1]) << 8) | (quint32(p[2]) << 16) | (quint32(p[3]) << 24);
}

quint16 readLE16(const uchar *p)
{
    return quint16(p[0]) | (quint16(p[1]) << 8);
}

quint32 readSynchsafe32(const uchar *p)
{
    return ((quint32(p[0]) & 0x7Fu) << 21)
        | ((quint32(p[1]) & 0x7Fu) << 14)
        | ((quint32(p[2]) & 0x7Fu) << 7)
        | (quint32(p[3]) & 0x7Fu);
}

QByteArray removeUnsync(const QByteArray &in)
{
    QByteArray out;
    out.reserve(in.size());
    for (int i = 0; i < in.size(); ++i) {
        const uchar b = static_cast<uchar>(in[i]);
        out.append(char(b));
        if (b == 0xFF && i + 1 < in.size() && static_cast<uchar>(in[i + 1]) == 0x00) {
            ++i;
        }
    }
    return out;
}

QString trimNulls(QString s)
{
    const int nul = s.indexOf(QChar('\0'));
    if (nul >= 0) {
        s = s.left(nul);
    }
    return s.trimmed();
}

int parseMp3Bitrate(int versionBits, int layerBits, int bitrateIdx)
{
    // Only handle common MPEG1 Layer III and MPEG2 Layer III tables
    static constexpr int kV1L3[16] = {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0};
    static constexpr int kV2L3[16] = {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0};
    if (bitrateIdx <= 0 || bitrateIdx >= 15) {
        return 0;
    }
    if (versionBits == 3 && layerBits == 1) {
        return kV1L3[bitrateIdx];
    }
    if ((versionBits == 2 || versionBits == 0) && layerBits == 1) {
        return kV2L3[bitrateIdx];
    }
    return 0;
}

} // namespace

QStringList LocalMetadataReader::supportedExtensions()
{
    return {
        QStringLiteral("mp3"), QStringLiteral("flac"), QStringLiteral("wav"), QStringLiteral("m4a"),
        QStringLiteral("aac"), QStringLiteral("ogg"), QStringLiteral("opus"), QStringLiteral("wma")
    };
}

bool LocalMetadataReader::isSupportedAudioFile(const QString &filePath)
{
    const QString ext = QFileInfo(filePath).suffix().toLower();
    return supportedExtensions().contains(ext);
}

bool LocalMetadataReader::isValidStrictUtf8(const QByteArray &bytes)
{
    const uchar *p = reinterpret_cast<const uchar *>(bytes.constData());
    int i = 0;
    const int n = bytes.size();
    while (i < n) {
        const uchar c = p[i];
        if (c <= 0x7F) {
            ++i;
        } else if ((c & 0xE0) == 0xC0) {
            if (i + 1 >= n || (p[i + 1] & 0xC0) != 0x80 || c < 0xC2) {
                return false;
            }
            i += 2;
        } else if ((c & 0xF0) == 0xE0) {
            if (i + 2 >= n || (p[i + 1] & 0xC0) != 0x80 || (p[i + 2] & 0xC0) != 0x80) {
                return false;
            }
            i += 3;
        } else if ((c & 0xF8) == 0xF0) {
            if (i + 3 >= n || (p[i + 1] & 0xC0) != 0x80 || (p[i + 2] & 0xC0) != 0x80
                || (p[i + 3] & 0xC0) != 0x80 || c > 0xF4) {
                return false;
            }
            i += 4;
        } else {
            return false;
        }
    }
    return true;
}

QString LocalMetadataReader::decodeGbkFallback(const QByteArray &bytes)
{
    if (bytes.isEmpty()) {
        return {};
    }
#ifdef Q_OS_WIN
    const int wlen = MultiByteToWideChar(936, 0, bytes.constData(), bytes.size(), nullptr, 0);
    if (wlen > 0) {
        QString out;
        out.resize(wlen);
        MultiByteToWideChar(936, 0, bytes.constData(), bytes.size(),
                            reinterpret_cast<wchar_t *>(out.data()), wlen);
        return trimNulls(out);
    }
#endif
    QStringDecoder dec(QStringDecoder::System);
    return trimNulls(dec.decode(bytes));
}

QString LocalMetadataReader::decodeTextBytes(const QByteArray &bytes, int encodingByte)
{
    if (bytes.isEmpty()) {
        return {};
    }
    // ID3v2 encoding byte: 0=ISO-8859-1/GBK legacy, 1=UTF-16 w/ BOM, 2=UTF-16BE, 3=UTF-8
    if (encodingByte == 1) {
        if (bytes.size() >= 2) {
            const uchar b0 = uchar(bytes[0]);
            const uchar b1 = uchar(bytes[1]);
            if (b0 == 0xFF && b1 == 0xFE) {
                QStringDecoder dec(QStringConverter::Utf16LE);
                return trimNulls(dec.decode(bytes.mid(2)));
            }
            if (b0 == 0xFE && b1 == 0xFF) {
                QStringDecoder dec(QStringConverter::Utf16BE);
                return trimNulls(dec.decode(bytes.mid(2)));
            }
        }
        QStringDecoder dec(QStringConverter::Utf16LE);
        return trimNulls(dec.decode(bytes));
    }
    if (encodingByte == 2) {
        QStringDecoder dec(QStringConverter::Utf16BE);
        return trimNulls(dec.decode(bytes));
    }
    if (encodingByte == 3) {
        return trimNulls(QString::fromUtf8(bytes));
    }
    if (encodingByte == 0) {
        // Legacy ID3v2 tags often contain GBK/GB18030 or UTF-8 mislabeled as Latin-1
        bool hasHighByte = false;
        for (char c : bytes) {
            if (uchar(c) >= 0x80) {
                hasHighByte = true;
                break;
            }
        }
        if (!hasHighByte) {
            return trimNulls(QString::fromLatin1(bytes));
        }
        if (isValidStrictUtf8(bytes)) {
            return trimNulls(QString::fromUtf8(bytes));
        }
        return decodeGbkFallback(bytes);
    }

    // Auto detect without encoding byte
    if (bytes.size() >= 2) {
        const uchar b0 = uchar(bytes[0]);
        const uchar b1 = uchar(bytes[1]);
        if (b0 == 0xFF && b1 == 0xFE) {
            QStringDecoder dec(QStringConverter::Utf16LE);
            return trimNulls(dec.decode(bytes.mid(2)));
        }
        if (b0 == 0xFE && b1 == 0xFF) {
            QStringDecoder dec(QStringConverter::Utf16BE);
            return trimNulls(dec.decode(bytes.mid(2)));
        }
    }
    if (isValidStrictUtf8(bytes)) {
        return trimNulls(QString::fromUtf8(bytes));
    }
    return decodeGbkFallback(bytes);
}

QImage LocalMetadataReader::findExternalCover(const QString &audioFilePath)
{
    const QFileInfo fi(audioFilePath);
    const QDir dir = fi.dir();
    const QString base = fi.completeBaseName();
    const QStringList exts = {
        QStringLiteral("jpg"), QStringLiteral("jpeg"), QStringLiteral("png"), QStringLiteral("webp")
    };
    QStringList candidates;
    for (const QString &e : exts) {
        candidates.append(dir.filePath(base + QLatin1Char('.') + e));
    }
    const QStringList commonNames = {
        QStringLiteral("cover"), QStringLiteral("folder"), QStringLiteral("front"), QStringLiteral("album")
    };
    for (const QString &n : commonNames) {
        for (const QString &e : exts) {
            candidates.append(dir.filePath(n + QLatin1Char('.') + e));
        }
    }
    for (const QString &cand : candidates) {
        if (QFileInfo::exists(cand)) {
            QImage img;
            if (img.load(cand) && !img.isNull()) {
                return img;
            }
        }
    }
    return {};
}

MetadataResult LocalMetadataReader::read(const QString &filePath, int folderId)
{
    MetadataResult res;
    QFileInfo fi(filePath);
    if (!fi.exists() || !fi.isFile()) {
        res.warning = QStringLiteral("文件不存在");
        return res;
    }

    const QString canonPath = fi.canonicalFilePath().isEmpty() ? fi.absoluteFilePath() : fi.canonicalFilePath();
    res.track.id = Track::makeLocalId(canonPath);
    res.track.folderId = folderId;
    res.track.sourceType = QStringLiteral("local");
    res.track.filePath = canonPath;
    res.track.addedAt = QDateTime::currentMSecsSinceEpoch();
    res.track.isMissing = false;

    QFile f(canonPath);
    if (!f.open(QIODevice::ReadOnly)) {
        res.warning = QStringLiteral("无权限读取音频文件");
        return res;
    }

    const qint64 fileSize = f.size();
    const qint64 readLen = std::min(fileSize, kMaxTagReadBytes);
    const QByteArray head = f.read(readLen);

    // Format magic sniffing + extension fallback
    const QString ext = fi.suffix().toLower();
    if (head.size() >= 4 && head.startsWith("fLaC")) {
        parseFlac(head, res);
    } else if (head.size() >= 12 && head.startsWith("RIFF") && head.mid(8, 4) == "WAVE") {
        parseWav(head, res);
    } else if (head.size() >= 12 && head.mid(4, 4) == "ftyp") {
        parseMp4(head, res);
    } else if (head.startsWith("ID3") || ext == QLatin1String("mp3")) {
        parseMp3(head, fileSize, res);
        if (fileSize >= 128 && (res.track.title.isEmpty() || res.track.artist.isEmpty())) {
            f.seek(fileSize - 128);
            const QByteArray tail = f.read(128);
            parseId3v1(tail, res);
        }
    } else if (ext == QLatin1String("flac")) {
        parseFlac(head, res);
    } else if (ext == QLatin1String("m4a") || ext == QLatin1String("mp4") || ext == QLatin1String("aac")) {
        parseMp4(head, res);
    } else if (ext == QLatin1String("wav")) {
        parseWav(head, res);
    }
    f.close();

    if (res.track.title.trimmed().isEmpty()) {
        res.track.title = fi.completeBaseName();
    }
    if (res.coverImage.isNull()) {
        res.coverImage = findExternalCover(canonPath);
    }
    res.ok = true;
    return res;
}

void LocalMetadataReader::parseMp3(QByteArrayView data, qint64 fileSize, MetadataResult &res)
{
    int audioOffset = 0;
    if (data.size() >= 10 && data.startsWith("ID3")) {
        const uchar *p = reinterpret_cast<const uchar *>(data.data());
        const int majorVer = p[3];
        const uchar flags = p[5];
        const quint32 tagSize = readSynchsafe32(p + 6);
        const int tagEnd = std::min(int(data.size()), int(10 + tagSize));
        audioOffset = tagEnd;

        int pos = 10;
        if ((flags & 0x40) && pos + 4 <= tagEnd) {
            const quint32 extSize = (majorVer == 4)
                ? readSynchsafe32(reinterpret_cast<const uchar *>(data.data() + pos))
                : readBE32(reinterpret_cast<const uchar *>(data.data() + pos));
            pos += (majorVer == 4) ? int(extSize) : int(extSize + 4);
        }

        const bool globalUnsync = (flags & 0x80) != 0;
        while (pos + 10 <= tagEnd) {
            const uchar *fp = reinterpret_cast<const uchar *>(data.data() + pos);
            if (fp[0] == 0) {
                break;
            }
            const QByteArray frameId(reinterpret_cast<const char *>(fp), 4);
            quint32 frameSize = (majorVer == 4) ? readSynchsafe32(fp + 4) : readBE32(fp + 4);
            const quint16 frameFlags = (quint16(fp[8]) << 8) | fp[9];
            pos += 10;
            if (frameSize == 0 || pos + qint64(frameSize) > tagEnd) {
                res.warning = QStringLiteral("E1201：音频标签损坏，已使用文件名显示");
                break;
            }
            QByteArray payload(data.data() + pos, int(frameSize));
            pos += int(frameSize);
            if (globalUnsync || (majorVer == 4 && (frameFlags & 0x0002))) {
                payload = removeUnsync(payload);
            }
            if (payload.isEmpty()) {
                continue;
            }

            if (frameId == "TIT2" || frameId == "TPE1" || frameId == "TALB" || frameId == "TLEN") {
                const int enc = uchar(payload[0]);
                const QString text = decodeTextBytes(payload.mid(1), enc);
                if (frameId == "TIT2" && !text.isEmpty()) {
                    res.track.title = text;
                } else if (frameId == "TPE1" && !text.isEmpty()) {
                    res.track.artist = text;
                } else if (frameId == "TALB" && !text.isEmpty()) {
                    res.track.album = text;
                } else if (frameId == "TLEN") {
                    bool ok = false;
                    const int ms = text.toInt(&ok);
                    if (ok && ms > 0) {
                        res.track.durationMs = ms;
                    }
                }
            } else if (frameId == "APIC" && res.coverImage.isNull() && payload.size() > 4) {
                const int enc = uchar(payload[0]);
                int i = 1;
                const int mimeEnd = payload.indexOf('\0', i);
                if (mimeEnd < 0) {
                    continue;
                }
                i = mimeEnd + 1;
                if (i >= payload.size()) {
                    continue;
                }
                ++i; // picture type
                // skip description
                if (enc == 1 || enc == 2) {
                    while (i + 1 < payload.size()) {
                        if (payload[i] == '\0' && payload[i + 1] == '\0') {
                            i += 2;
                            break;
                        }
                        i += 2;
                    }
                } else {
                    const int descEnd = payload.indexOf('\0', i);
                    if (descEnd < 0) {
                        continue;
                    }
                    i = descEnd + 1;
                }
                if (i < payload.size()) {
                    const QByteArray imgBytes = payload.mid(i);
                    QImage img;
                    if (img.loadFromData(imgBytes) && !img.isNull()) {
                        res.coverImage = img;
                        res.track.hasEmbeddedCover = true;
                    }
                }
            }
        }
    }

    // Rough duration estimation from first valid MP3 frame if TLEN missing
    if (res.track.durationMs <= 0 && fileSize > audioOffset + 4) {
        const uchar *p = reinterpret_cast<const uchar *>(data.data());
        const int limit = std::min(int(data.size()) - 4, audioOffset + 8192);
        for (int i = audioOffset; i < limit; ++i) {
            if (p[i] == 0xFF && (p[i + 1] & 0xE0) == 0xE0) {
                const int versionBits = (p[i + 1] >> 3) & 0x03;
                const int layerBits = (p[i + 1] >> 1) & 0x03;
                const int bitrateIdx = (p[i + 2] >> 4) & 0x0F;
                const int kbps = parseMp3Bitrate(versionBits, layerBits, bitrateIdx);
                if (kbps > 0) {
                    const qint64 audioBytes = fileSize - audioOffset;
                    res.track.durationMs = int((audioBytes * 8) / kbps);
                    break;
                }
            }
        }
    }
}

void LocalMetadataReader::parseId3v1(QByteArrayView tail, MetadataResult &res)
{
    if (tail.size() != 128 || !tail.startsWith("TAG")) {
        return;
    }
    if (res.track.title.trimmed().isEmpty()) {
        res.track.title = decodeTextBytes(QByteArray(tail.data() + 3, 30), 0);
    }
    if (res.track.artist.trimmed().isEmpty()) {
        res.track.artist = decodeTextBytes(QByteArray(tail.data() + 33, 30), 0);
    }
    if (res.track.album.trimmed().isEmpty()) {
        res.track.album = decodeTextBytes(QByteArray(tail.data() + 63, 30), 0);
    }
}

void LocalMetadataReader::parseFlac(QByteArrayView data, MetadataResult &res)
{
    if (data.size() < 8 || !data.startsWith("fLaC")) {
        return;
    }
    int pos = 4;
    const uchar *base = reinterpret_cast<const uchar *>(data.data());
    while (pos + 4 <= data.size()) {
        const uchar hdr = base[pos];
        const bool isLast = (hdr & 0x80) != 0;
        const int blockType = hdr & 0x7F;
        const quint32 len = (quint32(base[pos + 1]) << 16)
            | (quint32(base[pos + 2]) << 8) | quint32(base[pos + 3]);
        pos += 4;
        if (pos + qint64(len) > data.size()) {
            break;
        }
        const uchar *bp = base + pos;
        if (blockType == 0 && len >= 18) {
            // STREAMINFO
            const quint32 sampleRate = (quint32(bp[10]) << 12)
                | (quint32(bp[11]) << 4) | (quint32(bp[12]) >> 4);
            const quint64 totalSamples = (quint64(bp[13] & 0x0F) << 32)
                | (quint64(bp[14]) << 24) | (quint64(bp[15]) << 16)
                | (quint64(bp[16]) << 8) | quint64(bp[17]);
            if (sampleRate > 0 && totalSamples > 0) {
                res.track.durationMs = int((totalSamples * 1000ULL) / sampleRate);
            }
        } else if (blockType == 4 && len >= 8) {
            // VORBIS_COMMENT
            int p = 0;
            const quint32 vendorLen = readLE32(bp + p);
            p += 4 + int(vendorLen);
            if (p + 4 <= int(len)) {
                const quint32 count = readLE32(bp + p);
                p += 4;
                for (quint32 i = 0; i < count && p + 4 <= int(len); ++i) {
                    const quint32 clen = readLE32(bp + p);
                    p += 4;
                    if (p + qint64(clen) > int(len)) {
                        break;
                    }
                    const QByteArray comment(reinterpret_cast<const char *>(bp + p), int(clen));
                    p += int(clen);
                    const int eq = comment.indexOf('=');
                    if (eq <= 0) {
                        continue;
                    }
                    const QByteArray key = comment.left(eq).toUpper();
                    const QString val = QString::fromUtf8(comment.mid(eq + 1)).trimmed();
                    if (key == "TITLE") {
                        res.track.title = val;
                    } else if (key == "ARTIST") {
                        res.track.artist = val;
                    } else if (key == "ALBUM") {
                        res.track.album = val;
                    }
                }
            }
        } else if (blockType == 6 && res.coverImage.isNull() && len >= 32) {
            // PICTURE
            int p = 4; // skip picture type
            const quint32 mimeLen = readBE32(bp + p);
            p += 4 + int(mimeLen);
            if (p + 4 > int(len)) {
                break;
            }
            const quint32 descLen = readBE32(bp + p);
            p += 4 + int(descLen) + 16; // skip width/height/depth/colors
            if (p + 4 <= int(len)) {
                const quint32 imgLen = readBE32(bp + p);
                p += 4;
                if (p + qint64(imgLen) <= int(len)) {
                    QImage img;
                    if (img.loadFromData(QByteArray(reinterpret_cast<const char *>(bp + p), int(imgLen)))) {
                        res.coverImage = img;
                        res.track.hasEmbeddedCover = true;
                    }
                }
            }
        }
        pos += int(len);
        if (isLast) {
            break;
        }
    }
}

void LocalMetadataReader::parseMp4(QByteArrayView data, MetadataResult &res)
{
    const uchar *base = reinterpret_cast<const uchar *>(data.data());
    const qint64 total = data.size();

    auto parseAtoms = [&](auto &&self, qint64 start, qint64 end) -> void {
        qint64 pos = start;
        while (pos + 8 <= end) {
            quint64 size = readBE32(base + pos);
            const QByteArray type(reinterpret_cast<const char *>(base + pos + 4), 4);
            qint64 hdrSize = 8;
            if (size == 1) {
                if (pos + 16 > end) {
                    break;
                }
                size = readBE64(base + pos + 8);
                hdrSize = 16;
            } else if (size == 0) {
                size = quint64(end - pos);
            }
            if (size < quint64(hdrSize) || pos + qint64(size) > end) {
                break;
            }
            const qint64 payloadStart = pos + hdrSize;
            const qint64 atomEnd = pos + qint64(size);

            if (type == "moov" || type == "udta" || type == "ilst" || type == "trak" || type == "mdia") {
                self(self, payloadStart, atomEnd);
            } else if (type == "meta") {
                if (payloadStart + 4 <= atomEnd) {
                    self(self, payloadStart + 4, atomEnd);
                }
            } else if (type == "mvhd" && payloadStart + 24 <= atomEnd) {
                const uchar ver = base[payloadStart];
                if (ver == 0 && payloadStart + 20 <= atomEnd) {
                    const quint32 timescale = readBE32(base + payloadStart + 12);
                    const quint32 duration = readBE32(base + payloadStart + 16);
                    if (timescale > 0 && duration > 0) {
                        res.track.durationMs = int((quint64(duration) * 1000ULL) / timescale);
                    }
                } else if (ver == 1 && payloadStart + 32 <= atomEnd) {
                    const quint32 timescale = readBE32(base + payloadStart + 20);
                    const quint64 duration = readBE64(base + payloadStart + 24);
                    if (timescale > 0 && duration > 0) {
                        res.track.durationMs = int((duration * 1000ULL) / timescale);
                    }
                }
            } else if (type == "\xA9" "nam" || type == "\xA9" "ART" || type == "\xA9" "alb" || type == "covr") {
                qint64 dp = payloadStart;
                while (dp + 16 <= atomEnd) {
                    const quint32 dsize = readBE32(base + dp);
                    const QByteArray dtype(reinterpret_cast<const char *>(base + dp + 4), 4);
                    if (dsize < 16 || dp + dsize > atomEnd) {
                        break;
                    }
                    if (dtype == "data") {
                        const QByteArray val(reinterpret_cast<const char *>(base + dp + 16), int(dsize) - 16);
                        if (type == "\xA9" "nam") {
                            res.track.title = QString::fromUtf8(val).trimmed();
                        } else if (type == "\xA9" "ART") {
                            res.track.artist = QString::fromUtf8(val).trimmed();
                        } else if (type == "\xA9" "alb") {
                            res.track.album = QString::fromUtf8(val).trimmed();
                        } else if (type == "covr" && res.coverImage.isNull()) {
                            QImage img;
                            if (img.loadFromData(val) && !img.isNull()) {
                                res.coverImage = img;
                                res.track.hasEmbeddedCover = true;
                            }
                        }
                    }
                    dp += dsize;
                }
            }
            pos = atomEnd;
        }
    };

    parseAtoms(parseAtoms, 0, total);
}

void LocalMetadataReader::parseWav(QByteArrayView data, MetadataResult &res)
{
    if (data.size() < 12) {
        return;
    }
    const uchar *base = reinterpret_cast<const uchar *>(data.data());
    quint32 byteRate = 0;
    quint32 dataSize = 0;
    int pos = 12;
    while (pos + 8 <= data.size()) {
        const QByteArray id(reinterpret_cast<const char *>(base + pos), 4);
        const quint32 sz = readLE32(base + pos + 4);
        pos += 8;
        if (pos + qint64(sz) > data.size()) {
            break;
        }
        if (id == "fmt " && sz >= 16) {
            byteRate = readLE32(base + pos + 8);
        } else if (id == "data") {
            dataSize = sz;
        } else if (id == "LIST" && sz >= 4 && std::memcmp(base + pos, "INFO", 4) == 0) {
            int lp = pos + 4;
            const int end = pos + int(sz);
            while (lp + 8 <= end) {
                const QByteArray sid(reinterpret_cast<const char *>(base + lp), 4);
                const quint32 ssz = readLE32(base + lp + 4);
                lp += 8;
                if (lp + qint64(ssz) > end) {
                    break;
                }
                const QString val = decodeTextBytes(QByteArray(reinterpret_cast<const char *>(base + lp), int(ssz)));
                if (sid == "INAM" && !val.isEmpty()) {
                    res.track.title = val;
                } else if (sid == "IART" && !val.isEmpty()) {
                    res.track.artist = val;
                } else if (sid == "IPRD" && !val.isEmpty()) {
                    res.track.album = val;
                }
                lp += int(ssz) + (ssz & 1);
            }
        }
        pos += int(sz) + (sz & 1);
    }
    if (byteRate > 0 && dataSize > 0) {
        res.track.durationMs = int((quint64(dataSize) * 1000ULL) / byteRate);
    }
}
