// Params.h — schéma unique de tous les réglages de LIGT (forme, matières des
// effets, pictogramme, ombre, fond, couleurs, export). Le même tableau sert à
// construire l'interface, à lire et écrire les projets JSON, à valider les
// valeurs (bornes) et à la ligne de commande (--set clé=valeur).
#pragma once

#include "Color.h"

#include <QJsonObject>
#include <QString>
#include <QVariantMap>
#include <vector>

namespace ligt {

enum class ParamType { Real, Int, Bool, Choice, Color };

struct ParamChoice {
    QString key;
    QString label;
};

struct ParamDesc {
    QString key;
    QString group;
    QString label;
    ParamType type = ParamType::Real;
    double min = 0, max = 1, step = 0.01, def = 0;
    QString unit;
    std::vector<ParamChoice> choices; // Choice : def = indice par défaut
    QString defColor;                 // Color : valeur par défaut (#rrggbb)
    QString visibleIf;                // "a=x|y" ; ET « & », OU « ; »
    QString help;
};

const std::vector<ParamDesc> &paramSchema();
const ParamDesc *findParam(const QString &key);
QStringList paramGroups();

class ParamValues {
public:
    double real(const QString &key) const;     // bornée au schéma
    int integer(const QString &key) const;
    bool flag(const QString &key) const;
    QString choice(const QString &key) const;   // clé du choix
    int choiceIndex(const QString &key) const;
    Rgba colorValue(const QString &key) const;
    QVariant raw(const QString &key) const;

    // Renvoie faux si la clé est inconnue ou la valeur invalide.
    bool set(const QString &key, const QVariant &value, QString *error = nullptr);
    bool setFromText(const QString &key, const QString &text, QString *error = nullptr);
    void reset(const QString &key);
    bool isDefault(const QString &key) const;      // jamais réglé explicitement
    bool equalsDefault(const QString &key) const;  // valeur effective égale au défaut
    static QVariant defaultValue(const ParamDesc &d);
    bool visible(const ParamDesc &d) const;

    QJsonObject toJson() const; // seulement les valeurs différentes du défaut
    static ParamValues fromJson(const QJsonObject &o, QStringList *warnings = nullptr);
    QVariantMap values() const { return m_values; }

    friend bool operator==(const ParamValues &a, const ParamValues &b) { return a.m_values == b.m_values; }

private:
    QVariantMap m_values;
};

} // namespace ligt
