#include "D3D11Renderer.h"

#include "D3D11Engine.h"

#include <QDebug>

namespace ligt {

namespace {

class D3D11Renderer final : public Renderer {
public:
    explicit D3D11Renderer(std::unique_ptr<gpu::D3D11Engine> engine) : m_engine(std::move(engine)) {}

    RendererInfo info() const override
    {
        const gpu::AdapterInfo &a = m_engine->adapter();
        RendererInfo i;
        i.gpu = !a.warp;
        i.software = a.warp;
        const QString name = QString::fromStdWString(a.description).trimmed();
        if (a.warp)
            i.name = QStringLiteral("WARP — Direct3D 11 logiciel (aucune carte compatible)");
        else
            i.name = QStringLiteral("GPU Direct3D 11 — %1 (%2 Mio)").arg(name).arg(a.dedicatedVideoMemory / (1024 * 1024));
        i.name += a.precompiledShaders ? QStringLiteral(" · shaders précompilés (fxc)")
                                       : QStringLiteral(" · shaders compilés au lancement (cache disque)");
        if (m_failed)
            i.name += QStringLiteral(" — périphérique perdu, rendu CPU");
        return i;
    }

    std::vector<QImage> renderIcons(const std::vector<IconJob> &jobs, QString *error) override
    {
        if (m_failed)
            return cpu()->renderIcons(jobs, error);
        std::vector<QImage> out;
        std::vector<QImage> glyphs, backdrops;
        std::vector<gpu::IconTask> tasks;
        out.reserve(jobs.size());
        glyphs.reserve(jobs.size());
        backdrops.reserve(jobs.size());
        tasks.reserve(jobs.size());
        for (const IconJob &j : jobs) {
            glyphs.push_back(j.glyph.format() == QImage::Format_Alpha8 ? j.glyph : j.glyph.convertToFormat(QImage::Format_Alpha8));
            backdrops.push_back(j.backdrop.isNull() ? QImage() : j.backdrop.convertToFormat(QImage::Format_RGBA8888));
            out.emplace_back(j.size, j.size, QImage::Format_ARGB32_Premultiplied);
            gpu::IconTask t;
            t.params = j.params;
            const QImage &g = glyphs.back();
            t.glyph = {g.constBits(), g.width(), g.height(), int(g.bytesPerLine())};
            const QImage &b = backdrops.back();
            if (!b.isNull())
                t.backdrop = {b.constBits(), b.width(), b.height(), int(b.bytesPerLine())};
            t.glyphSoftSigma = j.glyphSoftSigma;
            t.size = j.size;
            t.output = out.back().bits();
            t.outputStride = int(out.back().bytesPerLine());
            tasks.push_back(t);
        }
        std::string err;
        if (!m_engine->renderIcons(tasks, &err)) {
            degrade(err);
            if (error)
                *error = QString::fromStdString(err);
            return cpu()->renderIcons(jobs, error);
        }
        return out;
    }

    QImage renderWallpaper(const WallJob &job, QString *error) override
    {
        if (m_failed)
            return cpu()->renderWallpaper(job, error);
        QImage out(job.size, QImage::Format_RGB32);
        const QImage src = job.source.isNull() ? QImage() : job.source.convertToFormat(QImage::Format_RGBA8888);
        gpu::ImageView view{src.constBits(), src.width(), src.height(), int(src.bytesPerLine())};
        std::string err;
        if (!m_engine->renderWallpaper(job.params, src.isNull() ? nullptr : &view, job.size.width(), job.size.height(), out.bits(),
                                       int(out.bytesPerLine()), &err)) {
            degrade(err);
            if (error)
                *error = QString::fromStdString(err);
            return cpu()->renderWallpaper(job, error);
        }
        return out;
    }

private:
    void degrade(const std::string &err)
    {
        qWarning().noquote() << QStringLiteral("LIGT : rendu Direct3D 11 interrompu (%1), bascule sur le CPU.")
                                    .arg(QString::fromStdString(err));
        m_failed = true;
    }
    Renderer *cpu()
    {
        if (!m_cpu)
            m_cpu = createCpuRenderer();
        return m_cpu.get();
    }

    std::unique_ptr<gpu::D3D11Engine> m_engine;
    std::unique_ptr<Renderer> m_cpu;
    bool m_failed = false;
};

} // namespace

std::unique_ptr<Renderer> createD3D11Renderer(D3D11Mode mode, QString *why)
{
    auto engine = std::make_unique<gpu::D3D11Engine>();
    std::string err;
    const gpu::AdapterPreference pref = mode == D3D11Mode::Warp ? gpu::AdapterPreference::Warp
                                        : mode == D3D11Mode::PowerSaving ? gpu::AdapterPreference::MinimumPower
                                                                         : gpu::AdapterPreference::HighPerformance;
    if (!engine->initialize(pref, &err)) {
        if (why)
            *why = QString::fromStdString(err);
        return nullptr;
    }
    return std::make_unique<D3D11Renderer>(std::move(engine));
}

} // namespace ligt
