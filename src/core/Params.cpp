#include "Params.h"

#include <QJsonValue>
#include <QStringList>
#include <algorithm>
#include <cmath>

namespace ligt {

namespace {
QString u(const char *s) { return QString::fromUtf8(s); }

std::vector<ParamDesc> buildSchema()
{
    std::vector<ParamDesc> v;
    QString group;
    auto real = [&](const char *key, const char *label, double mn, double mx, double step, double def,
                    const char *unit, const char *vis = "", const char *help = "") {
        ParamDesc d;
        d.key = u(key);
        d.group = group;
        d.label = u(label);
        d.type = ParamType::Real;
        d.min = mn;
        d.max = mx;
        d.step = step;
        d.def = def;
        d.unit = u(unit);
        d.visibleIf = u(vis);
        d.help = u(help);
        v.push_back(d);
    };
    auto integer = [&](const char *key, const char *label, double mn, double mx, double def, const char *vis = "") {
        real(key, label, mn, mx, 1, def, "", vis);
        v.back().type = ParamType::Int;
    };
    auto flag = [&](const char *key, const char *label, bool def, const char *vis = "", const char *help = "") {
        real(key, label, 0, 1, 1, def ? 1 : 0, "", vis, help);
        v.back().type = ParamType::Bool;
    };
    auto choice = [&](const char *key, const char *label, std::vector<ParamChoice> choices, int def,
                      const char *vis = "", const char *help = "") {
        real(key, label, 0, double(choices.size() - 1), 1, def, "", vis, help);
        v.back().type = ParamType::Choice;
        v.back().choices = std::move(choices);
    };
    auto colour = [&](const char *key, const char *label, const char *def, const char *vis = "") {
        real(key, label, 0, 0, 0, 0, "", vis);
        v.back().type = ParamType::Color;
        v.back().defColor = u(def);
    };
    auto C = [](const char *k, const char *l) { return ParamChoice{u(k), u(l)}; };

    group = u("Couleurs");
    choice("polarity", "Polarité", {C("auto", "Automatique (opposée au fond)"), C("light", "Clair"), C("dark", "Sombre")}, 0,
           "", "Automatique : textes à l'opposé du fond en clarté, mesurés là où OSAI les dessine.");
    choice("harmony", "Harmonie de l'accent",
           {C("opposite", "Opposée (complémentaire)"), C("split", "Complémentaire divisée"), C("triadic", "Triadique"),
            C("analogous", "Analogue"), C("mono", "Monochrome")},
           0, "use_seed=0", "Teinte de l'accent par rapport à la teinte dominante du fond.");
    flag("use_seed", "Imposer la couleur d'accent", false);
    colour("seed", "Accent imposé", "#1e47e1", "use_seed=1");
    real("vividness", "Vivacité de l'accent", 0, 100, 1, 80, "%", "use_seed=0");
    choice("level", "Niveau de lisibilité", {C("aa", "WCAG AA (4,5:1)"), C("aaa", "WCAG AAA (7:1)")}, 0);
    flag("guarantee", "Garantir la lisibilité", true, "",
         "Corrige au minimum la clarté d'une couleur choisie à la main si elle devient illisible.");
    choice("scrim_mode", "Voile de lisibilité", {C("auto", "Automatique"), C("off", "Désactivé"), C("manual", "Manuel")}, 0,
           "", "Assombrit (ou éclaircit) doucement le fond sous le XMB quand le texte seul ne suffit pas.");
    real("scrim_amount", "Voile manuel", 0, 90, 1, 0, "%", "scrim_mode=manual");
    real("scrim_max", "Voile automatique maximal", 0, 90, 1, 70, "%", "scrim_mode=auto");

    group = u("Forme");
    choice("shape", "Forme de la plaque",
           {C("squircle", "Squircle (angles continus)"), C("rounded", "Carré arrondi"), C("circle", "Cercle")}, 0);
    real("squircle_n", "Rondeur du squircle", 3, 8, 0.1, 5, "", "shape=squircle", "4 : très doux, 6 : plus carré.");
    real("corner", "Rayon des angles", 0, 50, 1, 24, "%", "shape=rounded");
    real("margin", "Marge autour de la plaque", 2, 20, 0.5, 7.5, "%", "", "Place pour l'ombre et l'éclat.");
    real("bevel", "Largeur du biseau", 2, 45, 1, 16, "%");
    real("glyph_scale", "Taille du pictogramme", 30, 80, 1, 54, "%");
    real("glyph_offset", "Décalage du pictogramme", -10, 10, 0.5, 0, "%");

    group = u("Matière");
    choice("material", "Effet",
           {C("flat", "Plat dégradé"), C("metal", "Métal (Studio des effets)"), C("liquid", "Verre liquide"),
            C("frosted", "Verre givré (flou)"), C("clear", "Verre transparent")},
           2);
    choice("base_color", "Couleur de base", {C("accent", "Accent du thème"), C("surface", "Surface du thème"), C("custom", "Personnalisée")},
           0, "material=flat|metal");
    colour("base_custom", "Couleur de base personnalisée", "#1e47e1", "base_color=custom&material=flat|metal");
    real("flat_gradient", "Dégradé", 0, 30, 1, 12, "%", "material=flat");
    real("flat_gloss", "Brillance", 0, 100, 1, 45, "%", "material=flat");
    real("flat_rim", "Liseré lumineux", 0, 100, 1, 40, "%", "material=flat");
    choice("metal_type", "Type (composant Metal)",
           {C("badge", "Badge : cœur clair sous le pictogramme"), C("ring", "Bouton : anneau de métal"), C("full", "Plein : motif sur toute la plaque")},
           0, "material=metal", "Les types Badge et Circle button du Studio des effets, adaptés aux icônes.");
    real("metal_core", "Cœur clair", 0, 1, 0.01, 0.94, "", "material=metal&metal_type=badge");
    real("metal_ring", "Largeur de l'anneau", 4, 30, 0.5, 13, "%", "material=metal&metal_type=ring");
    choice("metal_color", "Couleur du métal",
           {C("chromatic", "Chromatique"), C("silver", "Argent"), C("gold", "Or"), C("theme", "Teinte du thème")}, 0,
           "material=metal;glyph_style=metal", "Préréglages du composant Metal d'osai-ui (clair/sombre selon le thème).");
    real("metal_strength", "Force du métal", 0, 100, 1, 90, "%", "material=metal;glyph_style=metal");
    real("metal_scale", "Échelle du motif", 0.6, 4, 0.05, 1.3, "×", "material=metal;glyph_style=metal");
    real("metal_phase", "Instant figé du motif", 0, 20, 0.05, 0.6, "s", "material=metal;glyph_style=metal",
         "Image fixe du métal liquide : aucune animation n'est exportée.");
    real("metal_angle", "Angle des reflets", 0, 180, 1, 90, "°", "material=metal;glyph_style=metal");
    real("metal_distortion", "Distorsion", 0, 1, 0.01, 0.1, "", "material=metal;glyph_style=metal");
    real("metal_contour", "Contour", 0, 1, 0.01, 0.4, "", "material=metal;glyph_style=metal");
    real("metal_rim", "Liseré supérieur", 0, 1, 0.01, 0.9, "", "material=metal;glyph_style=metal");
    real("metal_glint", "Éclat", 0, 2, 0.05, 0.7, "×", "material=metal");
    real("metal_tint_amount", "Teinte du thème", 0, 1, 0.01, 0.55, "", "metal_color=theme");

    real("glass_refraction", "Réfraction", 0, 100, 1, 55, "%", "material=liquid");
    real("glass_dispersion", "Dispersion chromatique", 0, 100, 1, 35, "%", "material=liquid");
    real("glass_zoom", "Grossissement", 100, 140, 1, 108, "%", "material=liquid");
    real("glass_blur", "Flou du fond", 0, 100, 1, 30, "%", "material=liquid");
    real("glass_tint", "Teinte (accent)", 0, 100, 1, 16, "%", "material=liquid");
    real("glass_brightness", "Luminosité", -50, 50, 1, 6, "%", "material=liquid");
    real("glass_specular", "Reflet spéculaire", 0, 200, 1, 100, "%", "material=liquid");
    real("glass_rim", "Liseré", 0, 200, 1, 100, "%", "material=liquid");
    real("glass_caustic", "Caustique", 0, 100, 1, 35, "%", "material=liquid");
    real("glass_edge", "Épaisseur des bords", 0, 100, 1, 50, "%", "material=liquid");
    real("glass_shininess", "Netteté du reflet", 8, 200, 1, 60, "", "material=liquid");
    real("glass_opacity", "Opacité (transparence réelle)", 5, 100, 1, 30, "%", "material=liquid&backdrop=transparent");

    choice("frost_tone", "Ton du givre",
           {C("auto", "Automatique"), C("milk", "Lait (clair)"), C("smoke", "Fumé (sombre)"), C("tinted", "Teinté (accent)")}, 0,
           "material=frosted", "Lait et fumé reprennent le verre des dossiers d'OSAI Fichiers.");
    real("frost_amount", "Densité du givre", 0, 100, 1, 60, "%", "material=frosted");
    real("frost_blur", "Flou du fond", 0, 100, 1, 70, "%", "material=frosted");
    real("frost_grain", "Grain", 0, 100, 1, 35, "%", "material=frosted");
    real("frost_sheen", "Reflet", 0, 100, 1, 40, "%", "material=frosted");
    real("frost_hairline", "Liseré", 0, 100, 1, 70, "%", "material=frosted");
    real("frost_opacity", "Opacité (transparence réelle)", 10, 100, 1, 80, "%", "material=frosted&backdrop=transparent");

    real("clear_tint", "Opacité du corps", 0, 60, 1, 12, "%", "material=clear");
    real("clear_edge", "Épaisseur des bords", 0, 100, 1, 45, "%", "material=clear");
    real("clear_specular", "Reflet spéculaire", 0, 200, 1, 120, "%", "material=clear");
    real("clear_rim", "Liseré", 0, 200, 1, 110, "%", "material=clear");
    real("clear_caustic", "Caustique", 0, 100, 1, 30, "%", "material=clear");

    choice("backdrop", "Fond vu à travers le verre",
           {C("adaptive", "Capturé, adaptatif"), C("local", "Capturé à la position active"), C("transparent", "Transparence réelle")}, 0,
           "material=liquid|frosted",
           "Capturé : le fond d'écran est intégré à l'icône (réfraction, flou). Adaptatif : moyenne de la rangée, "
           "juste quelle que soit la position de l'icône dans le XMB.");
    real("backdrop_adapt", "Adaptation à la rangée", 0, 100, 1, 65, "%", "backdrop=adaptive&material=liquid|frosted");
    flag("small_transparent", "Petites icônes en transparence réelle", true, "material=liquid|frosted",
         "Les icônes de liste (40 px) défilent verticalement : la transparence réelle y est plus juste.");

    group = u("Lumière");
    real("light_angle", "Direction de la lumière", 0, 359, 1, 315, "°", "", "0° : en haut, sens horaire (315° : haut gauche).");
    real("light_elevation", "Hauteur de la lumière", 10, 80, 1, 42, "°");

    group = u("Pictogramme");
    choice("glyph_style", "Style",
           {C("auto", "Automatique"), C("ink", "Encre"), C("engraved", "Gravé"), C("embossed", "Relief"),
            C("metal", "Métal"), C("glass", "Verre"), C("none", "Aucun")},
           0);
    choice("glyph_ink", "Encre",
           {C("auto", "Opposée automatique"), C("text", "Texte principal"), C("accent", "Accent"),
            C("accent_text", "Texte sur accent"), C("white", "Blanc"), C("black", "Noir"), C("custom", "Personnalisée")},
           0, "", "Opposée automatique : la couleur la plus contrastée avec la plaque, au moins 3:1.");
    colour("glyph_custom", "Encre personnalisée", "#ffffff", "glyph_ink=custom");
    real("glyph_depth", "Profondeur", 0, 100, 1, 45, "%");
    real("glyph_shadow", "Ombre du pictogramme", 0, 100, 1, 35, "%");

    group = u("Ombre");
    real("shadow_opacity", "Opacité", 0, 100, 1, 30, "%");
    real("shadow_blur", "Flou", 0, 20, 0.5, 4.5, "%");
    real("shadow_offset", "Décalage vertical", 0, 10, 0.25, 2.2, "%");

    group = u("Filtres");
    choice("filter", "Filtre",
           {C("none", "Aucun"), C("mono", "Noir et blanc"), C("sepia", "Sépia"), C("vintage", "Vintage"),
            C("duotone", "Duotone"), C("pastel", "Pastel"), C("vivid", "Éclatant"), C("cold", "Froid"), C("warm", "Chaud"),
            C("posterize", "Postérisation"), C("pixel", "Pixel art"), C("invert", "Négatif")},
           0, "", "Filtres classiques, appliqués après les effets (image fixe). Le voile de lisibilité "
                  "et les couleurs opposées sont calculés après le filtre du fond : les textes restent lisibles.");
    {
        const char *on = "filter=mono|sepia|vintage|duotone|pastel|vivid|cold|warm|posterize|pixel|invert";
        choice("filter_target", "Appliquer à",
               {C("all", "Icônes et fond d'écran"), C("icons", "Icônes"), C("wall", "Fond d'écran")}, 0, on);
        real("filter_amount", "Intensité du filtre", 0, 100, 1, 100, "%", on);
    }
    integer("filter_levels", "Niveaux par couleur", 2, 8, 4, "filter=posterize");
    real("filter_pixel", "Taille des pixels", 2, 15, 0.5, 6, "%", "filter=pixel",
         "Côté d'un pixel en % de l'icône ; sur le fond d'écran, en quart de % de sa hauteur.");
    colour("filter_dark", "Couleur des ombres", "#1d1a4f", "filter=duotone");
    colour("filter_light", "Couleur des lumières", "#ffb07a", "filter=duotone");

    group = u("Fond d'écran");
    choice("wall_source", "Source",
           {C("image", "Image importée"), C("gradient", "Dégradé"), C("aurora", "Aurore"), C("metal", "Métal liquide"),
            C("bubbles", "Bulles de verre")},
           2);
    real("wall_focus_x", "Point focal horizontal", 0, 100, 1, 50, "%", "wall_source=image");
    real("wall_focus_y", "Point focal vertical", 0, 100, 1, 50, "%", "wall_source=image");
    real("wall_zoom", "Zoom", 100, 300, 1, 100, "%", "wall_source=image");
    real("gen_hue", "Teinte du fond généré", 0, 359, 1, 264, "°", "wall_source=gradient|aurora|metal|bubbles",
         "264° : bleu d'OSAI. L'accent du thème est ensuite déduit de cette teinte (harmonie).");
    integer("gen_seed", "Graine", 0, 9999, 22, "wall_source=aurora|bubbles|gradient");
    real("gen_angle", "Angle du dégradé", 0, 359, 1, 35, "°", "wall_source=gradient");
    real("gen_scale", "Échelle", 20, 300, 1, 100, "%", "wall_source=gradient|aurora|metal|bubbles");
    real("gen_intensity", "Intensité", 0, 100, 1, 80, "%", "wall_source=gradient|aurora|metal|bubbles");
    real("gen_phase", "Variante", 0, 20, 0.05, 3, "", "wall_source=aurora|metal");
    real("wall_brightness", "Luminosité", -100, 100, 1, 0, "%");
    real("wall_contrast", "Contraste", -100, 100, 1, 0, "%");
    real("wall_saturation", "Saturation", -100, 100, 1, 0, "%");
    real("wall_tint", "Teinte", 0, 100, 1, 0, "%");
    colour("wall_tint_color", "Couleur de la teinte", "#1e47e1");
    real("wall_vignette", "Vignette", 0, 100, 1, 0, "%");
    real("wall_grain", "Grain", 0, 100, 1, 0, "%");

    group = u("Export");
    choice("osai_version", "Version d'OSAI visée",
           {C("osai22", "OSAI 22 (shell_major 22, cible osai)"), C("osai21", "OSAI 21 et 22 (shell_major 21, cible osai-desktop)")}, 0,
           "", "OSAI 22 accepte les deux ; OSAI 21 refuse shell_major 22 et la cible « osai ».");
    choice("export_bg_size", "Définition du fond",
           {C("1920x1080", "1920 × 1080"), C("2560x1440", "2560 × 1440"), C("3840x2160", "3840 × 2160 (4K)")}, 0);
    choice("export_bg_format", "Format du fond", {C("jpg", "JPEG"), C("png", "PNG")}, 0);
    integer("export_jpeg_quality", "Qualité JPEG", 70, 100, 92, "export_bg_format=jpg");
    choice("export_icon_large", "Taille des icônes de catégorie", {C("256", "256 px"), C("512", "512 px"), C("1024", "1024 px")}, 1);
    choice("export_icon_small", "Taille des petites icônes", {C("128", "128 px"), C("256", "256 px"), C("512", "512 px")}, 1);
    flag("set_explorer", "Icône eXplorer", true);
    flag("set_agent", "Icône Agent statique", false, "",
         "OSAI affiche par défaut l'icône animée native Thinking orbs : la remplacer reste un choix explicite.");
    flag("set_interface", "Icônes d'interface", true, "", "Crédits, informations, déconnexion, Wi-Fi, veille, redémarrer, verrouiller, dossier vide, inconnue.");
    flag("set_submenus", "Sous-menus Paramètres (SMn)", true, "",
         "Les 21 icônes SMn affichées par OSAI 22 ; les anciens noms (SM1, SM11, SM14, SM17, SM26–SM28) ne sont plus exportés.");
    flag("include_recipe", "Joindre le projet LIGT", true, "",
         "Permet de rouvrir et modifier le Them dans LIGT ; OSAI ignore ce fichier.");
    choice("preview_scene", "Aperçu de la galerie",
           {C("settings", "Bureau — Paramètres"), C("power", "Bureau — Alimentation"), C("user", "Bureau — Utilisateur"),
            C("dialog", "Dialogue"), C("notifications", "Notifications"), C("gallery", "Galerie des Them")},
           0);
    return v;
}

bool conditionHolds(const ParamValues &values, const QString &cond)
{
    // « a=x|y » ; plusieurs conditions séparées par « & » (ET).
    for (const QString &part : cond.split(QLatin1Char('&'), Qt::SkipEmptyParts)) {
        const int eq = part.indexOf(QLatin1Char('='));
        if (eq < 0)
            continue;
        const QString key = part.left(eq).trimmed();
        const QStringList allowed = part.mid(eq + 1).split(QLatin1Char('|'));
        const ParamDesc *d = findParam(key);
        if (!d)
            return false;
        QString current;
        if (d->type == ParamType::Choice)
            current = values.choice(key);
        else if (d->type == ParamType::Bool)
            current = values.flag(key) ? QStringLiteral("1") : QStringLiteral("0");
        else
            current = values.raw(key).toString();
        if (!allowed.contains(current))
            return false;
    }
    return true;
}
} // namespace

const std::vector<ParamDesc> &paramSchema()
{
    static const std::vector<ParamDesc> schema = buildSchema();
    return schema;
}

const ParamDesc *findParam(const QString &key)
{
    for (const ParamDesc &d : paramSchema())
        if (d.key == key)
            return &d;
    return nullptr;
}

QStringList paramGroups()
{
    QStringList g;
    for (const ParamDesc &d : paramSchema())
        if (!g.contains(d.group))
            g << d.group;
    return g;
}

QVariant ParamValues::defaultValue(const ParamDesc &d)
{
    switch (d.type) {
    case ParamType::Choice: return d.choices.empty() ? QString() : d.choices[size_t(d.def)].key;
    case ParamType::Color: return d.defColor;
    case ParamType::Bool: return d.def != 0.0;
    case ParamType::Int: return int(d.def);
    case ParamType::Real: return d.def;
    }
    return {};
}

QVariant ParamValues::raw(const QString &key) const
{
    const ParamDesc *d = findParam(key);
    if (!d)
        return {};
    const QVariant v = m_values.value(key);
    if (v.isValid())
        return v;
    return defaultValue(*d);
}

bool ParamValues::equalsDefault(const QString &key) const
{
    const ParamDesc *d = findParam(key);
    if (!d)
        return true;
    switch (d->type) {
    case ParamType::Choice: return choice(key) == defaultValue(*d).toString();
    case ParamType::Color: return color::toHex(colorValue(key)) == color::toHex(*color::fromHex(d->defColor));
    case ParamType::Bool: return flag(key) == (d->def != 0.0);
    case ParamType::Int:
    case ParamType::Real: return std::abs(real(key) - d->def) <= std::max(1e-9, d->step * 1e-3);
    }
    return true;
}

double ParamValues::real(const QString &key) const
{
    const ParamDesc *d = findParam(key);
    if (!d)
        return 0.0;
    bool ok = false;
    const double v = raw(key).toDouble(&ok);
    return ok && std::isfinite(v) ? std::clamp(v, d->min, d->max) : d->def;
}

int ParamValues::integer(const QString &key) const { return int(std::lround(real(key))); }

bool ParamValues::flag(const QString &key) const
{
    const QVariant v = raw(key);
    return v.typeId() == QMetaType::Bool ? v.toBool() : v.toDouble() != 0.0;
}

QString ParamValues::choice(const QString &key) const
{
    const ParamDesc *d = findParam(key);
    if (!d || d->choices.empty())
        return {};
    const QString v = raw(key).toString();
    for (const ParamChoice &c : d->choices)
        if (c.key == v)
            return v;
    return d->choices[size_t(d->def)].key;
}

int ParamValues::choiceIndex(const QString &key) const
{
    const ParamDesc *d = findParam(key);
    if (!d)
        return 0;
    const QString v = choice(key);
    for (size_t i = 0; i < d->choices.size(); ++i)
        if (d->choices[i].key == v)
            return int(i);
    return int(d->def);
}

Rgba ParamValues::colorValue(const QString &key) const
{
    const ParamDesc *d = findParam(key);
    const auto c = color::fromHex(raw(key).toString());
    if (c)
        return *c;
    return d ? color::fromHex(d->defColor).value_or(Rgba{}) : Rgba{};
}

bool ParamValues::set(const QString &key, const QVariant &value, QString *error)
{
    const ParamDesc *d = findParam(key);
    auto fail = [&](const QString &m) {
        if (error)
            *error = m;
        return false;
    };
    if (!d)
        return fail(QStringLiteral("Réglage inconnu : %1").arg(key));
    switch (d->type) {
    case ParamType::Choice: {
        const QString k = value.toString();
        for (const ParamChoice &c : d->choices)
            if (c.key == k) {
                m_values.insert(key, k);
                return true;
            }
        bool ok = false;
        const int idx = value.toInt(&ok);
        if (ok && idx >= 0 && idx < int(d->choices.size())) {
            m_values.insert(key, d->choices[size_t(idx)].key);
            return true;
        }
        return fail(QStringLiteral("Valeur « %1 » invalide pour %2").arg(k, key));
    }
    case ParamType::Color: {
        if (!color::fromHex(value.toString()))
            return fail(QStringLiteral("Couleur invalide pour %1 : %2 (#RRGGBB ou #AARRGGBB)").arg(key, value.toString()));
        m_values.insert(key, value.toString().toLower());
        return true;
    }
    case ParamType::Bool: {
        const QString t = value.toString().toLower();
        if (value.typeId() == QMetaType::Bool)
            m_values.insert(key, value.toBool());
        else if (t == QLatin1String("true") || t == QLatin1String("1") || t == QLatin1String("oui"))
            m_values.insert(key, true);
        else if (t == QLatin1String("false") || t == QLatin1String("0") || t == QLatin1String("non"))
            m_values.insert(key, false);
        else
            return fail(QStringLiteral("Booléen attendu pour %1").arg(key));
        return true;
    }
    case ParamType::Int:
    case ParamType::Real: {
        bool ok = false;
        const double x = value.toDouble(&ok);
        if (!ok || !std::isfinite(x))
            return fail(QStringLiteral("Nombre attendu pour %1").arg(key));
        const double c = std::clamp(x, d->min, d->max);
        if (d->type == ParamType::Int)
            m_values.insert(key, int(std::lround(c)));
        else
            m_values.insert(key, c);
        return true;
    }
    }
    return false;
}

bool ParamValues::setFromText(const QString &key, const QString &text, QString *error)
{
    return set(key, QVariant(text), error);
}

void ParamValues::reset(const QString &key) { m_values.remove(key); }

bool ParamValues::isDefault(const QString &key) const { return !m_values.contains(key); }

bool ParamValues::visible(const ParamDesc &d) const
{
    if (d.visibleIf.isEmpty())
        return true;
    for (const QString &alt : d.visibleIf.split(QLatin1Char(';'), Qt::SkipEmptyParts))
        if (conditionHolds(*this, alt))
            return true;
    return false;
}

QJsonObject ParamValues::toJson() const
{
    QJsonObject o;
    for (auto it = m_values.constBegin(); it != m_values.constEnd(); ++it)
        o.insert(it.key(), QJsonValue::fromVariant(it.value()));
    return o;
}

ParamValues ParamValues::fromJson(const QJsonObject &o, QStringList *warnings)
{
    ParamValues v;
    for (auto it = o.constBegin(); it != o.constEnd(); ++it) {
        QString error;
        if (!v.set(it.key(), it.value().toVariant(), &error) && warnings)
            *warnings << error;
    }
    return v;
}

} // namespace ligt
