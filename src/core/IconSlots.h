// IconSlots.h — toutes les icônes qu'un thème OSAI 22 peut fournir
// (icons/<clé>.png), leur rôle, leur taille d'affichage et leur pictogramme.
//
// Relevé dans ThemeManager::iconUrl et Main.qml d'OSAI 22 : catégories
// obligatoires (dont « system » en format 2), catégories facultatives
// (explorer, agent), icônes d'interface (credits, info, logout…), les 21
// sous-menus SMn encore affichés, et le logo. Toute icône absente garde
// l'image intégrée d'OSAI ; aucun ancien nom n'est exporté.
#pragma once

#include <QString>
#include <vector>

namespace ligt {

enum class SlotGroup {
    Category,         // obligatoire, rangée XMB (92 px)
    OptionalCategory, // explorer, agent (remplace l'icône animée native)
    Interface,        // icônes des listes (40 px)
    Submenu,          // SMn affichés : sous-menu Paramètres (40 px)
    Logo,             // logo du bureau (image fournie uniquement)
};

struct IconSlot {
    QString key;        // nom de fichier sans extension : icons/<key>.png
    QString label;      // libellé français
    SlotGroup group = SlotGroup::Category;
    QString glyph;      // pictogramme intégré par défaut
    bool required = false;
    double displaySize = 92.0; // taille d'affichage dans OSAI (px logiques)
    QString usage;      // où OSAI l'affiche
};

const std::vector<IconSlot> &iconSlots();
const IconSlot *findSlot(const QString &key);
QString slotGroupLabel(SlotGroup g);

} // namespace ligt
