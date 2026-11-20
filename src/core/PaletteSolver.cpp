#include "PaletteSolver.h"

#include <QHash>
#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace ligt {

namespace {

constexpr float kOsaiBlueHue = 264.0f; // #1E47E1 en OKLCH

const ContrastRule *ruleById(const QString &id)
{
    static const QHash<QString, const ContrastRule *> index = [] {
        QHash<QString, const ContrastRule *> h;
        for (const ContrastRule &r : contrastRules())
            h.insert(r.id, &r);
        return h;
    }();
    return index.value(id, nullptr);
}

struct Solver {
    const PaletteSettings &s;
    const WallpaperAnalysis *wp;
    Palette p;
    ScrimSpec scrim;
    bool light = false;
    float hueA = kOsaiBlueHue;   // accent (opposé au fond)
    float hueN = kOsaiBlueHue;   // neutres : surfaces et textes, en accord avec le fond
    float chromaA = 0.18f;
    float chromaN = 0.02f;
    QStringList notes;
    std::map<Token, Rgba> adjusted;

    bool pinned(Token t) const { return s.pinned.count(t) != 0; }
    bool locked(Token t) const { return pinned(t) && !s.guarantee; }

    bool pass(const Palette &pal, const ScrimSpec &sc, std::initializer_list<const char *> ids) const
    {
        const Palette q = pal.quantized();
        for (const char *id : ids) {
            const ContrastRule *r = ruleById(QString::fromLatin1(id));
            if (r && !evaluateRule(*r, q, wp, sc, s.level).passed)
                return false;
        }
        return true;
    }
    bool pass(std::initializer_list<const char *> ids) const { return pass(p, scrim, ids); }

    Rgba lch(float L, float C, float h, float a = 1.0f) const { return color::fromOkLch({L, C, h}, a); }

    void notePin(Token t, const Rgba &before)
    {
        if (!pinned(t) || color::toHex(before) == color::toHex(p[t]))
            return;
        if (!adjusted.count(t))
            adjusted[t] = s.pinned.at(t);
        notes << QStringLiteral("Couleur épinglée « %1 » corrigée pour rester lisible : %2 → %3")
                     .arg(tokenLabel(t), color::toHex(s.pinned.at(t)), color::toHex(p[t]));
    }

    // Déplace la clarté du jeton vers l'extrême jusqu'à satisfaire les règles,
    // au plus près de la valeur de départ. Teinte et chroma conservées.
    bool fixLightness(Token t, std::initializer_list<const char *> ids, bool towardLight, float limit)
    {
        if (locked(t) || pass(ids))
            return pass(ids);
        const Rgba before = p[t];
        const OkLch c = color::toOkLch(before);
        const float alpha = before.a;
        auto at = [&](float L) {
            Palette q = p;
            q[t] = color::fromOkLch({L, c.C, c.h}, alpha);
            return q;
        };
        const float extreme = towardLight ? std::max(limit, c.L) : std::min(limit, c.L);
        if (!pass(at(extreme), scrim, ids)) {
            p[t] = at(extreme)[t];
            notePin(t, before);
            return false;
        }
        float lo = c.L, hi = extreme;
        for (int i = 0; i < 20; ++i) {
            const float mid = 0.5f * (lo + hi);
            if (pass(at(mid), scrim, ids))
                hi = mid;
            else
                lo = mid;
        }
        p[t] = at(hi)[t];
        notePin(t, before);
        return true;
    }

    // Quantité minimale de voile (bande XMB ou barre d'état) rendant les règles lisibles.
    bool solveScrim(float ScrimSpec::*field, std::initializer_list<const char *> ids, float maximum)
    {
        if (pass(ids))
            return true;
        ScrimSpec trial = scrim;
        trial.*field = maximum;
        if (!pass(p, trial, ids)) {
            scrim.*field = maximum;
            return false;
        }
        float lo = scrim.*field, hi = maximum;
        for (int i = 0; i < 18; ++i) {
            const float mid = 0.5f * (lo + hi);
            trial.*field = mid;
            if (pass(p, trial, ids))
                hi = mid;
            else
                lo = mid;
        }
        scrim.*field = std::min(maximum, hi + 0.01f);
        return true;
    }

    void decidePolarity()
    {
        if (s.polarity != Polarity::Auto) {
            light = s.polarity == Polarity::Light;
            return;
        }
        if (!wp || !wp->valid) {
            light = false;
            notes << QStringLiteral("Aucun fond analysé : thème sombre par défaut.");
            return;
        }
        // Le texte le plus lisible sur la zone des entrées décide de la polarité.
        Palette probe = p;
        probe[Token::TextPrimary] = lch(0.975f, 0.01f, hueA);
        const ContrastRule *items = ruleById(QStringLiteral("xmb-items"));
        const float onWhite = evaluateRule(*items, probe, wp, scrim, s.level).measured;
        probe[Token::TextPrimary] = lch(0.22f, 0.03f, hueA);
        const float onDark = evaluateRule(*items, probe, wp, scrim, s.level).measured;
        light = onDark > onWhite;
        notes << (light ? QStringLiteral("Fond clair détecté : textes foncés, thème clair (fond affiché en « Fit »).")
                        : QStringLiteral("Fond sombre détecté : textes clairs, thème sombre (fond affiché en « Crop »)."));
    }

    void decideAccentHue()
    {
        const float wallHue = wp && wp->valid ? wp->dominantHue() : -1.0f;
        if (s.seedAccent) {
            const OkLch c = color::toOkLch(*s.seedAccent);
            hueA = c.h;
            chromaA = std::max(c.C, 0.04f);
            notes << QStringLiteral("Accent imposé : %1.").arg(color::toHex(*s.seedAccent));
        } else if (wallHue >= 0.0f) {
            hueA = harmonyHue(wallHue, s.harmony);
            chromaA = 0.08f + 0.14f * std::clamp(s.vividness, 0.0f, 1.0f);
            notes << QStringLiteral("Teinte dominante du fond %1° → accent %2 à %3°.")
                         .arg(int(std::lround(wallHue)))
                         .arg(harmonyLabel(s.harmony).toLower())
                         .arg(int(std::lround(hueA)));
        } else {
            hueA = kOsaiBlueHue;
            chromaA = 0.08f + 0.14f * std::clamp(s.vividness, 0.0f, 1.0f);
            notes << QStringLiteral("Fond neutre : accent dans le bleu d'OSAI.");
        }
        chromaN = std::clamp(chromaA * 0.22f, 0.008f, 0.035f);
        // Les neutres prennent la teinte du fond (harmonie), l'accent s'y oppose.
        hueN = wallHue >= 0.0f ? wallHue : hueA;
    }

    void baseColors()
    {
        const float h = hueN;
        if (light) {
            p[Token::Surface] = lch(0.985f, chromaN * 0.5f, h);
            p[Token::SurfaceAlt] = lch(0.952f, chromaN * 0.8f, h);
            p[Token::BackgroundBase] = wp && wp->valid ? color::opaque(wp->edgeMean) : lch(0.993f, chromaN * 0.3f, h);
            if (color::luminance(p[Token::BackgroundBase]) < 0.6f)
                p[Token::BackgroundBase] = lch(0.993f, chromaN * 0.3f, h);
            p[Token::Overlay] = lch(0.30f, chromaN * 1.5f, h, 0.36f);
            p[Token::TextPrimary] = lch(0.25f, std::min(0.06f, chromaA * 0.45f), h);
            p[Token::TextSecondary] = lch(0.36f, std::min(0.06f, chromaA * 0.4f), h);
            p[Token::TextDim] = lch(0.47f, std::min(0.05f, chromaA * 0.35f), h);
            p[Token::Accent] = lch(0.50f, chromaA, hueA);
            p[Token::Danger] = lch(0.52f, 0.19f, 25.0f);
        } else {
            p[Token::Surface] = lch(0.205f, chromaN, h, 0.96f);
            p[Token::SurfaceAlt] = lch(0.265f, chromaN * 1.1f, h);
            p[Token::BackgroundBase] = lch(0.145f, chromaN, h);
            p[Token::Overlay] = lch(0.10f, chromaN, h, 0.66f);
            p[Token::TextPrimary] = lch(0.975f, 0.012f, h);
            p[Token::TextSecondary] = lch(0.905f, 0.025f, h);
            p[Token::TextDim] = lch(0.80f, 0.03f, h);
            p[Token::Accent] = lch(0.74f, chromaA, hueA);
            p[Token::Danger] = lch(0.72f, 0.17f, 25.0f);
        }
        p[Token::AccentText] = lch(0.99f, 0.008f, hueA);
        p[Token::Hairline] = color::mixOk(color::opaque(p[Token::Surface]), light ? p[Token::Accent] : p[Token::TextPrimary], 0.32f);
        p[Token::PlateSelected] = light ? lch(0.93f, chromaN * 1.5f, h, 0.92f) : lch(0.975f, 0.01f, h, 0.18f);
        scrim.color = light ? lch(0.99f, 0.004f, h) : lch(0.08f, chromaN, h);
    }

    void applyPins()
    {
        for (const auto &[t, c] : s.pinned)
            p[t] = c;
    }

    void choosePlate()
    {
        if (locked(Token::PlateSelected))
            return;
        if (pinned(Token::PlateSelected)) {
            fixPlateAlpha(p[Token::PlateSelected]);
            return;
        }
        const float h = hueN;
        if (light) {
            // Plaque claire presque opaque, comme le thème intégré (#e6edf9).
            fixPlateAlpha(lch(0.93f, chromaN * 1.5f, h, 0.92f));
            return;
        }
        // Sombre : voile clair discret (OSAI) si le texte reste lisible…
        for (float a : {0.26f, 0.22f, 0.18f, 0.14f, 0.11f}) {
            Palette q = p;
            q[Token::PlateSelected] = lch(0.975f, 0.01f, h, a);
            if (pass(q, scrim, {"xmb-selected", "xmb-desc", "card-selected", "button-selected"})) {
                p[Token::PlateSelected] = q[Token::PlateSelected];
                return;
            }
        }
        // … sinon plaque de verre sombre teinté : elle protège le texte du fond.
        fixPlateAlpha(lch(0.24f, chromaN * 2.0f, h, 0.45f));
        notes << QStringLiteral("Plaque de sélection en verre sombre : le fond derrière la sélection est trop clair "
                                "pour un simple voile.");
    }

    void fixPlateAlpha(const Rgba &start)
    {
        Rgba plate = start;
        for (int i = 0; i < 24; ++i) {
            Palette q = p;
            q[Token::PlateSelected] = plate;
            if (pass(q, scrim, {"xmb-selected", "xmb-desc", "card-selected", "button-selected"}) || plate.a >= 0.97f)
                break;
            plate.a = std::min(0.97f, plate.a + 0.03f);
        }
        const Rgba before = p[Token::PlateSelected];
        p[Token::PlateSelected] = plate;
        notePin(Token::PlateSelected, before);
    }

    void chooseAccentText()
    {
        if (locked(Token::AccentText))
            return;
        if (!pinned(Token::AccentText)) {
            const Rgba white = lch(0.99f, 0.008f, hueA), dark = lch(0.17f, 0.03f, hueA);
            const Rgba acc = p[Token::Accent];
            p[Token::AccentText] = color::contrast(white, acc) >= color::contrast(dark, acc) ? white : dark;
        }
        if (pass({"accent-text"}))
            return;
        // Éloigner l'accent du texte qui le recouvre, dans le sens du thème.
        const bool textIsLight = color::luminance(p[Token::AccentText]) > 0.5f;
        fixLightness(Token::Accent, {"accent-text", "button-accent", "accent-ui"}, !textIsLight, textIsLight ? 0.12f : 0.97f);
    }

    void accentBestEffort()
    {
        // Icône Agent (orbes animées à la couleur d'accent) sur la rangée du fond.
        if (locked(Token::Accent) || pass({"agent-icon"}))
            return;
        const OkLch c = color::toOkLch(p[Token::Accent]);
        for (int i = 1; i <= 12; ++i) {
            const float L = light ? c.L - 0.03f * i : c.L + 0.02f * i;
            if (L < 0.08f || L > 0.97f)
                break;
            Palette q = p;
            q[Token::Accent] = color::fromOkLch({L, c.C, c.h});
            if (pass(q, scrim, {"agent-icon", "button-accent", "accent-ui", "status-accent"})) {
                p[Token::Accent] = q[Token::Accent];
                return;
            }
        }
        notes << QStringLiteral("L'icône Agent (couleur d'accent) reste peu contrastée sur la rangée des catégories.");
    }

    void run()
    {
        applyPins();
        decideAccentHue();
        decidePolarity();
        baseColors();
        applyPins();

        const bool canScrim = wp && wp->valid && s.scrim == ScrimMode::Auto;
        if (s.scrim == ScrimMode::Manual) {
            scrim.amount = std::clamp(s.scrimManual, 0.0f, 0.9f);
            scrim.statusAmount = scrim.amount * 0.6f;
        }

        // 1. Texte principal à l'opposé du fond, puis voile si nécessaire.
        const float textLimit = light ? 0.12f : 0.995f;
        fixLightness(Token::TextPrimary, {"panel-title", "card-title", "boot"}, !light, textLimit);
        if (!fixLightness(Token::TextPrimary, {"xmb-items", "cat-label", "clock", "panel-title", "card-title", "boot"},
                          !light, textLimit) && canScrim) {
            const bool ok = solveScrim(&ScrimSpec::amount, {"xmb-items", "cat-label"}, s.scrimMax);
            const bool ok2 = solveScrim(&ScrimSpec::statusAmount, {"clock"}, s.scrimMax);
            if (scrim.amount > 0.0f)
                notes << QStringLiteral("Voile de lisibilité de %1 % ajouté sous le XMB (fond trop chargé pour le texte seul).")
                             .arg(int(std::lround(scrim.amount * 100)));
            if (scrim.statusAmount > 0.0f)
                notes << QStringLiteral("Voile de %1 % sous la barre d'état.").arg(int(std::lround(scrim.statusAmount * 100)));
            if (!ok || !ok2)
                notes << QStringLiteral("Lisibilité limitée même avec le voile maximal : choisir un fond plus calme.");
        }

        // 2. Plaque de sélection, textes secondaires et discrets.
        choosePlate();
        fixLightness(Token::TextSecondary, {"xmb-desc", "panel-text", "card-text"}, !light, light ? 0.10f : 0.995f);
        if (!fixLightness(Token::TextDim, {"status-dim", "panel-dim", "card-dim"}, !light, light ? 0.10f : 0.995f) && canScrim)
            solveScrim(&ScrimSpec::statusAmount, {"clock", "status-dim"}, s.scrimMax);

        // 3. Accent, texte sur accent, danger.
        fixLightness(Token::Accent, {"button-accent", "accent-ui", "status-accent"}, !light, light ? 0.10f : 0.97f);
        chooseAccentText();
        accentBestEffort();
        fixLightness(Token::Danger, {"danger-text", "danger-status"}, !light, light ? 0.10f : 0.97f);
        fixLightness(Token::Hairline, {"hairline"}, !light, light ? 0.10f : 0.97f);
        // La plaque dépend des textes finaux : dernier contrôle.
        choosePlate();
    }
};

} // namespace

float harmonyHue(float baseHue, Harmony h)
{
    switch (h) {
    case Harmony::Opposite: return color::wrapHue(baseHue + 180.0f);
    case Harmony::Split: return color::wrapHue(baseHue + 150.0f);
    case Harmony::Triadic: return color::wrapHue(baseHue + 120.0f);
    case Harmony::Analogous: return color::wrapHue(baseHue + 30.0f);
    case Harmony::Monochrome: return color::wrapHue(baseHue);
    }
    return baseHue;
}

QString harmonyLabel(Harmony h)
{
    switch (h) {
    case Harmony::Opposite: return QStringLiteral("Opposée");
    case Harmony::Split: return QStringLiteral("Complémentaire divisée");
    case Harmony::Triadic: return QStringLiteral("Triadique");
    case Harmony::Analogous: return QStringLiteral("Analogue");
    case Harmony::Monochrome: return QStringLiteral("Monochrome");
    }
    return {};
}

QString polarityLabel(Polarity p)
{
    switch (p) {
    case Polarity::Auto: return QStringLiteral("Automatique");
    case Polarity::Light: return QStringLiteral("Clair");
    case Polarity::Dark: return QStringLiteral("Sombre");
    }
    return {};
}

SolvedPalette solvePalette(const PaletteSettings &settings, const WallpaperAnalysis *wallpaper)
{
    Solver solver{settings, wallpaper, {}, {}, false};
    solver.run();
    SolvedPalette out;
    out.palette = solver.p.quantized();
    out.light = out.palette.light();
    out.scrim = solver.scrim;
    out.accentHue = solver.hueA;
    out.wallpaperHue = wallpaper && wallpaper->valid ? wallpaper->dominantHue() : -1.0f;
    out.report = evaluatePalette(out.palette, wallpaper, out.scrim, settings.level);
    out.notes = solver.notes;
    out.adjustedPins = solver.adjusted;
    const int failures = out.report.failures();
    if (failures == 0)
        out.notes << QStringLiteral("Toutes les règles de lisibilité sont respectées (%1).")
                         .arg(settings.level == ContrastLevel::AAA ? QStringLiteral("WCAG AAA") : QStringLiteral("WCAG AA"));
    else
        out.notes << QStringLiteral("%1 règle(s) de lisibilité non respectée(s) : voir le tableau de contraste.").arg(failures);
    return out;
}

} // namespace ligt
