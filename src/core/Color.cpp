#include "Color.h"

#include <QRegularExpression>
#include <algorithm>
#include <cmath>

namespace ligt::color {

namespace {
float clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
constexpr float kPi = 3.14159265358979f;

struct Lin { float r, g, b; };

Lin toLin(const Rgba &c) { return {toLinear(c.r), toLinear(c.g), toLinear(c.b)}; }

OkLab linToLab(const Lin &c)
{
    const float l = 0.4122214708f * c.r + 0.5363325363f * c.g + 0.0514459929f * c.b;
    const float m = 0.2119034982f * c.r + 0.6806995451f * c.g + 0.1073969566f * c.b;
    const float s = 0.0883024619f * c.r + 0.2817188376f * c.g + 0.6299787005f * c.b;
    const float l_ = std::cbrt(l), m_ = std::cbrt(m), s_ = std::cbrt(s);
    return {0.2104542553f * l_ + 0.7936177850f * m_ - 0.0040720468f * s_,
            1.9779984951f * l_ - 2.4285922050f * m_ + 0.4505937099f * s_,
            0.0259040371f * l_ + 0.7827717662f * m_ - 0.8086757660f * s_};
}

Lin labToLin(const OkLab &c)
{
    const float l_ = c.L + 0.3963377774f * c.a + 0.2158037573f * c.b;
    const float m_ = c.L - 0.1055613458f * c.a - 0.0638541728f * c.b;
    const float s_ = c.L - 0.0894841775f * c.a - 1.2914855480f * c.b;
    const float l = l_ * l_ * l_, m = m_ * m_ * m_, s = s_ * s_ * s_;
    return {+4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s,
            -1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s,
            -0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s};
}
} // namespace

float toLinear(float c)
{
    return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
}

float toSrgb(float c)
{
    return c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(std::max(c, 0.0f), 1.0f / 2.4f) - 0.055f;
}

OkLab toOkLab(const Rgba &c) { return linToLab(toLin(c)); }

Rgba fromOkLabUnclamped(const OkLab &lab, float alpha)
{
    const Lin l = labToLin(lab);
    auto enc = [](float v) { return v < 0.0f ? -toSrgb(-v) : toSrgb(v); };
    return {enc(l.r), enc(l.g), enc(l.b), alpha};
}

bool inGamut(const OkLab &lab, float eps)
{
    const Lin l = labToLin(lab);
    return l.r >= -eps && l.r <= 1.0f + eps && l.g >= -eps && l.g <= 1.0f + eps && l.b >= -eps && l.b <= 1.0f + eps;
}

OkLch toOkLch(const Rgba &c)
{
    const OkLab lab = toOkLab(c);
    const float C = std::sqrt(lab.a * lab.a + lab.b * lab.b);
    float h = std::atan2(lab.b, lab.a) * 180.0f / kPi;
    return {lab.L, C, wrapHue(h)};
}

OkLab fromLch(const OkLch &lch)
{
    const float rad = lch.h * kPi / 180.0f;
    return {lch.L, lch.C * std::cos(rad), lch.C * std::sin(rad)};
}

Rgba fromOkLch(const OkLch &lch, float alpha)
{
    OkLch c = lch;
    c.L = clamp01(c.L);
    c.C = std::max(c.C, 0.0f);
    if (!inGamut(fromLch(c))) {
        float lo = 0.0f, hi = c.C;
        for (int i = 0; i < 24; ++i) {
            const float mid = 0.5f * (lo + hi);
            c.C = mid;
            if (inGamut(fromLch(c)))
                lo = mid;
            else
                hi = mid;
        }
        c.C = lo;
    }
    Rgba out = fromOkLabUnclamped(fromLch(c), alpha);
    out.r = clamp01(out.r);
    out.g = clamp01(out.g);
    out.b = clamp01(out.b);
    return out;
}

float luminance(const Rgba &c)
{
    return 0.2126f * toLinear(c.r) + 0.7152f * toLinear(c.g) + 0.0722f * toLinear(c.b);
}

float contrast(float y1, float y2)
{
    const float hi = std::max(y1, y2), lo = std::min(y1, y2);
    return (hi + 0.05f) / (lo + 0.05f);
}

float contrast(const Rgba &fg, const Rgba &bg)
{
    const Rgba b = opaque(bg);
    return contrast(luminance(over(fg, b)), luminance(b));
}

Rgba over(const Rgba &top, const Rgba &bottom)
{
    const float a = top.a + bottom.a * (1.0f - top.a);
    if (a <= 1e-6f)
        return {0.0f, 0.0f, 0.0f, 0.0f};
    auto ch = [&](float t, float b) { return (t * top.a + b * bottom.a * (1.0f - top.a)) / a; };
    return {ch(top.r, bottom.r), ch(top.g, bottom.g), ch(top.b, bottom.b), a};
}

Rgba withAlpha(Rgba c, float a)
{
    c.a = clamp01(a);
    return c;
}

Rgba opaque(const Rgba &c) { return {c.r, c.g, c.b, 1.0f}; }

Rgba mixOk(const Rgba &a, const Rgba &b, float t)
{
    const OkLab la = toOkLab(a), lb = toOkLab(b);
    const OkLab m{la.L + (lb.L - la.L) * t, la.a + (lb.a - la.a) * t, la.b + (lb.b - la.b) * t};
    Rgba out = fromOkLabUnclamped(m, a.a + (b.a - a.a) * t);
    out.r = clamp01(out.r);
    out.g = clamp01(out.g);
    out.b = clamp01(out.b);
    return out;
}

Rgba quantized(const Rgba &c)
{
    auto q = [](float v) { return std::round(clamp01(v) * 255.0f) / 255.0f; };
    return {q(c.r), q(c.g), q(c.b), q(c.a)};
}

QString toHex(const Rgba &c)
{
    auto b8 = [](float v) { return int(std::lround(clamp01(v) * 255.0f)); };
    const int a = b8(c.a);
    auto hex2 = [](int v) { return QStringLiteral("%1").arg(v, 2, 16, QLatin1Char('0')); };
    QString s = QStringLiteral("#");
    if (a != 255)
        s += hex2(a);
    s += hex2(b8(c.r)) + hex2(b8(c.g)) + hex2(b8(c.b));
    return s.toLower();
}

std::optional<Rgba> fromHex(const QString &text)
{
    static const QRegularExpression pattern(QStringLiteral("^#[0-9a-fA-F]{6}([0-9a-fA-F]{2})?$"));
    const QString t = text.trimmed();
    if (!pattern.match(t).hasMatch())
        return std::nullopt;
    auto byte = [&](int i) { return t.mid(i, 2).toInt(nullptr, 16) / 255.0f; };
    if (t.size() == 7)
        return Rgba{byte(1), byte(3), byte(5), 1.0f};
    return Rgba{byte(3), byte(5), byte(7), byte(1)};
}

QColor toQColor(const Rgba &c)
{
    return QColor::fromRgbF(clamp01(c.r), clamp01(c.g), clamp01(c.b), clamp01(c.a));
}

Rgba fromQColor(const QColor &c)
{
    const QColor rgb = c.toRgb();
    return {float(rgb.redF()), float(rgb.greenF()), float(rgb.blueF()), float(rgb.alphaF())};
}

Rgba fromRgb8(int r, int g, int b, int a) { return {r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f}; }

float wrapHue(float h)
{
    h = std::fmod(h, 360.0f);
    return h < 0.0f ? h + 360.0f : h;
}

float hueDistance(float h1, float h2)
{
    const float d = std::fabs(wrapHue(h1) - wrapHue(h2));
    return d > 180.0f ? 360.0f - d : d;
}

} // namespace ligt::color
