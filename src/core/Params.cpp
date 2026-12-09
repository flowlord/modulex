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

    group = u("Colors");
    choice("polarity", "Polarity", {C("auto", "Automatic (opposite the background)"), C("light", "Light"), C("dark", "Dark")}, 0,
           "", "Automatic: text lightness opposite the background, measured where OSAI draws it.");
    choice("harmony", "Accent harmony",
           {C("opposite", "Opposite (complementary)"), C("split", "Split complementary"), C("triadic", "Triadic"),
            C("analogous", "Analogous"), C("mono", "Monochrome")},
           0, "use_seed=0", "Hue of the accent relative to the dominant hue of the background.");
    flag("use_seed", "Force the accent color", false);
    colour("seed", "Forced accent", "#1e47e1", "use_seed=1");
    real("vividness", "Accent vividness", 0, 100, 1, 80, "%", "use_seed=0");
    choice("level", "Readability level", {C("aa", "WCAG AA (4.5:1)"), C("aaa", "WCAG AAA (7:1)")}, 0);
    flag("guarantee", "Guarantee readability", true, "",
         "Minimally corrects the lightness of a hand-picked color if it becomes unreadable.");
    choice("scrim_mode", "Readability scrim", {C("auto", "Automatic"), C("off", "Off"), C("manual", "Manual")}, 0,
           "", "Gently darkens (or lightens) the background under the XMB when the text alone is not enough.");
    real("scrim_amount", "Manual scrim", 0, 90, 1, 0, "%", "scrim_mode=manual");
    real("scrim_max", "Maximum automatic scrim", 0, 90, 1, 70, "%", "scrim_mode=auto");

    group = u("Shape");
    choice("shape", "Plate shape",
           {C("squircle", "Squircle (continuous corners)"), C("rounded", "Rounded square"), C("circle", "Circle")}, 0);
    real("squircle_n", "Squircle roundness", 3, 8, 0.1, 5, "", "shape=squircle", "4: very soft, 6: squarer.");
    real("corner", "Corner radius", 0, 50, 1, 24, "%", "shape=rounded");
    real("margin", "Margin around the plate", 2, 20, 0.5, 7.5, "%", "", "Room for the shadow and the glint.");
    real("bevel", "Largeur du biseau", 2, 45, 1, 16, "%");
    real("glyph_scale", "Pictogram size", 30, 80, 1, 54, "%");
    real("glyph_offset", "Pictogram offset", -10, 10, 0.5, 0, "%");

    group = u("Material");
    choice("material", "Effect",
           {C("flat", "Flat gradient"), C("metal", "Metal (Effects Studio)"), C("liquid", "Liquid glass"),
            C("frosted", "Frosted glass (blur)"), C("clear", "Transparent glass")},
           2);
    choice("base_color", "Base color", {C("accent", "Theme accent"), C("surface", "Theme surface"), C("custom", "Custom")},
           0, "material=flat|metal");
    colour("base_custom", "Custom base color", "#1e47e1", "base_color=custom&material=flat|metal");
    real("flat_gradient", "Gradient", 0, 30, 1, 12, "%", "material=flat");
    real("flat_gloss", "Brillance", 0, 100, 1, 45, "%", "material=flat");
    real("flat_rim", "Light edge", 0, 100, 1, 40, "%", "material=flat");
    choice("metal_type", "Type (composant Metal)",
           {C("badge", "Badge: light core under the pictogram"), C("ring", "Button: metal ring"), C("full", "Solid: pattern over the whole plate")},
           0, "material=metal", "The Badge and Circle button types of the Effects Studio, adapted to icons.");
    real("metal_core", "Light core", 0, 1, 0.01, 0.94, "", "material=metal&metal_type=badge");
    real("metal_ring", "Largeur de l'anneau", 4, 30, 0.5, 13, "%", "material=metal&metal_type=ring");
    choice("metal_color", "Metal color",
           {C("chromatic", "Chromatic"), C("silver", "Silver"), C("gold", "Gold"), C("theme", "Theme tint")}, 0,
           "material=metal;glyph_style=metal", "Presets of the osai-ui Metal component (light/dark depending on the theme).");
    real("metal_strength", "Metal strength", 0, 100, 1, 90, "%", "material=metal;glyph_style=metal");
    real("metal_scale", "Pattern scale", 0.6, 4, 0.05, 1.3, "×", "material=metal;glyph_style=metal");
    real("metal_phase", "Frozen pattern time", 0, 20, 0.05, 0.6, "s", "material=metal;glyph_style=metal",
         "Still image of the liquid metal: no animation is exported.");
    real("metal_angle", "Highlight angle", 0, 180, 1, 90, "°", "material=metal;glyph_style=metal");
    real("metal_distortion", "Distorsion", 0, 1, 0.01, 0.1, "", "material=metal;glyph_style=metal");
    real("metal_contour", "Contour", 0, 1, 0.01, 0.4, "", "material=metal;glyph_style=metal");
    real("metal_rim", "Top edge light", 0, 1, 0.01, 0.9, "", "material=metal;glyph_style=metal");
    real("metal_glint", "Glint", 0, 2, 0.05, 0.7, "×", "material=metal");
    real("metal_tint_amount", "Theme tint", 0, 1, 0.01, 0.55, "", "metal_color=theme");

    real("glass_refraction", "Refraction", 0, 100, 1, 55, "%", "material=liquid");
    real("glass_dispersion", "Dispersion chromatique", 0, 100, 1, 35, "%", "material=liquid");
    real("glass_zoom", "Grossissement", 100, 140, 1, 108, "%", "material=liquid");
    real("glass_blur", "Background blur", 0, 100, 1, 30, "%", "material=liquid");
    real("glass_tint", "Tint (accent)", 0, 100, 1, 16, "%", "material=liquid");
    real("glass_brightness", "Brightness", -50, 50, 1, 6, "%", "material=liquid");
    real("glass_specular", "Specular highlight", 0, 200, 1, 100, "%", "material=liquid");
    real("glass_rim", "Edge light", 0, 200, 1, 100, "%", "material=liquid");
    real("glass_caustic", "Caustique", 0, 100, 1, 35, "%", "material=liquid");
    real("glass_edge", "Edge thickness", 0, 100, 1, 50, "%", "material=liquid");
    real("glass_shininess", "Highlight sharpness", 8, 200, 1, 60, "", "material=liquid");
    real("glass_opacity", "Opacity (real transparency)", 5, 100, 1, 30, "%", "material=liquid&backdrop=transparent");

    choice("frost_tone", "Ton du givre",
           {C("auto", "Automatic"), C("milk", "Milk (light)"), C("smoke", "Smoke (dark)"), C("tinted", "Tinted (accent)")}, 0,
           "material=frosted", "Milk and smoke reuse the glass of OSAI's Files folders.");
    real("frost_amount", "Frost density", 0, 100, 1, 60, "%", "material=frosted");
    real("frost_blur", "Background blur", 0, 100, 1, 70, "%", "material=frosted");
    real("frost_grain", "Grain", 0, 100, 1, 35, "%", "material=frosted");
    real("frost_sheen", "Reflet", 0, 100, 1, 40, "%", "material=frosted");
    real("frost_hairline", "Edge light", 0, 100, 1, 70, "%", "material=frosted");
    real("frost_opacity", "Opacity (real transparency)", 10, 100, 1, 80, "%", "material=frosted&backdrop=transparent");

    real("clear_tint", "Body opacity", 0, 60, 1, 12, "%", "material=clear");
    real("clear_edge", "Edge thickness", 0, 100, 1, 45, "%", "material=clear");
    real("clear_specular", "Specular highlight", 0, 200, 1, 120, "%", "material=clear");
    real("clear_rim", "Edge light", 0, 200, 1, 110, "%", "material=clear");
    real("clear_caustic", "Caustique", 0, 100, 1, 30, "%", "material=clear");

    choice("backdrop", "Background seen through the glass",
           {C("adaptive", "Captured, adaptive"), C("local", "Captured at the active position"), C("transparent", "Real transparency")}, 0,
           "material=liquid|frosted",
           "Captured: the wallpaper is built into the icon (refraction, blur). Adaptive: average of the row, "
           "accurate wherever the icon sits in the XMB.");
    real("backdrop_adapt", "Row adaptation", 0, 100, 1, 65, "%", "backdrop=adaptive&material=liquid|frosted");
    flag("small_transparent", "Small icons with real transparency", true, "material=liquid|frosted",
         "List icons (40 px) scroll vertically: real transparency is more accurate there.");

    group = u("Light");
    real("light_angle", "Light direction", 0, 359, 1, 315, "°", "", "0°: top, clockwise (315°: top left).");
    real("light_elevation", "Light elevation", 10, 80, 1, 42, "°");

    group = u("Pictogram");
    choice("glyph_style", "Style",
           {C("auto", "Automatic"), C("ink", "Ink"), C("engraved", "Engraved"), C("embossed", "Embossed"),
            C("metal", "Metal"), C("glass", "Glass"), C("none", "None")},
           0);
    choice("glyph_ink", "Encre",
           {C("auto", "Automatic opposite"), C("text", "Main text"), C("accent", "Accent"),
            C("accent_text", "Text on accent"), C("white", "White"), C("black", "Black"), C("custom", "Custom")},
           0, "", "Automatic opposite: the color with the highest contrast against the plate, at least 3:1.");
    colour("glyph_custom", "Custom ink", "#ffffff", "glyph_ink=custom");
    real("glyph_depth", "Profondeur", 0, 100, 1, 45, "%");
    real("glyph_shadow", "Pictogram shadow", 0, 100, 1, 35, "%");

    group = u("Shadow");
    real("shadow_opacity", "Opacity", 0, 100, 1, 30, "%");
    real("shadow_blur", "Flou", 0, 20, 0.5, 4.5, "%");
    real("shadow_offset", "Vertical offset", 0, 10, 0.25, 2.2, "%");

    group = u("Filters");
    choice("filter", "Filtre",
           {C("none", "None"), C("mono", "Black & white"), C("sepia", "Sepia"), C("vintage", "Vintage"),
            C("duotone", "Duotone"), C("pastel", "Pastel"), C("vivid", "Vivid"), C("cold", "Cool"), C("warm", "Warm"),
            C("posterize", "Posterize"), C("pixel", "Pixel art"), C("invert", "Negative")},
           0, "", "Classic filters, applied after the effects (still image). The readability scrim "
                  "and the opposite colors are computed after the wallpaper filter: text stays readable.");
    {
        const char *on = "filter=mono|sepia|vintage|duotone|pastel|vivid|cold|warm|posterize|pixel|invert";
        choice("filter_target", "Apply to",
               {C("all", "Icons and wallpaper"), C("icons", "Icons"), C("wall", "Wallpaper")}, 0, on);
        real("filter_amount", "Filter strength", 0, 100, 1, 100, "%", on);
    }
    integer("filter_levels", "Levels per channel", 2, 8, 4, "filter=posterize");
    real("filter_pixel", "Pixel size", 2, 15, 0.5, 6, "%", "filter=pixel",
         "Block size in % of the icon; on the wallpaper, in quarters of a % of its height.");
    colour("filter_dark", "Shadow color", "#1d1a4f", "filter=duotone");
    colour("filter_light", "Highlight color", "#ffb07a", "filter=duotone");

    group = u("Wallpaper");
    choice("wall_source", "Source",
           {C("image", "Imported image"), C("gradient", "Gradient"), C("aurora", "Aurora"), C("metal", "Liquid metal"),
            C("bubbles", "Bulles de verre")},
           2);
    real("wall_focus_x", "Point focal horizontal", 0, 100, 1, 50, "%", "wall_source=image");
    real("wall_focus_y", "Point focal vertical", 0, 100, 1, 50, "%", "wall_source=image");
    real("wall_zoom", "Zoom", 100, 300, 1, 100, "%", "wall_source=image");
    real("gen_hue", "Generated wallpaper hue", 0, 359, 1, 264, "°", "wall_source=gradient|aurora|metal|bubbles",
         "264°: OSAI blue. The theme accent is then derived from this hue (harmony).");
    integer("gen_seed", "Seed", 0, 9999, 22, "wall_source=aurora|bubbles|gradient");
    real("gen_angle", "Gradient angle", 0, 359, 1, 35, "°", "wall_source=gradient");
    real("gen_scale", "Scale", 20, 300, 1, 100, "%", "wall_source=gradient|aurora|metal|bubbles");
    real("gen_intensity", "Intensity", 0, 100, 1, 80, "%", "wall_source=gradient|aurora|metal|bubbles");
    real("gen_phase", "Variante", 0, 20, 0.05, 3, "", "wall_source=aurora|metal");
    real("wall_brightness", "Brightness", -100, 100, 1, 0, "%");
    real("wall_contrast", "Contraste", -100, 100, 1, 0, "%");
    real("wall_saturation", "Saturation", -100, 100, 1, 0, "%");
    real("wall_tint", "Tint", 0, 100, 1, 0, "%");
    colour("wall_tint_color", "Tint color", "#1e47e1");
    real("wall_vignette", "Vignette", 0, 100, 1, 0, "%");
    real("wall_grain", "Grain", 0, 100, 1, 0, "%");

    group = u("Export");
    choice("osai_version", "Target OSAI version",
           {C("osai25", "OSAI 25 (WebP and official images)"), C("osai22", "OSAI 22 (shell_major 22, cible osai)"), C("osai21", "OSAI 21 et 22 (shell_major 21, cible osai-desktop)")}, 0,
           "", "OSAI 22 accepts both; OSAI 21 rejects shell_major 22 and the 'osai' target.");
    choice("export_bg_size", "Wallpaper resolution",
           {C("1920x1080", "1920 × 1080"), C("2560x1440", "2560 × 1440"), C("3840x2160", "3840 × 2160 (4K)")}, 0);
    choice("export_bg_format", "Wallpaper format", {C("jpg", "JPEG"), C("png", "PNG")}, 0);
    integer("export_jpeg_quality", "JPEG quality", 70, 100, 92, "export_bg_format=jpg");
    choice("export_icon_large", "Category icon size", {C("256", "256 px"), C("512", "512 px"), C("1024", "1024 px")}, 1);
    choice("export_icon_small", "Small icon size", {C("128", "128 px"), C("256", "256 px"), C("512", "512 px")}, 1);
    flag("set_explorer", "eXplorer icon", true);
    flag("set_agent", "Static Agent icon", false, "",
         "OSAI shows its native animated Thinking orbs icon by default: replacing it remains an explicit choice.");
    flag("set_interface", "Interface icons", true, "", "Credits, information, sign out, Wi-Fi, sleep, restart, lock, empty folder, unknown.");
    flag("set_submenus", "Settings submenus (SMn)", true, "",
         "The 21 SMn icons displayed by OSAI 22; legacy names (SM1, SM11, SM14, SM17, SM26–SM28) are no longer exported.");
    flag("include_recipe", "Embed the LIGT project", true, "",
         "Allows reopening and editing the theme in LIGT; OSAI ignores this file.");
    choice("preview_scene", "Gallery preview",
           {C("settings", "Desktop — Settings"), C("power", "Desktop — Power"), C("user", "Desktop — User"),
            C("dialog", "Dialog"), C("notifications", "Notifications"), C("gallery", "Theme gallery")},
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
        return fail(QStringLiteral("Unknown setting: %1").arg(key));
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
        return fail(QStringLiteral("Invalid value '%1' for %2").arg(k, key));
    }
    case ParamType::Color: {
        if (!color::fromHex(value.toString()))
            return fail(QStringLiteral("Invalid color for %1: %2 (#RRGGBB or #AARRGGBB)").arg(key, value.toString()));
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
            return fail(QStringLiteral("Boolean expected for %1").arg(key));
        return true;
    }
    case ParamType::Int:
    case ParamType::Real: {
        bool ok = false;
        const double x = value.toDouble(&ok);
        if (!ok || !std::isfinite(x))
            return fail(QStringLiteral("Number expected for %1").arg(key));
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
