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
        add("user", "Utilisateur", G::Category, "user", true, 92, "Catégorie Utilisateur, compte");
        add("settings", "Paramètres", G::Category, "settings", true, 92, "Catégorie Paramètres, réglages");
        add("photo", "Photo", G::Category, "photo", true, 92, "Catégorie Photo");
        add("music", "Musique", G::Category, "music", true, 92, "Catégorie Musique");
        add("video", "Vidéo", G::Category, "video", true, 92, "Catégorie Vidéo");
        add("games", "Jeux", G::Category, "games", true, 92, "Catégorie Jeux");
        add("network", "Réseau", G::Category, "globe", true, 92, "Catégorie Réseau, état du réseau");
        add("apps", "Applications", G::Category, "apps", true, 92, "Catégorie Applications, recherche");
        add("power", "Alimentation", G::Category, "power", true, 92, "Catégorie Alimentation, Éteindre");
        add("system", "Système", G::Category, "chip", true, 92, "Fenêtre et affichage, notifications, App System");
        // Catégories facultatives.
        add("explorer", "eXplorer", G::OptionalCategory, "folder", false, 92, "Catégorie eXplorer");
        add("agent", "Agent (icône statique)", G::OptionalCategory, "sparkles", false, 92,
            "Remplace l'icône animée native Thinking orbs : désactivé par défaut");
        // Icônes d'interface (Main.qml : iconUrl).
        add("unknown", "Inconnue", G::Interface, "question", false, 40, "Entrée sans icône dédiée");
        add("credits", "Crédits", G::Interface, "star", false, 40, "Utilisateur → Crédits");
        add("info", "Informations", G::Interface, "info", false, 40, "Informations système");
        add("logout", "Déconnexion", G::Interface, "logout", false, 40, "Déconnexion");
        add("folder_empty", "Dossier vide", G::Interface, "folder_open", false, 40, "Médias : dossier vide");
        add("wifi", "Wi-Fi", G::Interface, "wifi", false, 40, "Réseaux Wi-Fi");
        add("suspend", "Veille", G::Interface, "moon", false, 40, "Suspendre");
        add("restart", "Redémarrer", G::Interface, "restart", false, 40, "Redémarrer");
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
            {2, "star", "Crédits", "Crédits"},
            {3, "info", "Informations système", "Informations système, performances, débogueur"},
            {4, "logout", "Déconnexion", "Déconnexion"},
            {5, "volume", "Volume", "Volume"},
            {6, "sound_wave", "Son de l'interface", "Son de l'interface"},
            {7, "motion", "Animations et effets", "Animations et effets, écran de démarrage"},
            {8, "bell", "Notifications natives", "Notifications natives (test)"},
            {9, "bell_off", "Effacer les notifications", "Effacer les notifications"},
            {10, "palette", "Them", "Galerie des Them"},
            {12, "refresh", "Actualiser", "Recharger les Them, actualiser les médias et les applications, redémarrer"},
            {13, "sliders", "Chemins de personnalisation", "Chemins de personnalisation"},
            {15, "monitor", "Fenêtre et affichage", "Fenêtre et affichage, plein écran, aides de commande"},
            {16, "folder", "Dossier", "Dossier des Them, ouvrir un dossier"},
            {18, "search", "Rechercher", "Rechercher"},
            {19, "apps_gear", "App System", "App System, barre d'applications"},
            {20, "arrow_left", "Retour", "Retour du sous-menu"},
            {21, "signal", "État du réseau", "Informations réseau"},
            {22, "wifi", "Wi-Fi", "Réseaux Wi-Fi"},
            {23, "moon", "Veille", "Suspendre"},
            {24, "power", "Éteindre", "Éteindre"},
            {25, "lock", "Verrouiller", "Verrouiller la session"},
        };
        for (const Sub &sub : subs) {
            const QString key = QStringLiteral("SM%1").arg(sub.n);
            v.push_back({key, QStringLiteral("%1 — %2").arg(key, u(sub.label)), G::Submenu, u(sub.glyph), false, 40,
                         QStringLiteral("Sous-menu Paramètres : %1").arg(u(sub.usage))});
        }
        add("logo", "Logo du bureau", G::Logo, "", false, 160, "Logo (écran de démarrage, crédits) : image fournie");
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
    case SlotGroup::Category: return QStringLiteral("Catégories (obligatoires)");
    case SlotGroup::OptionalCategory: return QStringLiteral("Catégories facultatives");
    case SlotGroup::Interface: return QStringLiteral("Icônes d'interface");
    case SlotGroup::Submenu: return QStringLiteral("Sous-menus Paramètres (SMn affichés par OSAI 22)");
    case SlotGroup::Logo: return QStringLiteral("Logo");
    }
    return {};
}

} // namespace ligt
