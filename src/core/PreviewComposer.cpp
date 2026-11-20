#include "PreviewComposer.h"

#include "IconSlots.h"
#include "OsaiFormat.h"
#include "Xmb.h"

#include <QDate>
#include <QFile>
#include <QFontDatabase>
#include <QFontInfo>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QLinearGradient>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QRawFont>
#include <QTextLayout>
#include <algorithm>
#include <cmath>

namespace ligt {

namespace {

using C = osai::XmbConstants;

QColor qc(const Rgba &c) { return color::toQColor(c); }
QColor qc(const Rgba &c, double opacity)
{
    QColor q = color::toQColor(c);
    q.setAlphaF(std::clamp(q.alphaF() * opacity, 0.0, 1.0));
    return q;
}

struct Row {
    QString label;
    QString desc;
    QString icon; // emplacement d'icône
    bool dimmed = false;
};

// --- Police d'OSAI intégrée (Ubuntu 0.83 : Regular, Medium, Bold) -----------
//
// Ubuntu-M.ttf porte deux jeux de noms : typographique « Ubuntu / Medium » et
// hérité « Ubuntu Light / Bold » (couplage de styles GDI). FreeType et
// fontconfig retiennent le premier ; DirectWrite (Windows) range la face sous
// « Bold », où elle se confond avec Ubuntu-B.ttf. La configuration de QFont de
// chaque graisse est donc choisie parmi des candidates et VÉRIFIÉE : la chasse
// de ses glyphes doit être celle du fichier attendu, mesurée directement dans
// le fichier (QRawFont). Aucune graisse n'est jamais synthétisée.

enum EmbeddedFace { FaceRegular, FaceMedium, FaceBold, FaceCount };

struct FaceConfig {
    QString family, styleName;
    int weight = QFont::Normal;
};

struct EmbeddedFaces {
    bool found[FaceCount] = {false, false, false};
    FaceConfig face[FaceCount];
};

// Écrit une seule fois par installPreviewFonts() (thread principal, avant tout
// rendu), lu ensuite par les threads de rendu.
EmbeddedFaces &embeddedFaces()
{
    static EmbeddedFaces e;
    return e;
}

constexpr double kProbePx = 48.0;
const QString &probeText()
{
    static const QString s = QStringLiteral("Paramètres Musique Vidéo Réseau Notifications Them");
    return s;
}

// Chasse sans crénage ni hinting : somme des avances de chaque caractère.
double designAdvance(const QFont &font)
{
    QFont f(font);
    f.setPixelSize(int(kProbePx));
    f.setHintingPreference(QFont::PreferNoHinting);
    const QFontMetricsF fm(f);
    double sum = 0;
    for (const QChar ch : probeText())
        sum += fm.horizontalAdvance(ch);
    return sum;
}

double fileAdvance(const QByteArray &data)
{
    const QRawFont raw(data, kProbePx, QFont::PreferNoHinting);
    if (!raw.isValid())
        return -1;
    double sum = 0;
    for (const QPointF &a : raw.advancesForGlyphIndexes(raw.glyphIndexesForString(probeText())))
        sum += a.x();
    return sum;
}

// Fichier intégré dessiné par une configuration, ou -1.
int identifyFace(const QFont &font, const double (&ref)[FaceCount])
{
    const double a = designAdvance(font);
    int best = -1;
    double bestDist = 1e9, gap = 1e9;
    for (int i = 0; i < FaceCount; ++i) {
        if (ref[i] <= 0)
            continue;
        for (int j = i + 1; j < FaceCount; ++j)
            if (ref[j] > 0)
                gap = std::min(gap, std::abs(ref[i] - ref[j]));
        const double d = std::abs(a - ref[i]);
        if (d < bestDist) {
            bestDist = d;
            best = i;
        }
    }
    return bestDist < 0.3 * gap ? best : -1;
}

void resolveEmbeddedFaces(const QByteArray (&data)[FaceCount], const int (&ids)[FaceCount])
{
    static const char *const kStyle[FaceCount] = {"Regular", "Medium", "Bold"};
    static const int kWeight[FaceCount] = {QFont::Normal, QFont::Medium, QFont::Bold};
    double ref[FaceCount];
    for (int i = 0; i < FaceCount; ++i)
        ref[i] = ids[i] >= 0 ? fileAdvance(data[i]) : -1;

    // Familles enregistrées par les fichiers intégrés : une police de repli du
    // système n'est jamais retenue, même à chasse voisine.
    QStringList embeddedFamilies;
    for (const int id : ids)
        if (id >= 0)
            embeddedFamilies += QFontDatabase::applicationFontFamilies(id);

    EmbeddedFaces &e = embeddedFaces();
    for (int i = 0; i < FaceCount; ++i) {
        if (ids[i] < 0 || ref[i] <= 0)
            continue;
        QList<FaceConfig> candidates;
        candidates.append({QStringLiteral("Ubuntu"), QString(), kWeight[i]});
        candidates.append({QStringLiteral("Ubuntu"), QLatin1String(kStyle[i]), kWeight[i]});
        for (const QString &family : QFontDatabase::applicationFontFamilies(ids[i]))
            for (const QString &style : QFontDatabase::styles(family))
                candidates.append({family, style, kWeight[i]}); // poids < 600 pour Medium : jamais de gras synthétique
        for (const FaceConfig &c : std::as_const(candidates)) {
            QFont f(c.family);
            if (!c.styleName.isEmpty())
                f.setStyleName(c.styleName);
            f.setWeight(QFont::Weight(c.weight));
            if (embeddedFamilies.contains(QFontInfo(f).family()) && identifyFace(f, ref) == i) {
                e.face[i] = c;
                e.found[i] = true;
                break;
            }
        }
    }
}

// Face intégrée servant une graisse du QML d'OSAI : DemiBold → Medium (comme Qt
// avec fontconfig sous OSAI), Bold si Medium est indisponible.
int faceForWeight(int weight)
{
    const EmbeddedFaces &e = embeddedFaces();
    int idx = weight < 450 ? FaceRegular : (weight < 650 && e.found[FaceMedium] ? FaceMedium : (weight >= 600 ? FaceBold : FaceRegular));
    return e.found[idx] ? idx : -1;
}

struct Ctx {
    QPainter &p;
    const PreviewInput &in;
    const Palette &pal;
    XmbGeometry g;
    QString family;
    bool light;

    QFont font(double px, int weight = QFont::Normal) const { return previewFont(family, px, weight); }

    // Texte, avec le style « Raised » du thème sombre (copie décalée d'un pixel
    // vers le bas à la couleur du voile, comme Qt Quick Text.Raised).
    void text(const QPointF &baselineLeft, const QString &s, const QFont &f, const QColor &col, bool raised) const
    {
        p.setFont(f);
        if (raised && !light) {
            p.setPen(qc(pal[Token::Overlay], col.alphaF()));
            p.drawText(baselineLeft + QPointF(0, 1), s);
        }
        p.setPen(col);
        p.drawText(baselineLeft, s);
    }
};

void drawPlaceholderIcon(QPainter &p, const QRectF &r, const Palette &pal, double opacity)
{
    p.save();
    p.setOpacity(opacity);
    QPen pen(qc(pal[Token::TextDim], 0.55), std::max(1.0, r.width() * 0.035));
    pen.setStyle(Qt::DashLine);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    const QRectF inner = r.adjusted(r.width() * 0.12, r.height() * 0.12, -r.width() * 0.12, -r.height() * 0.12);
    p.drawRoundedRect(inner, inner.width() * 0.22, inner.width() * 0.22);
    p.restore();
}

// Icône animée native de la catégorie Agent (Thinking orbs, couleur d'accent),
// représentée par une image fixe.
void drawOrbs(QPainter &p, const QRectF &r, const Rgba &accent, double opacity)
{
    p.save();
    p.setOpacity(opacity);
    p.setPen(Qt::NoPen);
    const QPointF c = r.center();
    const double s = r.width();
    const QPointF pts[3] = {c + QPointF(-0.14 * s, 0.08 * s), c + QPointF(0.13 * s, 0.1 * s), c + QPointF(0.0, -0.15 * s)};
    const double radii[3] = {0.24 * s, 0.2 * s, 0.18 * s};
    for (int i = 0; i < 3; ++i) {
        QRadialGradient gr(pts[i], radii[i]);
        gr.setColorAt(0.0, qc(color::mixOk(accent, Rgba{1, 1, 1, 1}, 0.35f), 0.95));
        gr.setColorAt(0.55, qc(accent, 0.75));
        gr.setColorAt(1.0, qc(accent, 0.0));
        p.setBrush(gr);
        p.drawEllipse(pts[i], radii[i], radii[i]);
    }
    p.restore();
}

void drawIcon(Ctx &x, const QString &slot, const QRectF &r, double opacity, bool categoryRow = false)
{
    const auto it = x.in.icons.find(slot);
    if (it != x.in.icons.end() && !it->second.isNull()) {
        x.p.save();
        x.p.setOpacity(opacity);
        x.p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        // OSAI réduit l'image avec mipmap : réduction de qualité équivalente.
        const QSize target = r.size().toSize() * 2;
        const QImage &src = it->second;
        const QImage scaled = src.width() > target.width() ? src.scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation) : src;
        x.p.drawImage(r, scaled);
        x.p.restore();
        return;
    }
    if (categoryRow && slot == QLatin1String("agent")) {
        drawOrbs(x.p, r, x.pal[Token::Accent], opacity);
        return;
    }
    drawPlaceholderIcon(x.p, r, x.pal, opacity);
}

void drawBackground(Ctx &x)
{
    QPainter &p = x.p;
    const QSize s = x.in.size;
    p.fillRect(QRect(QPoint(0, 0), s), qc(color::opaque(x.pal[Token::BackgroundBase])));
    if (x.in.wallpaper.isNull())
        return;
    // LegacyBackground.qml : Fit en thème clair, Crop en thème sombre.
    const QSizeF img = x.in.wallpaper.size();
    const double kFit = std::min(s.width() / img.width(), s.height() / img.height());
    const double kCrop = std::max(s.width() / img.width(), s.height() / img.height());
    const double k = x.light ? kFit : kCrop;
    const QSizeF d = img * k;
    const QRectF target((s.width() - d.width()) / 2, (s.height() - d.height()) / 2, d.width(), d.height());
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    if (std::abs(d.width() - img.width()) > 1.0)
        p.drawImage(target, x.in.wallpaper.scaled(d.toSize(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    else
        p.drawImage(target, x.in.wallpaper);
}

void drawStatusBar(Ctx &x)
{
    QPainter &p = x.p;
    const double w = x.in.size.width();
    QLinearGradient gr(0, 0, 0, C::statusBarHeight);
    Rgba top = x.pal[Token::Surface];
    gr.setColorAt(0.0, qc(top));
    top.a = 0.0f;
    gr.setColorAt(1.0, qc(top));
    p.fillRect(QRectF(0, 0, w, C::statusBarHeight), gr);
    const double cy = C::statusBarHeight / 2.0;
    // Barres de signal (accent quand le réseau est actif).
    double xx = 22;
    p.setPen(Qt::NoPen);
    for (int i = 0; i < 3; ++i) {
        const double h = 5 + i * 4;
        p.setBrush(qc(x.pal[Token::Accent], 0.95));
        p.drawRoundedRect(QRectF(xx + i * 7, cy + 6.5 - h, 4, h), 1, 1);
    }
    xx += 3 * 7 + 13;
    const QFont f12 = x.font(12);
    const QFontMetricsF fm12(f12);
    x.text(QPointF(xx, cy + fm12.ascent() / 2 - 1), QStringLiteral("Wi-Fi"), f12, qc(x.pal[Token::TextDim]), false);
    xx += fm12.horizontalAdvance(QStringLiteral("Wi-Fi")) + 16;
    // Haut-parleur.
    QPainterPath spk;
    spk.moveTo(xx, cy - 3);
    spk.lineTo(xx + 4, cy - 3);
    spk.lineTo(xx + 9, cy - 7);
    spk.lineTo(xx + 9, cy + 7);
    spk.lineTo(xx + 4, cy + 3);
    spk.lineTo(xx, cy + 3);
    spk.closeSubpath();
    p.setBrush(qc(x.pal[Token::TextSecondary]));
    p.drawPath(spk);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(qc(x.pal[Token::TextSecondary]), 1.6, Qt::SolidLine, Qt::RoundCap));
    p.drawArc(QRectF(xx + 6, cy - 5, 10, 10), -50 * 16, 100 * 16);
    p.drawArc(QRectF(xx + 4, cy - 8, 16, 16), -50 * 16, 100 * 16);
    // Date et heure.
    const QLocale fr(QLocale::French, QLocale::France);
    const QString date = fr.toString(QDate(2026, 11, 20), QStringLiteral("ddd d MMM"));
    const QString time = QStringLiteral("14:32");
    const QFont f13 = x.font(13), f17 = x.font(17, QFont::Bold);
    const QFontMetricsF fm13(f13), fm17(f17);
    const double tw = fm17.horizontalAdvance(time);
    const double dw = fm13.horizontalAdvance(date);
    const double right = w - 24;
    x.text(QPointF(right - tw, cy + fm17.ascent() / 2 - 2), time, f17, qc(x.pal[Token::TextPrimary]), true);
    x.text(QPointF(right - tw - 14 - dw, cy + fm13.ascent() / 2 - 1.5), date, f13, qc(x.pal[Token::TextDim]), false);
}

struct Category {
    const char *key;
    const char *label;
};
const Category kCategories[] = {{"user", "Utilisateur"}, {"settings", "Paramètres"}, {"explorer", "eXplorer"},
                                {"agent", "Agent"},      {"photo", "Photo"},         {"music", "Musique"},
                                {"video", "Vidéo"},      {"games", "Jeux"},          {"network", "Réseau"},
                                {"apps", "Applications"}, {"power", "Alimentation"}};
constexpr int kCategoryCount = int(sizeof(kCategories) / sizeof(kCategories[0]));

void drawCategories(Ctx &x, int selected)
{
    for (int i = 0; i < kCategoryCount; ++i) {
        const double offset = i - selected;
        const double dist = std::abs(offset);
        const double catOpacity = dist <= 3.0 ? 1.0 : std::max(0.0, 1.0 - (dist - 3.0) * 0.72);
        if (catOpacity <= 0.001)
            continue;
        const QString key = QString::fromLatin1(kCategories[i].key);
        if (offset == 0) {
            drawIcon(x, key, x.g.selectedIconBox(), catOpacity, true);
            const QFont f = x.font(15, QFont::DemiBold);
            const QFontMetricsF fm(f);
            const QString label = QString::fromUtf8(kCategories[i].label);
            const QRectF lb = x.g.categoryLabelBox(fm.horizontalAdvance(label));
            x.text(QPointF(lb.x(), lb.y() + fm.ascent()), label, f, qc(x.pal[Token::TextPrimary]), true);
        } else {
            drawIcon(x, key, x.g.idleIconBox(offset), catOpacity * C::idleOpacity, true);
        }
    }
}

void drawRows(Ctx &x, const std::vector<Row> &rows, int selected)
{
    QPainter &p = x.p;
    const Rgba plate = effectivePlate(x.pal);
    for (int i = 0; i < int(rows.size()); ++i) {
        const int k = i - selected;
        const double rowOpacity = x.g.edgeOpacity(k);
        if (rowOpacity <= 0.001)
            continue;
        const bool sel = k == 0;
        const Row &r = rows[size_t(i)];
        const double cy = x.g.rowCenterY(k);
        const QFont fl = x.font(sel ? 22 : 17, sel ? QFont::DemiBold : QFont::Normal);
        const QFont fd = x.font(13);
        const QFontMetricsF ml(fl), md(fd);
        const QString label = ml.elidedText(r.label, Qt::ElideRight, 500);
        const QString desc = md.elidedText(r.desc, Qt::ElideRight, 500);
        const double textW = std::max(ml.horizontalAdvance(label), sel && !desc.isEmpty() ? md.horizontalAdvance(desc) : 0.0);
        const double contentW = C::itemIcon + 14 + textW;
        p.save();
        p.setOpacity(rowOpacity);
        if (sel) {
            p.setPen(Qt::NoPen);
            p.setBrush(qc(plate));
            p.drawRoundedRect(QRectF(x.g.itemsX - 15, cy - C::plateHeight / 2, std::max(240.0, contentW + 42), C::plateHeight),
                              C::plateRadius, C::plateRadius);
        }
        drawIcon(x, r.icon, QRectF(x.g.itemsX, cy - C::itemIcon / 2, C::itemIcon, C::itemIcon), sel ? 1.0 : 0.72);
        const bool showDesc = sel && !desc.isEmpty();
        const double colH = ml.height() + (showDesc ? 1 + md.height() : 0);
        const double top = cy - colH / 2;
        const double tx = x.g.itemsX + C::itemIcon + 14;
        const double labelOpacity = sel ? 1.0 : (r.dimmed ? 0.48 : 0.72);
        const Rgba labelColor = r.dimmed ? x.pal[Token::TextDim] : x.pal[Token::TextPrimary];
        x.text(QPointF(tx, top + ml.ascent()), label, fl, qc(labelColor, labelOpacity), true);
        if (showDesc)
            x.text(QPointF(tx, top + ml.height() + 1 + md.ascent()), desc, fd, qc(x.pal[Token::TextSecondary], 0.84), false);
        p.restore();
    }
}

std::vector<Row> settingsRows(const PreviewInput &in)
{
    return {{QStringLiteral("Volume"), QStringLiteral("60 %"), QStringLiteral("SM5")},
            {QStringLiteral("Son de l'interface"), QStringLiteral("Activé"), QStringLiteral("SM6")},
            {QStringLiteral("Animations et effets"), QStringLiteral("Interface, démarrage"), QStringLiteral("SM7")},
            {QStringLiteral("Fenêtre et affichage"), QStringLiteral("Plein écran, barre d'applications…"), QStringLiteral("SM15")},
            {QStringLiteral("Notifications natives"), QStringLiteral("Actif  •  0 active(s)"), QStringLiteral("SM8")},
            {QStringLiteral("Effacer les notifications"), QStringLiteral("Aucune notification"), QStringLiteral("SM9"), true},
            {QStringLiteral("Them"), QStringLiteral("%1  •  aperçu disponible").arg(in.themeName), QStringLiteral("SM10")},
            {QStringLiteral("Dossier des Them"), QStringLiteral("Ajouter des fichiers .them"), QStringLiteral("SM16")},
            {QStringLiteral("Recharger les Them"), QStringLiteral("Détecter les nouveaux paquets .them"), QStringLiteral("SM12")},
            {QStringLiteral("Chemins de personnalisation"), QStringLiteral("Toutes les icônes du Them, des applications et les sons"), QStringLiteral("SM13")},
            {QStringLiteral("Réseau"), QStringLiteral("Wi-Fi"), QStringLiteral("SM21")},
            {QStringLiteral("Informations système"), QStringLiteral("Matériel et logiciel"), QStringLiteral("SM3")}};
}

std::vector<Row> powerRows()
{
    return {{QStringLiteral("Suspendre"), QStringLiteral("Mettre en veille"), QStringLiteral("suspend")},
            {QStringLiteral("Redémarrer"), QStringLiteral("Relancer le système"), QStringLiteral("restart")},
            {QStringLiteral("Éteindre"), QStringLiteral("Arrêter l'ordinateur"), QStringLiteral("power")},
            {QStringLiteral("Verrouiller la session"), QStringLiteral("Protéger par mot de passe"), QStringLiteral("lock")},
            {QStringLiteral("Déconnexion"), QStringLiteral("Fermer la session"), QStringLiteral("logout")}};
}

std::vector<Row> userRows(const PreviewInput &in)
{
    return {{QStringLiteral("Crédits"), QStringLiteral("À propos d’OSAI"), QStringLiteral("credits")},
            {in.username, QStringLiteral("Compte OSAI"), QStringLiteral("user")},
            {QStringLiteral("Informations système"), QStringLiteral("Matériel et logiciel"), QStringLiteral("info")},
            {QStringLiteral("Déconnexion"), QStringLiteral("Fermer la session"), QStringLiteral("logout")}};
}

void drawDialog(Ctx &x)
{
    QPainter &p = x.p;
    const QSizeF s = x.in.size;
    p.fillRect(QRectF(QPointF(0, 0), s), qc(x.pal[Token::Overlay]));
    const double w = std::min(440.0, s.width() - 32);
    const QFont ft = x.font(21, QFont::Bold), fm = x.font(15), fb = x.font(15);
    const QFontMetricsF mt(ft), mm(fm), mb(fb);
    const QString title = QStringLiteral("Éteindre l'ordinateur ?");
    const QString message = QStringLiteral("Les applications ouvertes seront fermées.");
    const double inner = w - 56;
    const QRectF titleR = mt.boundingRect(QRectF(0, 0, inner, 1000), Qt::TextWordWrap, title);
    const QRectF msgR = mm.boundingRect(QRectF(0, 0, inner, 1000), Qt::TextWordWrap, message);
    const double colH = titleR.height() + 16 + msgR.height() + 16 + 40;
    const QRectF card(s.width() / 2 - w / 2, s.height() / 2 - (colH + 56) / 2, w, colH + 56);
    p.setPen(QPen(qc(x.pal[Token::Hairline]), 1));
    p.setBrush(qc(x.pal[Token::Surface]));
    p.drawRoundedRect(card.adjusted(0.5, 0.5, -0.5, -0.5), 16, 16);
    double y = card.y() + 28;
    p.setFont(ft);
    p.setPen(qc(x.pal[Token::TextPrimary]));
    p.drawText(QRectF(card.x() + 28, y, inner, titleR.height()), Qt::TextWordWrap, title);
    y += titleR.height() + 16;
    p.setFont(fm);
    p.setPen(qc(x.pal[Token::TextSecondary]));
    p.drawText(QRectF(card.x() + 28, y, inner, msgR.height()), Qt::TextWordWrap, message);
    y += msgR.height() + 16;
    const QString cancel = QStringLiteral("Annuler"), confirm = QStringLiteral("Éteindre");
    const double cw = mb.horizontalAdvance(confirm) + 36, aw = mb.horizontalAdvance(cancel) + 36;
    const QRectF confirmR(card.right() - 28 - cw, y, cw, 40), cancelR(confirmR.x() - 12 - aw, y, aw, 40);
    p.setPen(QPen(qc(x.pal[Token::Hairline]), 1));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(cancelR.adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);
    p.setPen(QPen(qc(x.pal[Token::Accent]), 1));
    p.setBrush(qc(effectivePlate(x.pal)));
    p.drawRoundedRect(confirmR.adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);
    p.setFont(fb);
    p.setPen(qc(x.pal[Token::TextPrimary]));
    p.drawText(cancelR, Qt::AlignCenter, cancel);
    p.setPen(qc(x.pal[Token::Accent]));
    p.drawText(confirmR, Qt::AlignCenter, confirm);
}

void drawNotification(Ctx &x, const QRectF &r, const QString &app, const QString &summary, const QString &body, bool urgent)
{
    QPainter &p = x.p;
    p.setPen(QPen(qc(urgent ? x.pal[Token::Danger] : x.pal[Token::Hairline]), urgent ? 2 : 1));
    p.setBrush(qc(x.pal[Token::Surface]));
    p.drawRoundedRect(r.adjusted(1, 1, -1, -1), 10, 10);
    drawIcon(x, QStringLiteral("system"), QRectF(r.x() + 12, r.center().y() - 16, 32, 32), 0.96);
    const QFont fa = x.font(9), fs = x.font(14, QFont::DemiBold), fb = x.font(11), ft = x.font(8);
    const QFontMetricsF ma(fa), ms(fs), mb(fb);
    double y = r.y() + 9;
    x.text(QPointF(r.x() + 54, y + ma.ascent()), app, fa, qc(x.pal[Token::TextDim]), false);
    y += ma.height() + 2;
    x.text(QPointF(r.x() + 54, y + ms.ascent()), summary, fs, qc(urgent ? x.pal[Token::Danger] : x.pal[Token::TextPrimary]), false);
    y += ms.height() + 2;
    x.text(QPointF(r.x() + 54, y + mb.ascent()), mb.elidedText(body, Qt::ElideRight, r.width() - 84), fb,
           qc(x.pal[Token::TextSecondary]), false);
    x.text(QPointF(r.right() - 34, r.y() + 9 + QFontMetricsF(ft).ascent()), QStringLiteral("14:31"), ft,
           qc(x.pal[Token::TextDim]), false);
}

void drawNotifications(Ctx &x)
{
    const double w = 340, x0 = x.in.size.width() - w - 16;
    drawNotification(x, QRectF(x0, C::statusBarHeight + 10, w, 72), QStringLiteral("OSAI"), QStringLiteral("Them installé"),
                     QStringLiteral("%1 est prêt dans la galerie.").arg(x.in.themeName), false);
    drawNotification(x, QRectF(x0, C::statusBarHeight + 10 + 72 + 6, w, 72), QStringLiteral("Batterie"),
                     QStringLiteral("Batterie faible"), QStringLiteral("Brancher l'ordinateur : 9 % restants."), true);
}

void drawGallery(Ctx &x)
{
    QPainter &p = x.p;
    const QSizeF s = x.in.size;
    p.fillRect(QRectF(QPointF(0, 0), s), qc(x.pal[Token::Surface]));
    const double m = std::max(38.0, s.width() * 0.045);
    const QFont ftitle = x.font(34);
    const QFontMetricsF mt(ftitle);
    x.text(QPointF(m, m + mt.ascent()), QStringLiteral("Them"), ftitle, qc(x.pal[Token::TextPrimary]), false);
    const double listW = s.width() - 2 * m;
    const double cardH = std::min(390.0, (s.height() - 2 * m) * 0.62);
    const double cardW = std::min(430.0, listW * 0.42);
    const double y = m + mt.height() + 22;
    struct Card {
        QString name, author, file;
        bool selected;
        bool ours;
    };
    const Card cards[2] = {{x.in.themeName, x.in.themeAuthor, x.in.themeFile, true, true},
                           {QStringLiteral("OSAI bleu"), QStringLiteral("OSAI"), QStringLiteral("Intégré"), false, false}};
    for (int i = 0; i < 2; ++i) {
        const QRectF r(m + i * (cardW + 24), y, cardW, cardH);
        const Card &c = cards[i];
        p.setPen(QPen(qc(c.selected ? x.pal[Token::Accent] : x.pal[Token::Hairline]), c.selected ? 2 : 1));
        p.setBrush(qc(c.selected ? color::over(effectivePlate(x.pal), color::opaque(x.pal[Token::Surface]))
                                 : x.pal[Token::SurfaceAlt]));
        p.drawRoundedRect(r.adjusted(1, 1, -1, -1), 18, 18);
        const QRectF prev(r.x() + 12, r.y() + 12, r.width() - 24, r.height() - 24 - 104 + 10);
        QPainterPath clip;
        clip.addRoundedRect(prev, 12, 12);
        p.save();
        p.setClipPath(clip);
        p.fillRect(prev, qc(color::opaque(x.pal[Token::BackgroundBase])));
        if (c.ours && !x.in.galleryPreview.isNull()) {
            const QSizeF is = QSizeF(x.in.galleryPreview.size()).scaled(prev.size(), Qt::KeepAspectRatio);
            p.drawImage(QRectF(prev.center().x() - is.width() / 2, prev.center().y() - is.height() / 2, is.width(), is.height()),
                        x.in.galleryPreview);
        } else if (!c.ours) {
            p.fillRect(prev, QColor(255, 255, 255));
            p.setPen(QColor(0x1e, 0x47, 0xe1));
            p.setFont(x.font(26, QFont::Bold));
            p.drawText(prev, Qt::AlignCenter, QStringLiteral("OSAI"));
        }
        p.restore();
        p.setPen(QPen(qc(x.pal[Token::PlateSelected]), 1));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(prev, 12, 12);
        double ty = prev.bottom() + 10;
        const QFont fn = x.font(18), fa = x.font(13), ff = x.font(11);
        const QFontMetricsF mn(fn), ma(fa), mf(ff);
        x.text(QPointF(prev.x(), ty + mn.ascent()), mn.elidedText(c.name, Qt::ElideRight, prev.width()), fn,
               qc(x.pal[Token::TextPrimary]), false);
        ty += mn.height() + 4;
        x.text(QPointF(prev.x(), ty + ma.ascent()), c.author, fa, qc(x.pal[Token::TextSecondary]), false);
        ty += ma.height() + 4;
        x.text(QPointF(prev.x(), ty + mf.ascent()), mf.elidedText(c.file, Qt::ElideMiddle, prev.width()), ff,
               qc(x.pal[Token::TextDim]), false);
    }
    const QFont fh = x.font(13);
    x.text(QPointF(m, y + cardH + 30), QStringLiteral("Entrée : appliquer   ·   ← → : parcourir   ·   Échap : fermer"), fh,
           qc(x.pal[Token::TextDim]), false);
}

void drawIconBoard(Ctx &x)
{
    QPainter &p = x.p;
    const QSizeF s = x.in.size;
    p.fillRect(QRectF(QPointF(0, 0), s), qc(x.pal[Token::Overlay], 0.6));
    const QFont fl = x.font(11);
    const QFontMetricsF ml(fl);
    double xx = 32, yy = 96;
    const QFont fh = x.font(15, QFont::DemiBold);
    x.text(QPointF(32, 78), QStringLiteral("Catégories (92 px) et icônes de liste (40 px)"), fh, qc(x.pal[Token::TextPrimary]), true);
    SlotGroup last = SlotGroup::Category;
    for (const IconSlot &slot : iconSlots()) {
        const auto it = x.in.icons.find(slot.key);
        if (it == x.in.icons.end())
            continue;
        const bool large = slot.displaySize >= 90;
        if (slot.group != last && !large) {
            if (last == SlotGroup::Category || last == SlotGroup::OptionalCategory) {
                xx = 32;
                yy += 92 + 30;
            }
            last = slot.group;
        }
        const double cell = large ? 112 : 66;
        const double size = large ? 92 : 40;
        if (xx + cell > s.width() - 24) {
            xx = 32;
            yy += (large ? 92 : 40) + 30;
        }
        drawIcon(x, slot.key, QRectF(xx + (cell - size) / 2, yy, size, size), 1.0);
        const QString lab = ml.elidedText(slot.key, Qt::ElideRight, cell - 4);
        x.text(QPointF(xx + (cell - ml.horizontalAdvance(lab)) / 2, yy + size + 14), lab, fl, qc(x.pal[Token::TextSecondary]), true);
        xx += cell;
    }
}

void drawLegibility(Ctx &x, const QImage &frame)
{
    QPainter &p = x.p;
    const QSize s = x.in.size;
    const int cell = 6;
    Rgba fg = x.pal[Token::TextPrimary];
    fg.a *= 0.72f;
    for (int y = 0; y < s.height(); y += cell) {
        for (int xx = 0; xx < s.width(); xx += cell) {
            const QRgb px = frame.pixel(std::min(xx + cell / 2, s.width() - 1), std::min(y + cell / 2, s.height() - 1));
            const Rgba bg = color::fromRgb8(qRed(px), qGreen(px), qBlue(px));
            const float c = color::contrast(fg, bg);
            QColor col = c >= 7.0f ? QColor(20, 170, 90, 150) : c >= 4.5f ? QColor(150, 225, 60, 150)
                       : c >= 3.0f ? QColor(255, 150, 20, 170) : QColor(235, 30, 50, 185);
            p.fillRect(QRect(xx, y, cell, cell), col);
        }
    }
    // Zones où OSAI écrit sur le fond.
    const XmbZones z = zonesForSize(QSizeF(s));
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 255, 255, 220), 1.5, Qt::DashLine));
    for (const QRectF &r : {z.list, z.selectedRow, z.categoryLabel, z.statusBar})
        p.drawRect(QRectF(r.x() * s.width(), r.y() * s.height(), r.width() * s.width(), r.height() * s.height()));
    const QFont f = x.font(13, QFont::DemiBold);
    const QStringList legend = {QStringLiteral("≥ 7:1"), QStringLiteral("4,5–7:1"), QStringLiteral("3–4,5:1"), QStringLiteral("< 3:1")};
    const QColor cols[4] = {QColor(20, 170, 90), QColor(150, 225, 60), QColor(255, 150, 20), QColor(235, 30, 50)};
    double lx = 24;
    const double ly = s.height() - 30;
    p.fillRect(QRectF(16, ly - 18, 470, 30), QColor(0, 0, 0, 170));
    p.setFont(f);
    for (int i = 0; i < 4; ++i) {
        p.fillRect(QRectF(lx, ly - 9, 14, 14), cols[i]);
        p.setPen(Qt::white);
        p.drawText(QPointF(lx + 20, ly + 3), legend[i]);
        lx += 28 + QFontMetricsF(f).horizontalAdvance(legend[i]) + 14;
    }
    p.drawText(QPointF(lx, ly + 3), QStringLiteral("texte principal (72 %)"));
}

} // namespace

QString sceneKey(PreviewScene s)
{
    switch (s) {
    case PreviewScene::Settings: return QStringLiteral("settings");
    case PreviewScene::Power: return QStringLiteral("power");
    case PreviewScene::User: return QStringLiteral("user");
    case PreviewScene::Dialog: return QStringLiteral("dialog");
    case PreviewScene::Notifications: return QStringLiteral("notifications");
    case PreviewScene::Gallery: return QStringLiteral("gallery");
    case PreviewScene::IconBoard: return QStringLiteral("icons");
    case PreviewScene::Legibility: return QStringLiteral("legibility");
    }
    return {};
}

QString sceneLabel(PreviewScene s)
{
    switch (s) {
    case PreviewScene::Settings: return QStringLiteral("Bureau — Paramètres");
    case PreviewScene::Power: return QStringLiteral("Bureau — Alimentation");
    case PreviewScene::User: return QStringLiteral("Bureau — Utilisateur");
    case PreviewScene::Dialog: return QStringLiteral("Dialogue de confirmation");
    case PreviewScene::Notifications: return QStringLiteral("Notifications");
    case PreviewScene::Gallery: return QStringLiteral("Galerie des Them");
    case PreviewScene::IconBoard: return QStringLiteral("Planche d'icônes");
    case PreviewScene::Legibility: return QStringLiteral("Carte de lisibilité");
    }
    return {};
}

QList<PreviewScene> allScenes()
{
    return {PreviewScene::Settings, PreviewScene::Power, PreviewScene::User, PreviewScene::Dialog,
            PreviewScene::Notifications, PreviewScene::Gallery, PreviewScene::IconBoard, PreviewScene::Legibility};
}

PreviewScene sceneFromKey(const QString &key)
{
    for (PreviewScene s : allScenes())
        if (sceneKey(s) == key)
            return s;
    return PreviewScene::Settings;
}

int installPreviewFonts()
{
    if (!qGuiApp)
        return 0; // QFontDatabase exige une QGuiApplication
    static const int count = [] {
        // Ordre R, M, B : sous DirectWrite, Ubuntu-B remplace Ubuntu-M dans le
        // style « Bold » qu'ils partagent ; Bold reste donc dessiné par Ubuntu-B.
        static const char *const kFiles[FaceCount] = {"Ubuntu-R.ttf", "Ubuntu-M.ttf", "Ubuntu-B.ttf"};
        QByteArray data[FaceCount];
        int ids[FaceCount];
        int n = 0;
        for (int i = 0; i < FaceCount; ++i) {
            QFile file(QStringLiteral(":/ligt/fonts/") + QLatin1String(kFiles[i]));
            if (file.open(QIODevice::ReadOnly))
                data[i] = file.readAll();
            ids[i] = data[i].isEmpty() ? -1 : QFontDatabase::addApplicationFontFromData(data[i]);
            n += ids[i] >= 0;
        }
        resolveEmbeddedFaces(data, ids);
        return n;
    }();
    return count;
}

QFont previewFont(const QString &family, double pixelSize, int weight)
{
    const int idx = family == QLatin1String("Ubuntu") ? faceForWeight(weight) : -1;
    QFont f;
    if (idx >= 0) {
        const FaceConfig &c = embeddedFaces().face[idx];
        f = QFont(c.family);
        if (!c.styleName.isEmpty())
            f.setStyleName(c.styleName);
        f.setWeight(QFont::Weight(c.weight));
    } else {
        f = QFont(family);
        f.setWeight(QFont::Weight(weight));
    }
    f.setPixelSize(int(std::lround(pixelSize)));
    f.setHintingPreference(QFont::PreferNoHinting);
    return f;
}

QStringList previewFontFaces()
{
    static const char *const kStyle[FaceCount] = {"Regular", "Medium", "Bold"};
    QStringList faces;
    for (const int w : {int(QFont::Normal), int(QFont::DemiBold), int(QFont::Bold)}) {
        const int idx = faceForWeight(w);
        if (idx < 0)
            return {};
        faces << QLatin1String(kStyle[idx]);
    }
    return faces;
}

QString previewFontFamily(const QString &preferred)
{
    const QStringList families = QFontDatabase::families();
    for (const QString &f : {preferred, QStringLiteral("Ubuntu"), QStringLiteral("Segoe UI Variable Text"),
                             QStringLiteral("Segoe UI"), QStringLiteral("DejaVu Sans")})
        if (!f.isEmpty() && families.contains(f))
            return f;
    return QFont().defaultFamily();
}

QImage composePreview(const PreviewInput &in)
{
    QImage img(in.size, QImage::Format_ARGB32_Premultiplied);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    Ctx x{p, in, in.palette, XmbGeometry::forSize(QSizeF(in.size)), previewFontFamily(in.fontFamily), in.palette.light()};
    drawBackground(x);
    switch (in.scene) {
    case PreviewScene::Legibility: {
        // Le contraste est mesuré sur le fond tel qu'affiché (voile compris).
        p.end();
        const QImage frame = img.copy();
        p.begin(&img);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::TextAntialiasing, true);
        drawLegibility(x, frame);
        break;
    }
    case PreviewScene::Gallery:
        drawGallery(x);
        break;
    case PreviewScene::IconBoard:
        drawStatusBar(x);
        drawIconBoard(x);
        break;
    default: {
        drawStatusBar(x);
        int cat = 1, row = 6;
        std::vector<Row> rows;
        if (in.scene == PreviewScene::Power) {
            cat = 10;
            rows = powerRows();
            row = 2;
        } else if (in.scene == PreviewScene::User) {
            cat = 0;
            rows = userRows(in);
            row = 0;
        } else {
            rows = settingsRows(in);
        }
        drawRows(x, rows, row);
        drawCategories(x, cat);
        if (in.scene == PreviewScene::Dialog)
            drawDialog(x);
        if (in.scene == PreviewScene::Notifications)
            drawNotifications(x);
        break;
    }
    }
    p.end();
    return img;
}

} // namespace ligt
