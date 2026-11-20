#include "Zip.h"

#include "OsaiFormat.h"

#include <QRegularExpression>
#include <QSet>
#include <QtEndian>
#include <array>

namespace ligt {

namespace {

const std::array<quint32, 256> &crcTable()
{
    static const std::array<quint32, 256> table = [] {
        std::array<quint32, 256> t{};
        for (quint32 i = 0; i < 256; ++i) {
            quint32 c = i;
            for (int k = 0; k < 8; ++k)
                c = (c & 1) ? 0xEDB88320U ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        return t;
    }();
    return table;
}

void put16(QByteArray &b, quint16 v)
{
    char d[2];
    qToLittleEndian(v, d);
    b.append(d, 2);
}
void put32(QByteArray &b, quint32 v)
{
    char d[4];
    qToLittleEndian(v, d);
    b.append(d, 4);
}

// Date DOS fixe : 1er janvier 2026, 00:00 (paquets reproductibles).
constexpr quint16 kDosDate = quint16(((2026 - 1980) << 9) | (1 << 5) | 1);
constexpr quint16 kDosTime = 0;
constexpr quint16 kMadeBy = 0x031E;          // Unix, ZIP 3.0
constexpr quint32 kRegularFile = 0100644U << 16;

// ---- Inflate -------------------------------------------------------------
struct BitReader {
    const uchar *data;
    qsizetype size;
    qsizetype pos = 0;
    quint32 buf = 0;
    int cnt = 0;
    bool overrun = false;

    int bits(int need)
    {
        quint32 v = buf;
        while (cnt < need) {
            if (pos >= size) {
                overrun = true;
                return 0;
            }
            v |= quint32(data[pos++]) << cnt;
            cnt += 8;
        }
        buf = v >> need;
        cnt -= need;
        return int(v & ((1U << need) - 1U));
    }
};

struct Huffman {
    std::array<short, 16> count{};
    std::array<short, 288> symbol{};
};

// Construit un code canonique ; renvoie faux si les longueurs sont incohérentes.
bool buildHuffman(Huffman &h, const short *lengths, int n)
{
    h.count.fill(0);
    for (int s = 0; s < n; ++s)
        h.count[size_t(lengths[s])]++;
    if (h.count[0] == n)
        return true; // code vide (autorisé pour les distances)
    int left = 1;
    for (int len = 1; len < 16; ++len) {
        left <<= 1;
        left -= h.count[size_t(len)];
        if (left < 0)
            return false;
    }
    std::array<short, 16> offs{};
    for (int len = 1; len < 15; ++len)
        offs[size_t(len + 1)] = short(offs[size_t(len)] + h.count[size_t(len)]);
    for (int s = 0; s < n; ++s)
        if (lengths[s] != 0)
            h.symbol[size_t(offs[size_t(lengths[s])]++)] = short(s);
    return true;
}

int decodeSymbol(BitReader &br, const Huffman &h)
{
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; ++len) {
        code |= br.bits(1);
        if (br.overrun)
            return -1;
        const int count = h.count[size_t(len)];
        if (code - count < first)
            return h.symbol[size_t(index + (code - first))];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -1;
}

const short kLenBase[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
const short kLenExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
const short kDistBase[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
const short kDistExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

bool inflateCodes(BitReader &br, QByteArray &out, const Huffman &lit, const Huffman &dist, quint64 expected, QString &err)
{
    while (true) {
        const int sym = decodeSymbol(br, lit);
        if (sym < 0) {
            err = QStringLiteral("code Huffman invalide");
            return false;
        }
        if (sym < 256) {
            if (quint64(out.size()) >= expected) {
                err = QStringLiteral("données plus longues que la taille annoncée");
                return false;
            }
            out.append(char(sym));
        } else if (sym == 256) {
            return true;
        } else {
            const int li = sym - 257;
            if (li >= 29) {
                err = QStringLiteral("longueur invalide");
                return false;
            }
            const int len = kLenBase[li] + br.bits(kLenExtra[li]);
            const int ds = decodeSymbol(br, dist);
            if (ds < 0 || ds >= 30) {
                err = QStringLiteral("distance invalide");
                return false;
            }
            const int d = kDistBase[ds] + br.bits(kDistExtra[ds]);
            if (br.overrun || d > out.size()) {
                err = QStringLiteral("distance hors des données");
                return false;
            }
            if (quint64(out.size()) + quint64(len) > expected) {
                err = QStringLiteral("données plus longues que la taille annoncée");
                return false;
            }
            const qsizetype from = out.size() - d;
            for (int k = 0; k < len; ++k)
                out.append(out.at(from + k));
        }
    }
}

} // namespace

quint32 crc32(const QByteArray &data, quint32 crc)
{
    const auto &t = crcTable();
    crc = ~crc;
    for (const char ch : data)
        crc = t[(crc ^ quint8(ch)) & 0xFFU] ^ (crc >> 8);
    return ~crc;
}

std::optional<QByteArray> inflateRaw(const QByteArray &data, quint64 expected, QString *error)
{
    BitReader br{reinterpret_cast<const uchar *>(data.constData()), data.size()};
    QByteArray out;
    out.reserve(qsizetype(std::min<quint64>(expected, osai::kFileLimit)));
    QString err;
    auto fail = [&](const QString &m) -> std::optional<QByteArray> {
        if (error)
            *error = QStringLiteral("Deflate : %1").arg(m);
        return std::nullopt;
    };
    int last = 0;
    do {
        last = br.bits(1);
        const int type = br.bits(2);
        if (br.overrun)
            return fail(QStringLiteral("flux tronqué"));
        if (type == 0) {
            br.buf = 0;
            br.cnt = 0;
            if (br.pos + 4 > br.size)
                return fail(QStringLiteral("bloc stocké tronqué"));
            const quint16 len = qFromLittleEndian<quint16>(br.data + br.pos);
            const quint16 nlen = qFromLittleEndian<quint16>(br.data + br.pos + 2);
            br.pos += 4;
            if (quint16(~nlen) != len || br.pos + len > br.size)
                return fail(QStringLiteral("bloc stocké invalide"));
            if (quint64(out.size()) + len > expected)
                return fail(QStringLiteral("données plus longues que la taille annoncée"));
            out.append(reinterpret_cast<const char *>(br.data + br.pos), len);
            br.pos += len;
        } else if (type == 1) {
            static const std::pair<Huffman, Huffman> fixed = [] {
                short l[288];
                for (int i = 0; i < 144; ++i) l[i] = 8;
                for (int i = 144; i < 256; ++i) l[i] = 9;
                for (int i = 256; i < 280; ++i) l[i] = 7;
                for (int i = 280; i < 288; ++i) l[i] = 8;
                Huffman lit, dist;
                buildHuffman(lit, l, 288);
                short d[30];
                for (short &x : d) x = 5;
                buildHuffman(dist, d, 30);
                return std::make_pair(lit, dist);
            }();
            if (!inflateCodes(br, out, fixed.first, fixed.second, expected, err))
                return fail(err);
        } else if (type == 2) {
            const int nlen = br.bits(5) + 257, ndist = br.bits(5) + 1, ncode = br.bits(4) + 4;
            if (br.overrun || nlen > 286 || ndist > 30)
                return fail(QStringLiteral("en-tête dynamique invalide"));
            static const int order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
            short lengths[320] = {};
            for (int i = 0; i < ncode; ++i)
                lengths[order[i]] = short(br.bits(3));
            Huffman lencode;
            if (!buildHuffman(lencode, lengths, 19))
                return fail(QStringLiteral("code des longueurs invalide"));
            int idx = 0;
            while (idx < nlen + ndist) {
                int sym = decodeSymbol(br, lencode);
                if (sym < 0)
                    return fail(QStringLiteral("longueur de code invalide"));
                if (sym < 16) {
                    lengths[idx++] = short(sym);
                } else {
                    short value = 0;
                    int rep = 0;
                    if (sym == 16) {
                        if (idx == 0)
                            return fail(QStringLiteral("répétition sans longueur précédente"));
                        value = lengths[idx - 1];
                        rep = 3 + br.bits(2);
                    } else if (sym == 17) {
                        rep = 3 + br.bits(3);
                    } else {
                        rep = 11 + br.bits(7);
                    }
                    if (idx + rep > nlen + ndist)
                        return fail(QStringLiteral("trop de longueurs"));
                    while (rep--)
                        lengths[idx++] = value;
                }
            }
            if (lengths[256] == 0)
                return fail(QStringLiteral("code de fin absent"));
            Huffman lit, dist;
            if (!buildHuffman(lit, lengths, nlen) || !buildHuffman(dist, lengths + nlen, ndist))
                return fail(QStringLiteral("codes incohérents"));
            if (!inflateCodes(br, out, lit, dist, expected, err))
                return fail(err);
        } else {
            return fail(QStringLiteral("type de bloc réservé"));
        }
    } while (!last);
    if (quint64(out.size()) != expected)
        return fail(QStringLiteral("taille décompressée différente de la taille annoncée"));
    return out;
}

bool ZipWriter::add(const QString &name, const QByteArray &data, QString *error)
{
    auto fail = [&](const QString &m) {
        if (error)
            *error = m;
        return false;
    };
    static const QRegularExpression portable(QString::fromLatin1(osai::kPortableNamePattern));
    const QByteArray raw = name.toUtf8();
    if (!portable.match(name).hasMatch() || raw.size() > osai::kMaxNameBytes || name.contains(QStringLiteral("//"))
        || name.endsWith(QLatin1Char('/')))
        return fail(QStringLiteral("Nom d'entrée non portable : %1").arg(name));
    for (const QString &part : name.split(QLatin1Char('/')))
        if (part.isEmpty() || part == QLatin1String(".") || part == QLatin1String("..") || part.endsWith(QLatin1Char(' '))
            || part.endsWith(QLatin1Char('.')))
            return fail(QStringLiteral("Segment de chemin refusé par OSAI : %1").arg(name));
    for (const Entry &e : m_entries)
        if (QString::fromUtf8(e.name).toCaseFolded() == name.toCaseFolded())
            return fail(QStringLiteral("Entrée en double : %1").arg(name));
    if (int(m_entries.size()) >= osai::kMaxEntries)
        return fail(QStringLiteral("Plus de %1 entrées").arg(osai::kMaxEntries));
    if (quint64(data.size()) > osai::kFileLimit)
        return fail(QStringLiteral("Fichier trop volumineux : %1").arg(name));
    if (name == QLatin1String("theme.json") && quint64(data.size()) > osai::kManifestLimit)
        return fail(QStringLiteral("theme.json dépasse 64 Kio"));
    if (m_content + quint64(data.size()) > osai::kContentLimit)
        return fail(QStringLiteral("Contenu décompressé au-delà de 150 Mio"));
    m_entries.push_back({raw, data, crc32(data)});
    m_content += quint64(data.size());
    return true;
}

QByteArray ZipWriter::finish() const
{
    QByteArray out, central;
    for (const Entry &e : m_entries) {
        const quint32 offset = quint32(out.size());
        put32(out, 0x04034b50U);
        put16(out, 10);
        put16(out, 0);
        put16(out, 0);
        put16(out, kDosTime);
        put16(out, kDosDate);
        put32(out, e.crc);
        put32(out, quint32(e.data.size()));
        put32(out, quint32(e.data.size()));
        put16(out, quint16(e.name.size()));
        put16(out, 0);
        out.append(e.name);
        out.append(e.data);

        put32(central, 0x02014b50U);
        put16(central, kMadeBy);
        put16(central, 10);
        put16(central, 0);
        put16(central, 0);
        put16(central, kDosTime);
        put16(central, kDosDate);
        put32(central, e.crc);
        put32(central, quint32(e.data.size()));
        put32(central, quint32(e.data.size()));
        put16(central, quint16(e.name.size()));
        put16(central, 0);
        put16(central, 0);
        put16(central, 0);
        put16(central, 0);
        put32(central, kRegularFile);
        put32(central, offset);
        central.append(e.name);
    }
    const quint32 start = quint32(out.size());
    out.append(central);
    put32(out, 0x06054b50U);
    put16(out, 0);
    put16(out, 0);
    put16(out, quint16(m_entries.size()));
    put16(out, quint16(m_entries.size()));
    put32(out, quint32(central.size()));
    put32(out, start);
    put16(out, 0);
    return out;
}

bool ZipReader::open(const QByteArray &archive, QString *error)
{
    auto fail = [&](const QString &m) {
        if (error)
            *error = m;
        return false;
    };
    m_data = archive;
    m_entries.clear();
    if (m_data.size() < 22)
        return fail(QStringLiteral("Archive trop courte"));
    qsizetype end = -1;
    for (qsizetype i = m_data.size() - 22; i >= std::max<qsizetype>(0, m_data.size() - 65557); --i) {
        if (qFromLittleEndian<quint32>(m_data.constData() + i) == 0x06054b50U) {
            end = i;
            break;
        }
    }
    if (end < 0)
        return fail(QStringLiteral("Fin de répertoire central introuvable"));
    const char *e = m_data.constData() + end;
    const quint16 count = qFromLittleEndian<quint16>(e + 10);
    const quint32 dirSize = qFromLittleEndian<quint32>(e + 12), dirOffset = qFromLittleEndian<quint32>(e + 16);
    if (quint64(dirOffset) + dirSize > quint64(m_data.size()))
        return fail(QStringLiteral("Répertoire central hors de l'archive"));
    qsizetype off = dirOffset;
    for (int i = 0; i < count; ++i) {
        if (off + 46 > m_data.size() || qFromLittleEndian<quint32>(m_data.constData() + off) != 0x02014b50U)
            return fail(QStringLiteral("Entrée du répertoire central invalide"));
        const char *d = m_data.constData() + off;
        ZipEntry z;
        z.madeBy = qFromLittleEndian<quint16>(d + 4);
        z.versionNeeded = qFromLittleEndian<quint16>(d + 6);
        z.flags = qFromLittleEndian<quint16>(d + 8);
        z.method = qFromLittleEndian<quint16>(d + 10);
        z.crc = qFromLittleEndian<quint32>(d + 16);
        z.compressedSize = qFromLittleEndian<quint32>(d + 20);
        z.size = qFromLittleEndian<quint32>(d + 24);
        const quint16 n = qFromLittleEndian<quint16>(d + 28), x = qFromLittleEndian<quint16>(d + 30), c = qFromLittleEndian<quint16>(d + 32);
        z.diskStart = qFromLittleEndian<quint16>(d + 34);
        z.externalAttributes = qFromLittleEndian<quint32>(d + 38);
        z.localOffset = qFromLittleEndian<quint32>(d + 42);
        if (off + 46 + n + x + c > m_data.size())
            return fail(QStringLiteral("Nom d'entrée tronqué"));
        z.rawName = m_data.mid(off + 46, n);
        z.name = QString::fromUtf8(z.rawName);
        m_entries.push_back(z);
        off += 46 + n + x + c;
    }
    return true;
}

const ZipEntry *ZipReader::find(const QString &name) const
{
    for (const ZipEntry &e : m_entries)
        if (e.name == name)
            return &e;
    return nullptr;
}

std::optional<QByteArray> ZipReader::read(const ZipEntry &entry, QString *error) const
{
    auto fail = [&](const QString &m) -> std::optional<QByteArray> {
        if (error)
            *error = QStringLiteral("%1 : %2").arg(entry.name, m);
        return std::nullopt;
    };
    const qsizetype lo = entry.localOffset;
    if (lo + 30 > m_data.size() || qFromLittleEndian<quint32>(m_data.constData() + lo) != 0x04034b50U)
        return fail(QStringLiteral("en-tête local invalide"));
    const quint16 n = qFromLittleEndian<quint16>(m_data.constData() + lo + 26);
    const quint16 x = qFromLittleEndian<quint16>(m_data.constData() + lo + 28);
    const qsizetype start = lo + 30 + n + x;
    if (start + qsizetype(entry.compressedSize) > m_data.size())
        return fail(QStringLiteral("données tronquées"));
    if (entry.flags & 1)
        return fail(QStringLiteral("entrée chiffrée"));
    const QByteArray raw = m_data.mid(start, entry.compressedSize);
    std::optional<QByteArray> data;
    if (entry.method == 0) {
        if (entry.compressedSize != entry.size)
            return fail(QStringLiteral("taille stockée incohérente"));
        data = raw;
    } else if (entry.method == 8) {
        QString err;
        data = inflateRaw(raw, entry.size, &err);
        if (!data)
            return fail(err);
    } else {
        return fail(QStringLiteral("méthode de compression %1 non prise en charge").arg(entry.method));
    }
    if (crc32(*data) != entry.crc)
        return fail(QStringLiteral("CRC-32 incorrect"));
    return data;
}

} // namespace ligt
