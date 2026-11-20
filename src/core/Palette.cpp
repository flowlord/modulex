#include "Palette.h"

#include <QHash>
#include <algorithm>
#include <cmath>

namespace ligt {

namespace {
struct TokenInfo {
    const char *key;
    const char *label;
    const char *usage;
};

const TokenInfo kTokens[kTokenCount] = {
    {"textPrimary", "Texte principal", "Entrées du XMB, nom de catégorie, heure, titres des panneaux"},
    {"textSecondary", "Texte secondaire", "Descriptions, messages des dialogues, corps des notifications"},
    {"textDim", "Texte discret", "Date, indicateurs, entrées désactivées, libellés discrets"},
    {"accent", "Accent", "Icône Agent, réseau actif, volume, bordures actives, bouton confirmé"},
    {"danger", "Danger", "Notification urgente, batterie faible, bouton fermer survolé"},
    {"plateSelected", "Plaque de sélection", "Fond de l'entrée sélectionnée du XMB et des boutons"},
    {"hairline", "Liseré", "Bordures des panneaux, cartes et boutons"},
    {"surface", "Surface", "Panneaux, dialogues, notifications, dégradé de la barre d'état"},
    {"surfaceAlt", "Surface secondaire", "Cartes de la galerie, champ de recherche, actions"},
    {"overlay", "Voile", "Voile derrière les dialogues, ombre des textes en relief (thème sombre)"},
    {"accentText", "Texte sur accent", "Numéros de la barre d'applications, croix de fermeture survolée"},
    {"backgroundBase", "Fond de base", "Fenêtre, bandes autour du fond (thème clair), démarrage"},
};

Rgba opaqueOver(const Rgba &c, const Rgba &under) { return color::opaque(color::over(c, color::opaque(under))); }

float percentile(std::vector<float> &v, float p)
{
    if (v.empty())
        return 0.0f;
    const size_t k = size_t(p * float(v.size() - 1));
    std::nth_element(v.begin(), v.begin() + std::ptrdiff_t(k), v.end());
    return v[k];
}
} // namespace

const char *tokenKey(Token t) { return kTokens[int(t)].key; }
QString tokenLabel(Token t) { return QString::fromUtf8(kTokens[int(t)].label); }
QString tokenUsage(Token t) { return QString::fromUtf8(kTokens[int(t)].usage); }

std::optional<Token> tokenFromKey(const QString &key)
{
    for (int i = 0; i < kTokenCount; ++i)
        if (key == QLatin1String(kTokens[i].key))
            return tokenAt(i);
    if (key == QLatin1String("onAccent")) // alias de themes/README.md
        return Token::AccentText;
    return std::nullopt;
}

Palette Palette::quantized() const
{
    Palette q;
    for (int i = 0; i < kTokenCount; ++i)
        q.c[size_t(i)] = color::quantized(c[size_t(i)]);
    return q;
}

Palette osaiDefaultLight()
{
    Palette p;
    auto set = [&](Token t, const char *hex) { p[t] = *color::fromHex(QString::fromLatin1(hex)); };
    set(Token::TextPrimary, "#14295b");
    set(Token::TextSecondary, "#294675");
    set(Token::TextDim, "#526789");
    set(Token::Accent, "#1D46E1");
    set(Token::Danger, "#b92a3f");
    set(Token::PlateSelected, "#e6edf9");
    set(Token::Hairline, "#bfd0ee");
    set(Token::Surface, "#fafcffff");
    set(Token::SurfaceAlt, "#edf2fb");
    set(Token::Overlay, "#5c25365a");
    set(Token::AccentText, "#ffffff");
    set(Token::BackgroundBase, "#ffffff");
    return p;
}

Palette osaiDefaultDark()
{
    Palette p;
    auto set = [&](Token t, const char *hex) { p[t] = *color::fromHex(QString::fromLatin1(hex)); };
    set(Token::TextPrimary, "#f7fbff");
    set(Token::TextSecondary, "#dbeeff");
    set(Token::TextDim, "#b8d4e8");
    set(Token::Accent, "#d9fbff");
    set(Token::Danger, "#ff8d8d");
    set(Token::PlateSelected, "#2affffff");
    set(Token::Hairline, "#38ffffff");
    set(Token::Surface, "#fa0c1830");
    set(Token::SurfaceAlt, "#172c4a");
    set(Token::Overlay, "#aa000000");
    set(Token::AccentText, "#101820");
    set(Token::BackgroundBase, "#07182d");
    return p;
}

const std::vector<ContrastRule> &contrastRules()
{
    static const std::vector<ContrastRule> rules = [] {
        std::vector<ContrastRule> r;
        auto add = [&](const char *id, const char *label, Token fg, float op, BgKind bg, const char *zone,
                       Token bgToken, float aa, float aaa, RuleKind kind) {
            ContrastRule x;
            x.id = QString::fromLatin1(id);
            x.label = QString::fromUtf8(label);
            x.fg = fg;
            x.fgOpacity = op;
            x.bg = bg;
            x.zone = QString::fromLatin1(zone);
            x.bgToken = bgToken;
            x.minAA = aa;
            x.minAAA = aaa;
            x.kind = kind;
            r.push_back(x);
        };
        using T = Token;
        using B = BgKind;
        const RuleKind txt = RuleKind::Text, gfx = RuleKind::Graphic, deco = RuleKind::Decorative;
        // Sur le fond d'écran (XmbItem.qml, XmbCategory.qml, StatusBar.qml).
        add("xmb-items", "Entrées du XMB sur le fond (17 px, opacité 72 %)", T::TextPrimary, 0.72f, B::Wallpaper, "list", T::Surface, 4.5f, 7.0f, txt);
        add("xmb-selected", "Entrée sélectionnée sur sa plaque (22 px)", T::TextPrimary, 1.0f, B::PlateOverWallpaper, "selectedRow", T::Surface, 4.5f, 7.0f, txt);
        add("xmb-desc", "Description de l'entrée (13 px, opacité 84 %)", T::TextSecondary, 0.84f, B::PlateOverWallpaper, "selectedRow", T::Surface, 4.5f, 7.0f, txt);
        add("cat-label", "Nom de la catégorie sur le fond (15 px)", T::TextPrimary, 1.0f, B::Wallpaper, "categoryLabel", T::Surface, 4.5f, 7.0f, txt);
        add("clock", "Heure de la barre d'état (17 px gras)", T::TextPrimary, 1.0f, B::StatusBar, "statusBar", T::Surface, 4.5f, 7.0f, txt);
        add("status-dim", "Date et indicateurs (12–13 px)", T::TextDim, 1.0f, B::StatusBar, "statusBar", T::Surface, 4.5f, 7.0f, txt);
        add("status-accent", "Indicateur réseau actif (graphique)", T::Accent, 1.0f, B::StatusBar, "statusBar", T::Surface, 3.0f, 3.0f, gfx);
        add("agent-icon", "Icône animée Agent sur le fond (accent)", T::Accent, 1.0f, B::Wallpaper, "categoryRow", T::Surface, 3.0f, 3.0f, gfx);
        // Panneaux (DialogPanel, NotificationCard, ThemePanel, SearchPanel…).
        add("panel-title", "Titres des panneaux et dialogues", T::TextPrimary, 1.0f, B::Token, "", T::Surface, 4.5f, 7.0f, txt);
        add("panel-text", "Messages des dialogues, corps des notifications", T::TextSecondary, 1.0f, B::Token, "", T::Surface, 4.5f, 7.0f, txt);
        add("panel-dim", "Libellés discrets des panneaux (9–13 px)", T::TextDim, 1.0f, B::Token, "", T::Surface, 4.5f, 7.0f, txt);
        add("card-title", "Nom des cartes de la galerie des Them", T::TextPrimary, 1.0f, B::Token, "", T::SurfaceAlt, 4.5f, 7.0f, txt);
        add("card-text", "Auteur des cartes", T::TextSecondary, 1.0f, B::Token, "", T::SurfaceAlt, 4.5f, 7.0f, txt);
        add("card-dim", "Fichier des cartes (11 px)", T::TextDim, 1.0f, B::Token, "", T::SurfaceAlt, 4.5f, 7.0f, txt);
        add("card-selected", "Carte sélectionnée", T::TextPrimary, 1.0f, B::PlateOverToken, "", T::SurfaceAlt, 4.5f, 7.0f, txt);
        add("button-selected", "Bouton sélectionné d'un dialogue", T::TextPrimary, 1.0f, B::PlateOverToken, "", T::Surface, 4.5f, 7.0f, txt);
        add("button-accent", "Bouton de confirmation (texte accent, 15 px)", T::Accent, 1.0f, B::PlateOverToken, "", T::Surface, 4.5f, 7.0f, txt);
        add("accent-ui", "Volume, bordures actives (accent sur surface)", T::Accent, 1.0f, B::Token, "", T::Surface, 3.0f, 3.0f, gfx);
        add("accent-text", "Texte sur l'accent (11 px gras)", T::AccentText, 1.0f, B::Token, "", T::Accent, 4.5f, 7.0f, txt);
        add("danger-text", "Titre d'une notification urgente (14 px)", T::Danger, 1.0f, B::Token, "", T::Surface, 4.5f, 7.0f, txt);
        add("danger-status", "Batterie faible (graphique)", T::Danger, 1.0f, B::StatusBar, "statusBar", T::Surface, 3.0f, 3.0f, gfx);
        add("danger-close", "Croix de fermeture survolée (texte sur danger)", T::AccentText, 1.0f, B::Token, "", T::Danger, 3.0f, 3.0f, gfx);
        add("boot", "Écran de démarrage (texte sur fond de base)", T::TextPrimary, 1.0f, B::Token, "", T::BackgroundBase, 4.5f, 7.0f, txt);
        add("hairline", "Liserés visibles sur les panneaux", T::Hairline, 1.0f, B::Token, "", T::Surface, 1.3f, 1.3f, deco);
        add("selection-visible", "Sélection visible sur les panneaux", T::PlateSelected, 1.0f, B::Token, "", T::Surface, 1.15f, 1.15f, deco);
        return r;
    }();
    return rules;
}

int ContrastReport::failures(bool includeDecorative) const
{
    int n = 0;
    for (const ContrastResult &r : results)
        if (!r.passed && (includeDecorative || r.rule.kind != RuleKind::Decorative))
            ++n;
    return n;
}

const ContrastResult *ContrastReport::find(const QString &id) const
{
    for (const ContrastResult &r : results)
        if (r.rule.id == id)
            return &r;
    return nullptr;
}

Rgba effectivePlate(const Palette &p)
{
    Rgba plate = p[Token::PlateSelected];
    if (plate.a < 0.6f)
        return plate;
    const float c = color::contrast(color::luminance(plate), color::luminance(p[Token::TextPrimary]));
    if (c >= 2.5f)
        return plate;
    plate.a = 0.22f;
    return plate;
}

Rgba scrimmed(const ZoneSample &s, const ScrimSpec &scrim)
{
    if (scrim.amount <= 0.0f && scrim.statusAmount <= 0.0f)
        return s.color;
    auto smooth = [](float e0, float e1, float x) {
        const float t = std::clamp((x - e0) / (e1 - e0), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    };
    // Identique à scrim_weight() (fx_common.hlsli).
    const float v = smooth(scrim.top - scrim.feather, scrim.top + scrim.feather, s.v);
    const float h = 1.0f - scrim.rightFade * smooth(0.45f, 1.0f, s.u);
    // scrim_status_weight() : bande de la barre d'état.
    const float top = 1.0f - smooth(0.035f, 0.095f, s.v);
    const float k = std::clamp(scrim.amount * v * h + scrim.statusAmount * top, 0.0f, 1.0f);
    return {s.color.r + (scrim.color.r - s.color.r) * k, s.color.g + (scrim.color.g - s.color.g) * k,
            s.color.b + (scrim.color.b - s.color.b) * k, 1.0f};
}

ContrastResult evaluateRule(const ContrastRule &rule, const Palette &p, const WallpaperAnalysis *wp,
                            const ScrimSpec &scrim, ContrastLevel level)
{
    ContrastResult res;
    res.rule = rule;
    res.required = level == ContrastLevel::AAA ? rule.minAAA : rule.minAA;
    Rgba fg = p[rule.fg];
    fg.a *= rule.fgOpacity;
    const Rgba base = color::opaque(p[Token::BackgroundBase]);
    auto tokenBg = [&](Token t) { return opaqueOver(p[t], base); };
    const Rgba plate = effectivePlate(p);

    if (rule.bg == BgKind::Token || rule.bg == BgKind::PlateOverToken) {
        Rgba bg = tokenBg(rule.bgToken);
        if (rule.bg == BgKind::PlateOverToken)
            bg = opaqueOver(plate, bg);
        float c = 0.0f;
        if (rule.fg == Token::PlateSelected || rule.fg == Token::Hairline)
            c = color::contrast(color::luminance(opaqueOver(fg, bg)), color::luminance(bg));
        else
            c = color::contrast(fg, bg);
        res.measured = res.worst = c;
        res.passRatio = c >= res.required ? 1.0f : 0.0f;
        res.passed = c >= res.required - 1e-4f;
        return res;
    }

    // Fonds d'écran : contraste échantillon par échantillon.
    const Zone *zone = wp && wp->valid ? wp->zone(rule.zone) : nullptr;
    std::vector<Rgba> backgrounds;
    if (zone && !zone->samples.empty()) {
        backgrounds.reserve(zone->samples.size());
        for (const ZoneSample &s : zone->samples)
            backgrounds.push_back(scrimmed(s, scrim));
    } else {
        // Sans fond : la fenêtre montre backgroundBase.
        backgrounds.push_back(base);
    }
    std::vector<float> values;
    values.reserve(backgrounds.size());
    Rgba statusVeil = p[Token::Surface];
    statusVeil.a *= 0.5f; // milieu du dégradé surface → transparent (hauteur du texte)
    int pass = 0;
    float worst = 1e9f;
    for (const Rgba &w : backgrounds) {
        Rgba bg = w;
        if (rule.bg == BgKind::PlateOverWallpaper)
            bg = opaqueOver(plate, w);
        else if (rule.bg == BgKind::StatusBar)
            bg = opaqueOver(statusVeil, w);
        const float c = color::contrast(fg, bg);
        values.push_back(c);
        worst = std::min(worst, c);
        if (c >= res.required)
            ++pass;
    }
    res.worst = worst;
    res.measured = percentile(values, 0.02f);
    res.passRatio = float(pass) / float(values.size());
    res.passed = res.measured >= res.required - 1e-4f;
    return res;
}

ContrastReport evaluatePalette(const Palette &p, const WallpaperAnalysis *wp, const ScrimSpec &scrim,
                               ContrastLevel level)
{
    ContrastReport report;
    for (const ContrastRule &rule : contrastRules())
        report.results.push_back(evaluateRule(rule, p, wp, scrim, level));
    return report;
}

} // namespace ligt
