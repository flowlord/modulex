#include "WallpaperAnalysis.h"

#include <QtGlobal>
#include <algorithm>
#include <cmath>

namespace ligt {

namespace {

constexpr int kWorkWidth = 960;
constexpr int kWorkHeight = 540;
constexpr int kMaxZoneSamples = 2048;

Rgba pixelAt(const QImage &img, int x, int y)
{
    const QRgb p = img.pixel(std::clamp(x, 0, img.width() - 1), std::clamp(y, 0, img.height() - 1));
    return color::fromRgb8(qRed(p), qGreen(p), qBlue(p));
}

// Moyenne d'une case de 2×2 pixels de l'image de travail (≈ 4×4 px à 1080p) :
// l'échelle d'un trait de texte, sans le bruit d'un pixel isolé.
Rgba boxAt(const QImage &img, int x, int y)
{
    float r = 0, g = 0, b = 0;
    for (int dy = 0; dy < 2; ++dy)
        for (int dx = 0; dx < 2; ++dx) {
            const Rgba c = pixelAt(img, x + dx, y + dy);
            r += c.r;
            g += c.g;
            b += c.b;
        }
    return {r / 4, g / 4, b / 4, 1.0f};
}

Zone sampleZone(const QImage &img, const QString &id, const QRectF &rect)
{
    Zone z;
    z.id = id;
    z.rect = rect;
    const int x0 = int(rect.left() * img.width()), x1 = int(std::ceil(rect.right() * img.width()));
    const int y0 = int(rect.top() * img.height()), y1 = int(std::ceil(rect.bottom() * img.height()));
    const int w = std::max(1, (x1 - x0) / 2), h = std::max(1, (y1 - y0) / 2);
    const int count = w * h;
    const int stride = std::max(1, int(std::ceil(std::sqrt(double(count) / kMaxZoneSamples))));
    float sr = 0, sg = 0, sb = 0;
    std::vector<float> lums;
    for (int j = 0; j < h; j += stride) {
        for (int i = 0; i < w; i += stride) {
            const int px = x0 + i * 2, py = y0 + j * 2;
            ZoneSample s;
            s.color = boxAt(img, px, py);
            s.u = (px + 1.0f) / img.width();
            s.v = (py + 1.0f) / img.height();
            z.samples.push_back(s);
            sr += s.color.r;
            sg += s.color.g;
            sb += s.color.b;
            lums.push_back(color::luminance(s.color));
        }
    }
    const float n = float(std::max<size_t>(1, z.samples.size()));
    z.mean = {sr / n, sg / n, sb / n, 1.0f};
    std::sort(lums.begin(), lums.end());
    auto pct = [&](float p) { return lums.empty() ? 0.0f : lums[size_t(p * (lums.size() - 1))]; };
    z.lumP05 = pct(0.05f);
    z.lumP50 = pct(0.50f);
    z.lumP95 = pct(0.95f);
    return z;
}

// k-moyennes en OKLab, initialisation déterministe (k-means++ à graine fixe).
std::vector<DominantColor> dominantColors(const QImage &img)
{
    std::vector<OkLab> pts;
    pts.reserve(64 * 36);
    for (int y = 0; y < 36; ++y)
        for (int x = 0; x < 64; ++x)
            pts.push_back(color::toOkLab(pixelAt(img, (x * img.width()) / 64 + 3, (y * img.height()) / 36 + 3)));
    const int k = 6;
    auto dist2 = [](const OkLab &a, const OkLab &b) {
        return (a.L - b.L) * (a.L - b.L) + (a.a - b.a) * (a.a - b.a) + (a.b - b.b) * (a.b - b.b);
    };
    std::vector<OkLab> centers;
    centers.push_back(pts[pts.size() / 2]);
    quint32 state = 0x9e3779b9U;
    auto rnd = [&]() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (state & 0xffffff) / float(0x1000000);
    };
    while (int(centers.size()) < k) {
        std::vector<float> d(pts.size());
        float total = 0;
        for (size_t i = 0; i < pts.size(); ++i) {
            float best = 1e9f;
            for (const OkLab &c : centers)
                best = std::min(best, dist2(pts[i], c));
            d[i] = best;
            total += best;
        }
        if (total <= 1e-9f)
            break;
        float pick = rnd() * total;
        size_t idx = 0;
        for (; idx + 1 < pts.size() && pick > d[idx]; ++idx)
            pick -= d[idx];
        centers.push_back(pts[idx]);
    }
    std::vector<int> assign(pts.size(), 0);
    for (int iter = 0; iter < 12; ++iter) {
        for (size_t i = 0; i < pts.size(); ++i) {
            float best = 1e9f;
            for (size_t c = 0; c < centers.size(); ++c) {
                const float d = dist2(pts[i], centers[c]);
                if (d < best) {
                    best = d;
                    assign[i] = int(c);
                }
            }
        }
        std::vector<OkLab> sum(centers.size());
        std::vector<int> cnt(centers.size(), 0);
        for (size_t i = 0; i < pts.size(); ++i) {
            OkLab &s = sum[assign[i]];
            s.L += pts[i].L;
            s.a += pts[i].a;
            s.b += pts[i].b;
            ++cnt[assign[i]];
        }
        for (size_t c = 0; c < centers.size(); ++c)
            if (cnt[c] > 0)
                centers[c] = {sum[c].L / cnt[c], sum[c].a / cnt[c], sum[c].b / cnt[c]};
    }
    std::vector<int> cnt(centers.size(), 0);
    for (int a : assign)
        ++cnt[a];
    std::vector<DominantColor> out;
    for (size_t c = 0; c < centers.size(); ++c) {
        if (cnt[c] == 0)
            continue;
        DominantColor d;
        d.color = color::fromOkLabUnclamped(centers[c]);
        d.color.r = std::clamp(d.color.r, 0.0f, 1.0f);
        d.color.g = std::clamp(d.color.g, 0.0f, 1.0f);
        d.color.b = std::clamp(d.color.b, 0.0f, 1.0f);
        d.lch = color::toOkLch(d.color);
        d.weight = float(cnt[c]) / float(pts.size());
        out.push_back(d);
    }
    std::sort(out.begin(), out.end(), [](const DominantColor &a, const DominantColor &b) { return a.weight > b.weight; });
    return out;
}

} // namespace

const Zone *WallpaperAnalysis::zone(const QString &id) const
{
    for (const Zone *z : {&list, &selectedRow, &categoryRow, &categoryLabel, &statusBar})
        if (z->id == id)
            return z;
    return nullptr;
}

float WallpaperAnalysis::dominantHue(float minChroma) const
{
    float best = -1.0f, score = 0.0f;
    for (const DominantColor &d : dominant) {
        if (d.lch.C < minChroma)
            continue;
        const float s = d.weight * (d.lch.C + 0.02f);
        if (s > score) {
            score = s;
            best = d.lch.h;
        }
    }
    return best;
}

WallpaperAnalysis analyzeWallpaper(const QImage &wallpaper)
{
    WallpaperAnalysis a;
    if (wallpaper.isNull())
        return a;
    a.working = wallpaper.scaled(kWorkWidth, kWorkHeight, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                    .convertToFormat(QImage::Format_RGB32);
    const XmbZones z = commonZones();
    a.list = sampleZone(a.working, QStringLiteral("list"), z.list);
    a.selectedRow = sampleZone(a.working, QStringLiteral("selectedRow"), z.selectedRow);
    a.categoryRow = sampleZone(a.working, QStringLiteral("categoryRow"), z.categoryRow);
    a.categoryLabel = sampleZone(a.working, QStringLiteral("categoryLabel"), z.categoryLabel);
    a.statusBar = sampleZone(a.working, QStringLiteral("statusBar"), z.statusBar);
    a.dominant = dominantColors(a.working);

    float r = 0, g = 0, b = 0, er = 0, eg = 0, eb = 0;
    int n = 0, en = 0;
    for (int y = 0; y < a.working.height(); y += 4) {
        for (int x = 0; x < a.working.width(); x += 4) {
            const Rgba c = pixelAt(a.working, x, y);
            r += c.r;
            g += c.g;
            b += c.b;
            ++n;
            if (x < 12 || y < 12 || x >= a.working.width() - 12 || y >= a.working.height() - 12) {
                er += c.r;
                eg += c.g;
                eb += c.b;
                ++en;
            }
        }
    }
    a.mean = {r / n, g / n, b / n, 1.0f};
    a.edgeMean = en ? Rgba{er / en, eg / en, eb / en, 1.0f} : a.mean;
    a.meanLuminance = color::luminance(a.mean);
    a.valid = true;
    return a;
}

} // namespace ligt
