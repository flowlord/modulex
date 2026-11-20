// Palette.h — les 12 jetons de couleur d'un thème OSAI et les règles de
// contraste qui en découlent. Chaque règle reproduit un usage réel du QML
// d'OSAI 22 (texte, opacité, fond) : la lisibilité est vérifiée là où le texte
// est réellement dessiné, y compris directement sur le fond d'écran.
#pragma once

#include "Color.h"
#include "WallpaperAnalysis.h"

#include <QString>
#include <array>
#include <optional>
#include <vector>

namespace ligt {

enum class Token : int {
    TextPrimary,
    TextSecondary,
    TextDim,
    Accent,
    Danger,
    PlateSelected,
    Hairline,
    Surface,
    SurfaceAlt,
    Overlay,
    AccentText,
    BackgroundBase,
};
inline constexpr int kTokenCount = 12;

const char *tokenKey(Token t);       // clé du manifeste : "textPrimary"…
QString tokenLabel(Token t);         // libellé français
QString tokenUsage(Token t);         // où OSAI l'utilise
std::optional<Token> tokenFromKey(const QString &key);
inline Token tokenAt(int i) { return static_cast<Token>(i); }

struct Palette {
    std::array<Rgba, kTokenCount> c{};
    Rgba &operator[](Token t) { return c[size_t(t)]; }
    const Rgba &operator[](Token t) const { return c[size_t(t)]; }
    // Theme.qml : thème clair si la luminance de surface dépasse 0,5. Le fond
    // d'écran est alors affiché en « Fit » (bandes backgroundBase), sinon « Crop ».
    bool light() const { return color::luminance((*this)[Token::Surface]) > 0.5f; }
    Palette quantized() const;
};

// Palettes intégrées d'OSAI 22 (ThemeManager::defaultStyle).
Palette osaiDefaultLight();
Palette osaiDefaultDark();

enum class RuleKind { Text, Graphic, Decorative };

enum class BgKind {
    Wallpaper,          // directement sur le fond (zone)
    PlateOverWallpaper, // plaque de sélection sur le fond
    StatusBar,          // dégradé surface → transparent de la barre d'état
    Token,              // aplat d'un jeton
    PlateOverToken,     // plaque de sélection sur un jeton
};

struct ContrastRule {
    QString id;
    QString label;
    Token fg = Token::TextPrimary;
    float fgOpacity = 1.0f;
    BgKind bg = BgKind::Token;
    QString zone;               // pour les fonds d'écran
    Token bgToken = Token::Surface;
    float minAA = 4.5f;
    float minAAA = 7.0f;
    RuleKind kind = RuleKind::Text;
};

const std::vector<ContrastRule> &contrastRules();

enum class ContrastLevel { AA, AAA };

struct ScrimSpec {
    float amount = 0.0f;       // bande du XMB
    float statusAmount = 0.0f; // bande de la barre d'état
    Rgba color{0, 0, 0, 1};
    // Géométrie de la bande (voir scrim_weight dans fx_common.hlsli).
    float top = 0.27f, feather = 0.08f, rightFade = 0.55f;
};

struct ContrastResult {
    ContrastRule rule;
    float required = 4.5f;
    float measured = 0.0f;   // 2e centile sur le fond, valeur exacte sur un aplat
    float worst = 0.0f;      // minimum absolu
    float passRatio = 1.0f;  // part des échantillons conformes
    bool passed = false;
};

struct ContrastReport {
    std::vector<ContrastResult> results;
    int failures(bool includeDecorative = false) const;
    const ContrastResult *find(const QString &id) const;
};

// Plaque effectivement affichée par OSAI (Theme.qml, readablePlate) : une
// plaque opaque (alpha ≥ 0,6) trop proche du texte devient translucide (22 %).
Rgba effectivePlate(const Palette &p);

// Couleur d'un échantillon de fond après le voile de lisibilité.
Rgba scrimmed(const ZoneSample &s, const ScrimSpec &scrim);

ContrastResult evaluateRule(const ContrastRule &rule, const Palette &p, const WallpaperAnalysis *wp,
                            const ScrimSpec &scrim, ContrastLevel level);
ContrastReport evaluatePalette(const Palette &p, const WallpaperAnalysis *wp, const ScrimSpec &scrim,
                               ContrastLevel level);

} // namespace ligt
