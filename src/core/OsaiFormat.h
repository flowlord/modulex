// OsaiFormat.h — exigences du format .them d'OSAI 22 (branche OSAI-22, bureau
// version 21.0.0), relevées dans src/THEME_FORMAT.md et surtout dans
// src/src/backend/ThemeManager.cpp du kit, qui fait foi.
#pragma once

#include <QString>
#include <QStringList>
#include <array>

namespace ligt::osai {

inline constexpr const char *kFormat = "osai-theme";
inline constexpr int kFormatVersion = 2;
// La branche OSAI-22 livre le bureau 21.0.0 : ThemeManager n'accepte que
// shell_major 15 à 21 en format 2 (et 14 en format 1). 22 serait refusé.
inline constexpr int kShellMajor = 21;
inline constexpr int kMinShellMajor = 15;
inline constexpr const char *kTarget = "osai-desktop";
inline constexpr const char *kReservedId = "original";
// ^[a-z0-9][a-z0-9._-]{1,63}$ après trim + minuscules.
inline constexpr const char *kIdPattern = "^[a-z0-9][a-z0-9._-]{1,63}$";
// Noms d'entrée portables (ThemeManager.cpp, zipFiles).
inline constexpr const char *kPortableNamePattern = "^[A-Za-z0-9_][A-Za-z0-9_ ./-]*$";

inline constexpr quint64 kArchiveLimit = 100ULL * 1024 * 1024;
inline constexpr quint64 kContentLimit = 150ULL * 1024 * 1024;
inline constexpr quint64 kFileLimit = 100ULL * 1024 * 1024;
inline constexpr quint64 kManifestLimit = 64ULL * 1024;
inline constexpr int kMaxEntries = 256;
inline constexpr int kMaxNameBytes = 240;
inline constexpr quint32 kMaxCentralDirectory = 1024 * 1024;

// Icônes de catégorie obligatoires (format 2 : « system » en plus).
inline const QStringList &requiredIcons()
{
    static const QStringList list = {
        QStringLiteral("user"), QStringLiteral("settings"), QStringLiteral("photo"),
        QStringLiteral("music"), QStringLiteral("video"), QStringLiteral("games"),
        QStringLiteral("network"), QStringLiteral("apps"), QStringLiteral("power"),
        QStringLiteral("system")};
    return list;
}

inline const QStringList &allowedIconExtensions()
{
    static const QStringList list = {QStringLiteral("png"), QStringLiteral("webp"), QStringLiteral("gif")};
    return list;
}

// SM1..SM28 sauf SM11 (inutilisé) : correspondance de ThemeManager::bundledIconUrl.
inline const std::array<const char *, 28> &submenuNames()
{
    static const std::array<const char *, 28> names = {
        "account", "credits", "system_info", "logout", "volume", "interface_sound",
        "animations", "notifications", "clear_notifications", "themes", "folder",
        "refresh", "customization", "network", "display", "folder", "videos", "search",
        "system_apps", "back", "network_status", "wifi", "suspend", "shutdown", "lock",
        "games", "photos", "music"};
    return names;
}

// Disposition XMB (qml/components/XmbBar.qml, XmbCategory.qml, XmbItem.qml).
struct XmbConstants {
    static constexpr double catSelXRatio = 0.27;
    static constexpr double baseYRatio = 0.395;
    static constexpr double catSpacingMin = 132, catSpacingMax = 166, catSpacingRatio = 0.117;
    static constexpr double itemSelMin = 138, itemSelRatio = 0.205;
    static constexpr double itemPitch = 58;
    static constexpr double itemsXOffset = -29;
    static constexpr double cell = 128, iconSelected = 92, iconIdle = 57;
    static constexpr double idleOpacity = 0.48;
    static constexpr double statusBarHeight = 46;
    static constexpr double itemIcon = 40, plateHeight = 47, plateRadius = 8;
};

} // namespace ligt::osai
