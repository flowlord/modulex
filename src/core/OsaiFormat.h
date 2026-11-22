// OsaiFormat.h — exigences du format .them d'OSAI 22 (version 22.0.0),
// relevées dans src/THEME_FORMAT.md et surtout dans le code qui fait foi :
// src/src/backend/ThemeManager.cpp (contrôles du paquet) et src/qml/Main.qml
// (icônes réellement demandées par l'interface).
#pragma once

#include <QString>
#include <QStringList>
#include <algorithm>
#include <array>

namespace ligt::osai {

inline constexpr const char *kFormat = "osai-theme";
inline constexpr int kFormatVersion = 2;
// OSAI 22.0.0 : format 2 accepté de shell_major 15 à OSAI_VERSION_MAJOR (22),
// format 1 avec 14 ; une version future est refusée.
inline constexpr int kShellMajor = 22;
inline constexpr int kMinShellMajor = 15;
// « osai » : nom de l'application depuis OSAI 22 ; « osai-shell » et
// « osai-desktop » (anciens noms) restent acceptés.
inline constexpr const char *kTarget = "osai";
// Mode « compatible OSAI 21 et 22 » : OSAI 21 refuse shell_major 22 et la
// cible « osai » ; shell_major 21 avec « osai-desktop » s'installe sur les deux.
inline constexpr int kCompatShellMajor = 21;
inline constexpr const char *kCompatTarget = "osai-desktop";

inline const QStringList &acceptedTargets()
{
    static const QStringList list = {QStringLiteral("osai"), QStringLiteral("osai-shell"), QStringLiteral("osai-desktop")};
    return list;
}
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

// Image intégrée de chaque SMn (ThemeManager::bundledIconUrl d'OSAI 22 ; SM21
// partage désormais l'image de SM14).
inline const std::array<const char *, 28> &submenuNames()
{
    static const std::array<const char *, 28> names = {
        "account", "credits", "system_info", "logout", "volume", "interface_sound",
        "animations", "notifications", "clear_notifications", "themes", "folder",
        "refresh", "customization", "network", "display", "folder", "videos", "search",
        "system_apps", "back", "network", "wifi", "suspend", "shutdown", "lock",
        "games", "photos", "music"};
    return names;
}

// Sous-menus réellement affichés par OSAI 22 : seule la table iconsByAction de
// Main.qml (sous-menu Paramètres) demande des icônes SMn. SM1, SM11, SM14,
// SM17, SM26, SM27 et SM28 n'y figurent plus : ce sont d'anciens noms, jamais
// lus, que LIGT n'exporte pas.
inline const std::array<int, 21> &usedSubmenus()
{
    static const std::array<int, 21> numbers = {2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 13,
                                                15, 16, 18, 19, 20, 21, 22, 23, 24, 25};
    return numbers;
}

inline bool isUsedSubmenu(int n)
{
    const auto &u = usedSubmenus();
    return std::find(u.begin(), u.end(), n) != u.end();
}

// Clés d'icônes lues par OSAI 22 dans icons/<clé>.<icon_extension>
// (ThemeManager::iconUrl, appelée par Main.qml) : catégories, eXplorer, Agent,
// icônes d'interface, logo et sous-menus utilisés. Tout autre fichier de
// icons/ est ignoré par OSAI.
inline const QStringList &readIconKeys()
{
    static const QStringList keys = [] {
        QStringList k = {QStringLiteral("user"), QStringLiteral("settings"), QStringLiteral("photo"), QStringLiteral("music"),
                         QStringLiteral("video"), QStringLiteral("games"), QStringLiteral("network"), QStringLiteral("apps"),
                         QStringLiteral("power"), QStringLiteral("system"), QStringLiteral("explorer"), QStringLiteral("agent"),
                         QStringLiteral("unknown"), QStringLiteral("credits"), QStringLiteral("info"), QStringLiteral("logout"),
                         QStringLiteral("folder_empty"), QStringLiteral("wifi"), QStringLiteral("suspend"), QStringLiteral("restart"),
                         QStringLiteral("lock"), QStringLiteral("logo")};
        for (const int n : usedSubmenus())
            k << QStringLiteral("SM%1").arg(n);
        return k;
    }();
    return keys;
}

// Anciens noms jamais lus par OSAI 22 : sous-menus retirés et alias que
// iconUrl ramène au nom canonique (setting → settings, photos → photo…).
inline bool isObsoleteIconName(const QString &stem)
{
    static const QStringList aliases = {QStringLiteral("setting"), QStringLiteral("photos"), QStringLiteral("videos"),
                                        QStringLiteral("off"), QStringLiteral("network_status")};
    if (aliases.contains(stem))
        return true;
    if (stem.startsWith(QLatin1String("SM"))) {
        bool ok = false;
        const int n = stem.mid(2).toInt(&ok);
        return ok && n >= 1 && n <= 28 && !isUsedSubmenu(n);
    }
    return false;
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
