// ThemeValidator.h — contrôle d'un paquet .them selon les règles exactes de
// ThemeManager (OSAI 22, src/src/backend/ThemeManager.cpp : zipFiles et
// inspectPackage), puis contrôles de qualité propres à LIGT (images
// décodables, CRC, couleurs, proportions du fond, contrastes).
//
// Une « erreur » signifie qu'OSAI refuserait ou casserait le thème ; un
// « avertissement » signale un défaut visible ; une « information » décrit
// un choix (icône Agent statique, SM11 inutilisé…).
#pragma once

#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <vector>

namespace ligt {

enum class Severity { Error, Warning, Info };

struct ValidationIssue {
    Severity severity = Severity::Error;
    QString code;    // identifiant stable (tests, journal)
    QString message; // français
};

struct ValidationReport {
    std::vector<ValidationIssue> issues;
    QString themeId;
    QString themeName;
    QString archivePrefix;   // dossier unique englobant (archive « Compresser »)
    int formatVersion = 0;
    int shellMajor = 0;
    QStringList files;       // entrées (relatives au préfixe)
    QVariantMap colors;
    quint64 archiveBytes = 0;
    quint64 contentBytes = 0;
    QString sha256;

    bool accepted() const;   // aucune erreur : OSAI 22 l'installerait
    int count(Severity s) const;
    void add(Severity s, const QString &code, const QString &message);
    QString summary() const;
};

ValidationReport validateThemeFile(const QString &path);
ValidationReport validateThemeBytes(const QByteArray &bytes, const QString &fileName);

QString severityLabel(Severity s);

} // namespace ligt
