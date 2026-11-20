#include "IconSlots.h"

#include "OsaiFormat.h"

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
        // Sous-menus SM1–SM28 (SM11 inutilisé, refusé par aucun contrôle mais jamais lu).
        static const char *smGlyphs[28] = {
            "user_circle", "star", "info", "logout", "volume", "sound_wave", "motion", "bell", "bell_off",
            "palette", "folder", "refresh", "sliders", "nodes", "monitor", "folder", "film", "search",
            "apps_gear", "arrow_left", "signal", "wifi", "moon", "power", "lock", "games", "photo", "music"};
        static const char *smLabels[28] = {
            "Compte", "Crédits", "Informations système", "Déconnexion", "Volume", "Son de l'interface",
            "Animations et effets", "Notifications", "Effacer les notifications", "Them", "(inutilisé)",
            "Actualiser", "Personnalisation", "Réseau", "Fenêtre et affichage", "Dossier", "Vidéos",
            "Rechercher", "App System", "Retour", "État du réseau", "Wi-Fi", "Veille", "Éteindre",
            "Verrouiller", "Jeux", "Photos", "Musique"};
        for (int n = 1; n <= 28; ++n) {
            if (n == 11)
                continue;
            const QString key = QStringLiteral("SM%1").arg(n);
            const QString label = QStringLiteral("%1 — %2").arg(key, u(smLabels[n - 1]));
            v.push_back({key, label, G::Submenu, u(smGlyphs[n - 1]), false, 40,
                         QStringLiteral("Sous-menu Paramètres (%1)").arg(u(osai::submenuNames()[size_t(n - 1)]))});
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
    case SlotGroup::Submenu: return QStringLiteral("Sous-menus Paramètres (SM1–SM28)");
    case SlotGroup::Logo: return QStringLiteral("Logo");
    }
    return {};
}

} // namespace ligt
