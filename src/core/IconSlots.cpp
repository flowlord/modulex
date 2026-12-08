#include "IconSlots.h"


namespace ligt {

namespace {
QString u(const char *s) { return QString::fromUtf8(s); }
} // namespace

const std::vector<IconSlot> &iconSlots()
{
    static const std::vector<IconSlot> list = [] {
        std::vector<IconSlot> v;
        auto add = [&](const char *key, const char *label, SlotGroup g, const char *glyph, bool req, double size,
                       const char *usage) {
            v.push_back({u(key), u(label), g, u(glyph), req, size, u(usage)});
        };
        using G = SlotGroup;
        // Catégories obligatoires (ThemeManager : kRequiredCategoryIcons + system en format 2).
        add("user", "User", G::Category, "user", true, 92, "User category, account");
        add("settings", "Settings", G::Category, "settings", true, 92, "Settings category, preferences");
        add("photo", "Photo", G::Category, "photo", true, 92, "Photo category");
        add("music", "Music", G::Category, "music", true, 92, "Music category");
        add("video", "Video", G::Category, "video", true, 92, "Video category");
        add("games", "Games", G::Category, "games", true, 92, "Games category");
        add("network", "Network", G::Category, "globe", true, 92, "Network category, network status");
        add("apps", "Applications", G::Category, "apps", true, 92, "Applications category, search");
        add("power", "Power", G::Category, "power", true, 92, "Power category, shut down");
        add("system", "System", G::Category, "chip", true, 92, "Window and display, notifications, App System");
        // Catégories facultatives.
        add("explorer", "eXplorer", G::OptionalCategory, "folder", false, 92, "eXplorer category");
        add("agent", "Agent (static icon)", G::OptionalCategory, "sparkles", false, 92,
            "Replaces the native animated Thinking orbs icon: off by default");
        // Icônes d'interface (Main.qml : iconUrl).
        add("unknown", "Unknown", G::Interface, "question", false, 40, "Entry without a dedicated icon");
        add("credits", "Credits", G::Interface, "star", false, 40, "User → Credits");
        add("info", "Information", G::Interface, "info", false, 40, "System information");
        add("logout", "Log out", G::Interface, "logout", false, 40, "Log out");
        add("folder_empty", "Empty folder", G::Interface, "folder_open", false, 40, "Media: empty folder");
        add("wifi", "Wi-Fi", G::Interface, "wifi", false, 40, "Wi-Fi networks");
        add("suspend", "Veille", G::Interface, "moon", false, 40, "Suspendre");
        add("restart", "Restart", G::Interface, "restart", false, 40, "Restart");
        add("lock", "Verrouiller", G::Interface, "lock", false, 40, "Verrouiller la session");
        // Sous-menus Paramètres : uniquement les SMn demandés par OSAI 22 (table
        // iconsByAction de Main.qml). SM1, SM11, SM14, SM17 et SM26–SM28 ne sont
        // plus jamais affichés : ces anciens noms ne sont pas exportés.
        struct Sub {
            int n;
            const char *glyph;
            const char *label;
            const char *usage;
        };
        static const Sub subs[] = {
            {2, "star", "Credits", "Credits"},
            {3, "info", "System information", "System information, performance, debugger"},
            {4, "logout", "Log out", "Log out"},
            {5, "volume", "Volume", "Volume"},
            {6, "sound_wave", "Son de l'interface", "Son de l'interface"},
            {7, "motion", "Animations and effects", "Animations and effects, start-up screen"},
            {8, "bell", "Notifications natives", "Notifications natives (test)"},
            {9, "bell_off", "Clear notifications", "Clear notifications"},
            {10, "palette", "Theme", "Theme gallery"},
            {12, "refresh", "Refresh", "Reload themes, refresh media and applications, restart"},
            {13, "sliders", "Chemins de personnalisation", "Chemins de personnalisation"},
            {15, "monitor", "Window and display", "Window and display, full screen, command helpers"},
            {16, "folder", "Folder", "Themes folder, open a folder"},
            {18, "search", "Rechercher", "Rechercher"},
            {19, "apps_gear", "App System", "App System, barre d'applications"},
            {20, "arrow_left", "Retour", "Retour du sous-menu"},
            {21, "signal", "Network status", "Network information"},
            {22, "wifi", "Wi-Fi", "Wi-Fi networks"},
            {23, "moon", "Veille", "Suspendre"},
            {24, "power", "Shut down", "Shut down"},
            {25, "lock", "Verrouiller", "Verrouiller la session"},
        };
        for (const Sub &sub : subs) {
            const QString key = QStringLiteral("SM%1").arg(sub.n);
            v.push_back({key, QStringLiteral("%1 — %2").arg(key, u(sub.label)), G::Submenu, u(sub.glyph), false, 40,
                         QStringLiteral("Settings submenu: %1").arg(u(sub.usage))});
        }
        add("logo", "Desktop logo", G::Logo, "", false, 160, "Logo (start-up screen, credits): provided image");
        return v;
    }();
    return list;
}

const IconSlot *findSlot(const QString &key)
{
    for (const IconSlot &s : iconSlots())
        if (s.key == key)
            return &s;
    return nullptr;
}

QString slotGroupLabel(SlotGroup g)
{
    switch (g) {
    case SlotGroup::Category: return QStringLiteral("Categories (required)");
    case SlotGroup::OptionalCategory: return QStringLiteral("Optional categories");
    case SlotGroup::Interface: return QStringLiteral("Interface icons");
    case SlotGroup::Submenu: return QStringLiteral("Settings submenus (SMn displayed by OSAI 22)");
    case SlotGroup::Logo: return QStringLiteral("Logo");
    }
    return {};
}

} // namespace ligt
