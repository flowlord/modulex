// PalettePanel.h — couleurs du Them : les 12 jetons proposés par le système
// de couleurs opposées (épingler / choisir / libérer), le tableau de contraste
// mesuré là où OSAI dessine, et les décisions expliquées.
#pragma once

#include "PaletteSolver.h"

#include <QWidget>
#include <map>

class QLabel;
class QTableWidget;

namespace ligt {

class PalettePanel : public QWidget {
    Q_OBJECT
public:
    explicit PalettePanel(QWidget *parent = nullptr);
    void showSolved(const SolvedPalette &solved, const std::map<Token, Rgba> &pins);
    void setIconContrast(const std::map<QString, float> &contrast);

signals:
    void pinChanged(ligt::Token token, bool pinned, ligt::Rgba color);
    void copyManifestColors();

private:
    QTableWidget *m_tokens = nullptr;
    QTableWidget *m_contrast = nullptr;
    QLabel *m_summary = nullptr;
    QLabel *m_notes = nullptr;
    QLabel *m_icons = nullptr;
    SolvedPalette m_solved;
    std::map<Token, Rgba> m_pins;
};

} // namespace ligt
