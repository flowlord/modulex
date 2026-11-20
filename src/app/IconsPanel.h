// IconsPanel.h — emplacements d'icônes du Them : aperçu de chaque icône rendue,
// pictogramme intégré au choix ou fichier importé (SVG, PNG), logo.
#pragma once

#include "Recipe.h"

#include <QImage>
#include <QWidget>
#include <map>

class QTableWidget;
class QLineEdit;

namespace ligt {

class IconsPanel : public QWidget {
    Q_OBJECT
public:
    explicit IconsPanel(QWidget *parent = nullptr);
    void setRecipe(const Recipe &recipe);
    void setIcons(const std::map<QString, QImage> &icons);

signals:
    void glyphChanged(QString slot, ligt::GlyphOverride override);
    void logoChanged(QString path);

private:
    QTableWidget *m_table = nullptr;
    QLineEdit *m_logo = nullptr;
    bool m_loading = false;
};

} // namespace ligt
