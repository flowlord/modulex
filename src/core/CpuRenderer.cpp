#include "CpuKernels.h"
#include "Renderer.h"

#include <QThread>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrentMap>
#include <algorithm>
#include <cmath>
#include <numeric>

namespace ligt {

namespace fx {

float FloatImage::sample1px(float2 p) const
{
    if (empty())
        return 0.0f;
    float x = std::clamp(p.x - 0.5f, 0.0f, float(w - 1));
    float y = std::clamp(p.y - 0.5f, 0.0f, float(h - 1));
    const int x0 = int(x), y0 = int(y);
    const int x1 = std::min(x0 + 1, w - 1), y1 = std::min(y0 + 1, h - 1);
    const float tx = x - float(x0), ty = y - float(y0);
    const float a = at(x0, y0) + (at(x1, y0) - at(x0, y0)) * tx;
    const float b = at(x0, y1) + (at(x1, y1) - at(x0, y1)) * tx;
    return a + (b - a) * ty;
}

float4 FloatImage::sample4uv(float2 uv) const
{
    if (empty())
        return float4(0.0f, 0.0f, 0.0f, 1.0f);
    const float x = std::clamp(uv.x * float(w) - 0.5f, 0.0f, float(w - 1));
    const float y = std::clamp(uv.y * float(h) - 0.5f, 0.0f, float(h - 1));
    const int x0 = int(x), y0 = int(y);
    const int x1 = std::min(x0 + 1, w - 1), y1 = std::min(y0 + 1, h - 1);
    const float tx = x - float(x0), ty = y - float(y0);
    float out[4];
    for (int c = 0; c < 4; ++c) {
        const float a = at(x0, y0, c) + (at(x1, y0, c) - at(x0, y0, c)) * tx;
        const float b = at(x0, y1, c) + (at(x1, y1, c) - at(x0, y1, c)) * tx;
        out[c] = a + (b - a) * ty;
    }
    return float4(out[0], out[1], out[2], out[3]);
}

FloatImage FloatImage::fromAlpha8(const QImage &img)
{
    FloatImage f;
    const QImage a = img.format() == QImage::Format_Alpha8 ? img : img.convertToFormat(QImage::Format_Alpha8);
    f.w = a.width();
    f.h = a.height();
    f.channels = 1;
    f.px.resize(size_t(f.w) * size_t(f.h));
    for (int y = 0; y < f.h; ++y) {
        const uchar *line = a.constScanLine(y);
        for (int x = 0; x < f.w; ++x)
            f.px[size_t(y * f.w + x)] = line[x] * (1.0f / 255.0f);
    }
    return f;
}

FloatImage FloatImage::fromRgba(const QImage &img)
{
    FloatImage f;
    const QImage a = img.convertToFormat(QImage::Format_RGBA8888);
    f.w = a.width();
    f.h = a.height();
    f.channels = 4;
    f.px.resize(size_t(f.w) * size_t(f.h) * 4);
    for (int y = 0; y < f.h; ++y) {
        const uchar *line = a.constScanLine(y);
        float *out = f.px.data() + size_t(y) * size_t(f.w) * 4;
        for (int i = 0; i < f.w * 4; ++i)
            out[i] = line[i] * (1.0f / 255.0f);
    }
    return f;
}

int blurRadius(float sigma) { return std::max(1, int(std::ceil(3.0f * std::max(sigma, 0.01f)))); }

FloatImage gaussianBlur(const FloatImage &src, float sigma)
{
    if (src.empty() || src.channels != 1)
        return src;
    const int r = blurRadius(sigma);
    const float s = std::max(sigma, 0.01f);
    const float inv = -0.5f / (s * s);
    std::vector<float> wts(size_t(2 * r + 1));
    for (int k = -r; k <= r; ++k)
        wts[size_t(k + r)] = std::exp(float(k * k) * inv);
    const float wsum = std::accumulate(wts.begin(), wts.end(), 0.0f);
    FloatImage tmp = src, out = src;
    // Horizontal puis vertical, bord prolongé (comme cs_blur.hlsl).
    for (int y = 0; y < src.h; ++y)
        for (int x = 0; x < src.w; ++x) {
            float acc = 0.0f;
            for (int k = -r; k <= r; ++k)
                acc += src.at(std::clamp(x + k, 0, src.w - 1), y) * wts[size_t(k + r)];
            tmp.px[size_t(y * src.w + x)] = acc / wsum;
        }
    for (int y = 0; y < src.h; ++y)
        for (int x = 0; x < src.w; ++x) {
            float acc = 0.0f;
            for (int k = -r; k <= r; ++k)
                acc += tmp.at(x, std::clamp(y + k, 0, src.h - 1)) * wts[size_t(k + r)];
            out.px[size_t(y * src.w + x)] = acc / wsum;
        }
    return out;
}

} // namespace fx

namespace {

inline uchar toByte(float v) { return uchar(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); }

class CpuRenderer final : public Renderer {
public:
    explicit CpuRenderer(int threads)
    {
        const int ideal = std::max(1, QThread::idealThreadCount());
        m_pool.setMaxThreadCount(threads > 0 ? threads : std::max(1, ideal - 1));
        m_pool.setThreadPriority(QThread::LowPriority);
    }

    RendererInfo info() const override
    {
        return {QStringLiteral("CPU de référence (%1 threads)").arg(m_pool.maxThreadCount()), false, true};
    }

    std::vector<QImage> renderIcons(const std::vector<IconJob> &jobs, QString *error) override
    {
        Q_UNUSED(error);
        std::vector<QImage> out;
        out.reserve(jobs.size());
        for (const IconJob &job : jobs)
            out.push_back(renderIcon(job));
        return out;
    }

    QImage renderWallpaper(const WallJob &job, QString *error) override
    {
        Q_UNUSED(error);
        const int w = job.size.width(), h = job.size.height();
        QImage out(w, h, QImage::Format_RGB32);
        fx::FloatImage src;
        if (!job.source.isNull()) {
            // Le GPU lit l'image complète avec ses mips ; ici, réduction préalable.
            const QImage scaled = job.source.size() == job.size
                                      ? job.source
                                      : job.source.scaled(job.size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            src = fx::FloatImage::fromRgba(scaled);
        }
        fx::WallKernel k;
        k.W = job.params;
        k.W.out0.x = 1.0f; // BGRA = Format_RGB32
        k.source = src.empty() ? nullptr : &src;
        parallelRows(h, [&](int y) {
            uchar *line = out.scanLine(y);
            for (int x = 0; x < w; ++x) {
                const fx::float4 c = k.WallOutput(k.WallShade(fx::float2(x + 0.5f, y + 0.5f)));
                line[x * 4 + 0] = toByte(c.x);
                line[x * 4 + 1] = toByte(c.y);
                line[x * 4 + 2] = toByte(c.z);
                line[x * 4 + 3] = 255;
            }
        });
        return out;
    }

private:
    template <typename Fn>
    void parallelRows(int rows, Fn fn)
    {
        // Bandes de lignes : peu de tâches, pas de faux partage.
        const int band = std::max(1, rows / (m_pool.maxThreadCount() * 4));
        std::vector<int> starts;
        for (int y = 0; y < rows; y += band)
            starts.push_back(y);
        QtConcurrent::blockingMap(&m_pool, starts, [&](int y0) {
            const int y1 = std::min(rows, y0 + band);
            for (int y = y0; y < y1; ++y)
                fn(y);
        });
    }

    QImage renderIcon(const IconJob &job)
    {
        const int s = job.size;
        QImage out(s, s, QImage::Format_ARGB32_Premultiplied);
        const fx::FloatImage glyph = fx::FloatImage::fromAlpha8(job.glyph);
        const fx::FloatImage soft = fx::gaussianBlur(glyph, job.glyphSoftSigma);
        const fx::FloatImage backdrop = job.backdrop.isNull() ? fx::FloatImage{} : fx::FloatImage::fromRgba(job.backdrop);
        fx::IconKernel k;
        k.U = job.params;
        k.U.out0.x = 1.0f; // BGRA = Format_ARGB32_Premultiplied
        k.glyph = &glyph;
        k.glyphSoft = &soft;
        k.backdrop = backdrop.empty() ? nullptr : &backdrop;
        parallelRows(s, [&](int y) {
            uchar *line = out.scanLine(y);
            for (int x = 0; x < s; ++x) {
                const fx::float4 c = k.IconOutput(k.IconShade(fx::float2(x + 0.5f, y + 0.5f)));
                line[x * 4 + 0] = toByte(c.x);
                line[x * 4 + 1] = toByte(c.y);
                line[x * 4 + 2] = toByte(c.z);
                line[x * 4 + 3] = toByte(c.w);
            }
        });
        return out;
    }

    QThreadPool m_pool;
};

} // namespace

std::unique_ptr<Renderer> createCpuRenderer(int threads) { return std::make_unique<CpuRenderer>(threads); }

} // namespace ligt
