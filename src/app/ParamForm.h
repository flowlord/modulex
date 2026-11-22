// ParamForm.h — formulaire construit automatiquement depuis le schéma des
// réglages (Params.h) : curseurs, cases, listes et couleurs, avec la visibilité
// conditionnelle du schéma.
#pragma once

#include "Params.h"

#include <QVariant>
#include <QWidget>
#include <functional>
#include <map>

class QFormLayout;
class QToolButton;

namespace ligt {

class ParamForm : public QWidget {
    Q_OBJECT
public:
    explicit ParamForm(const QStringList &groups, QWidget *parent = nullptr);
    // Met les éditeurs à jour sans émettre de signal.
    void setValues(const ParamValues &values);

signals:
    void valueChanged(const QString &key, const QVariant &value);

private:
    struct Row {
        const ParamDesc *desc = nullptr;
        QFormLayout *form = nullptr;
        QWidget *label = nullptr;
        QWidget *editor = nullptr;   // champ + bouton de réinitialisation
        QToolButton *reset = nullptr;
        bool shown = true;
        std::function<void(const ParamValues &)> load;
    };
    void refreshVisibility();
    void refreshResetButtons();
    void resetRow(Row &row);
    QWidget *makeEditor(const ParamDesc &d, Row &row);

    std::vector<Row> m_rows;
    ParamValues m_values;
    bool m_loading = false;
};

} // namespace ligt
