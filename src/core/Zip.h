// Zip.h — archives ZIP des paquets .them.
//
// ZipWriter produit exactement ce qu'accepte ThemeManager (OSAI 22) : ZIP
// classique sans ZIP64 ni chiffrement, entrées « stockées » (PNG et JPEG sont
// déjà compressés), répertoire central contigu, aucun commentaire, attributs
// de fichier ordinaire, noms portables, dates fixes (paquet reproductible :
// même projet → même SHA-256 → cache OSAI réutilisé).
//
// ZipReader relit n'importe quel .them (stocké ou Deflate) pour la validation
// et l'import, avec contrôle des tailles annoncées et du CRC-32.
#pragma once

#include <QByteArray>
#include <QString>
#include <optional>
#include <vector>

namespace ligt {

quint32 crc32(const QByteArray &data, quint32 crc = 0);

// Décompression Deflate brute (RFC 1951), sortie bornée à « expected » octets.
std::optional<QByteArray> inflateRaw(const QByteArray &data, quint64 expected, QString *error = nullptr);

class ZipWriter {
public:
    // Refuse les noms non portables, les doublons (casse ignorée) et les
    // dépassements des limites d'OSAI.
    bool add(const QString &name, const QByteArray &data, QString *error = nullptr);
    QByteArray finish() const;
    int count() const { return int(m_entries.size()); }
    quint64 contentSize() const { return m_content; }

private:
    struct Entry {
        QByteArray name;
        QByteArray data;
        quint32 crc = 0;
    };
    std::vector<Entry> m_entries;
    quint64 m_content = 0;
};

struct ZipEntry {
    QString name;
    QByteArray rawName;
    quint16 madeBy = 0, versionNeeded = 0, flags = 0, method = 0, diskStart = 0;
    quint32 crc = 0, compressedSize = 0, size = 0, externalAttributes = 0, localOffset = 0;
    bool isDirectory() const { return name.endsWith(QLatin1Char('/')); }
};

class ZipReader {
public:
    // Analyse le répertoire central (tolérant : l'analyse stricte d'OSAI est
    // faite par ThemeValidator).
    bool open(const QByteArray &archive, QString *error = nullptr);
    const std::vector<ZipEntry> &entries() const { return m_entries; }
    const ZipEntry *find(const QString &name) const;
    std::optional<QByteArray> read(const ZipEntry &entry, QString *error = nullptr) const;

private:
    QByteArray m_data;
    std::vector<ZipEntry> m_entries;
};

} // namespace ligt
