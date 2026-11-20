#include "Glyphs.h"

#include <QFileInfo>
#include <QImageReader>
#include <QPainter>
#include <QPainterPath>
#include <QSvgRenderer>
#include <QtMath>
#include <cmath>
#include <functional>
#include <map>

namespace ligt {

namespace {

// ---- primitives de dessin sur la grille 24 × 24 ------------------------------
QPainterPath circle(double cx, double cy, double r)
{
    QPainterPath p;
    p.addEllipse(QPointF(cx, cy), r, r);
    return p;
}

QPainterPath ellipse(double cx, double cy, double rx, double ry)
{
    QPainterPath p;
    p.addEllipse(QPointF(cx, cy), rx, ry);
    return p;
}

QPainterPath rrect(double x, double y, double w, double h, double r)
{
    QPainterPath p;
    p.addRoundedRect(QRectF(x, y, w, h), r, r);
    return p;
}

QPainterPath line(double x1, double y1, double x2, double y2)
{
    QPainterPath p(QPointF(x1, y1));
    p.lineTo(x2, y2);
    return p;
}

QPainterPath poly(std::initializer_list<QPointF> pts, bool closed)
{
    QPainterPath p;
    bool first = true;
    for (const QPointF &q : pts) {
        if (first)
            p.moveTo(q);
        else
            p.lineTo(q);
        first = false;
    }
    if (closed)
        p.closeSubpath();
    return p;
}

// Point d'un cercle à l'angle « horaire » a (0° = midi, sens des aiguilles).
QPointF clockPoint(double cx, double cy, double r, double deg)
{
    const double a = qDegreesToRadians(deg);
    return {cx + r * std::sin(a), cy - r * std::cos(a)};
}

// Arc parcouru dans le sens horaire de « from » à « to » (degrés horaires).
QPainterPath arc(double cx, double cy, double r, double from, double to)
{
    while (to < from)
        to += 360.0;
    QPainterPath p(clockPoint(cx, cy, r, from));
    const int steps = std::max(2, int(std::ceil((to - from) / 3.0)));
    for (int i = 1; i <= steps; ++i)
        p.lineTo(clockPoint(cx, cy, r, from + (to - from) * i / steps));
    return p;
}

// Pointe de flèche pleine au bout d'un arc horaire (direction de parcours).
QPainterPath arcArrowHead(double cx, double cy, double r, double at, double size)
{
    const double a = qDegreesToRadians(at);
    const QPointF end = clockPoint(cx, cy, r, at);
    const QPointF tangent(std::cos(a), std::sin(a));      // sens horaire
    const QPointF normal(std::sin(a), -std::cos(a));      // vers l'extérieur
    const QPointF tip = end + tangent * (size * 0.85);
    const QPointF base = end - tangent * (size * 0.35);
    return poly({tip, base + normal * size * 0.75, base - normal * size * 0.75}, true);
}

QPainterPath star(double cx, double cy, double outer, double inner, int points, double rotation)
{
    QPainterPath p;
    for (int i = 0; i < points * 2; ++i) {
        const double r = (i % 2 == 0) ? outer : inner;
        const QPointF q = clockPoint(cx, cy, r, rotation + i * 180.0 / points);
        if (i == 0)
            p.moveTo(q);
        else
            p.lineTo(q);
    }
    p.closeSubpath();
    return p;
}

// Étincelle à quatre branches, côtés concaves.
QPainterPath sparkle(double cx, double cy, double R)
{
    const double k = 0.16 * R;
    QPainterPath p(QPointF(cx, cy - R));
    p.quadTo(QPointF(cx + k, cy - k), QPointF(cx + R, cy));
    p.quadTo(QPointF(cx + k, cy + k), QPointF(cx, cy + R));
    p.quadTo(QPointF(cx - k, cy + k), QPointF(cx - R, cy));
    p.quadTo(QPointF(cx - k, cy - k), QPointF(cx, cy - R));
    p.closeSubpath();
    return p;
}

QPainterPath gear(double cx, double cy, double outer, double root, int teeth, double tipHalf, double rootHalf)
{
    QPainterPath p;
    const double step = 360.0 / teeth;
    const double tipA = qRadiansToDegrees(std::asin(std::min(0.99, tipHalf / outer)));
    const double rootA = qRadiansToDegrees(std::asin(std::min(0.99, rootHalf / root)));
    for (int i = 0; i < teeth; ++i) {
        const double c = i * step;
        const QPointF a = clockPoint(cx, cy, root, c - rootA);
        const QPointF b = clockPoint(cx, cy, outer, c - tipA);
        const QPointF d = clockPoint(cx, cy, outer, c + tipA);
        const QPointF e = clockPoint(cx, cy, root, c + rootA);
        if (i == 0)
            p.moveTo(a);
        else
            p.lineTo(a);
        p.lineTo(b);
        p.lineTo(d);
        p.lineTo(e);
        // Creux entre deux dents, le long du cercle de pied.
        const double next = (i + 1) * step - rootA;
        for (double t = c + rootA + 3.0; t < next; t += 3.0)
            p.lineTo(clockPoint(cx, cy, root, t));
    }
    p.closeSubpath();
    return p;
}

// Mini-lecteur de chemins SVG (commandes absolues M L H V C Q Z).
QPainterPath svgPath(const char *d)
{
    QPainterPath p;
    const QString s = QString::fromLatin1(d);
    int i = 0;
    QChar cmd;
    QPointF cur;
    auto skip = [&]() {
        while (i < s.size() && (s[i].isSpace() || s[i] == QLatin1Char(',')))
            ++i;
    };
    auto number = [&]() {
        skip();
        int j = i;
        if (j < s.size() && (s[j] == QLatin1Char('-') || s[j] == QLatin1Char('+')))
            ++j;
        while (j < s.size() && (s[j].isDigit() || s[j] == QLatin1Char('.')))
            ++j;
        const double v = s.mid(i, j - i).toDouble();
        i = j;
        return v;
    };
    while (true) {
        skip();
        if (i >= s.size())
            break;
        if (s[i].isLetter())
            cmd = s[i++];
        switch (cmd.toLatin1()) {
        case 'M': { const double x = number(), y = number(); cur = {x, y}; p.moveTo(cur); cmd = QLatin1Char('L'); break; }
        case 'L': { const double x = number(), y = number(); cur = {x, y}; p.lineTo(cur); break; }
        case 'H': { cur.setX(number()); p.lineTo(cur); break; }
        case 'V': { cur.setY(number()); p.lineTo(cur); break; }
        case 'C': {
            const double x1 = number(), y1 = number(), x2 = number(), y2 = number(), x = number(), y = number();
            p.cubicTo(x1, y1, x2, y2, x, y);
            cur = {x, y};
            break;
        }
        case 'Q': {
            const double x1 = number(), y1 = number(), x = number(), y = number();
            p.quadTo(x1, y1, x, y);
            cur = {x, y};
            break;
        }
        case 'Z': p.closeSubpath(); break;
        default: return p;
        }
    }
    return p;
}

// ---- peintre de pictogrammes --------------------------------------------------
class G {
public:
    explicit G(QPainter &p) : m_p(p) {}
    void fill(const QPainterPath &path)
    {
        m_p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        m_p.setPen(Qt::NoPen);
        m_p.setBrush(Qt::white);
        m_p.drawPath(path);
    }
    // Remplissage aux angles adoucis (contour du même blanc).
    void fillRound(const QPainterPath &path, double w)
    {
        fill(path);
        stroke(path, w);
    }
    void stroke(const QPainterPath &path, double w, Qt::PenCapStyle cap = Qt::RoundCap)
    {
        m_p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        m_p.setBrush(Qt::NoBrush);
        m_p.setPen(QPen(Qt::white, w, Qt::SolidLine, cap, Qt::RoundJoin));
        m_p.drawPath(path);
    }
    void erase(const QPainterPath &path)
    {
        m_p.setCompositionMode(QPainter::CompositionMode_Clear);
        m_p.setPen(Qt::NoPen);
        m_p.setBrush(Qt::black);
        m_p.drawPath(path);
        m_p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    }
    void eraseStroke(const QPainterPath &path, double w)
    {
        m_p.setCompositionMode(QPainter::CompositionMode_Clear);
        m_p.setBrush(Qt::NoBrush);
        m_p.setPen(QPen(Qt::black, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        m_p.drawPath(path);
        m_p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    }

private:
    QPainter &m_p;
};

using GlyphFn = std::function<void(G &)>;

void folderShape(G &g, bool outline)
{
    const QPainterPath body = svgPath("M 2.8 7.2 C 2.8 5.9 3.8 4.9 5.1 4.9 L 9.4 4.9 C 10.0 4.9 10.6 5.2 11.0 5.6 "
                                      "L 12.6 7.3 L 18.9 7.3 C 20.2 7.3 21.2 8.3 21.2 9.6 L 21.2 17.4 "
                                      "C 21.2 18.7 20.2 19.7 18.9 19.7 L 5.1 19.7 C 3.8 19.7 2.8 18.7 2.8 17.4 Z");
    if (outline) {
        g.stroke(body, 1.8);
        g.stroke(line(3.6, 10.2, 20.4, 10.2), 1.4);
    } else {
        g.fill(body);
        g.eraseStroke(line(4.0, 10.2, 20.0, 10.2), 0.95);
    }
}

void gamepad(G &g)
{
    g.fill(svgPath("M 7.2 6.8 L 16.8 6.8 C 19.4 6.8 21.0 8.6 21.6 11.4 L 22.4 15.4 C 22.9 17.7 21.4 19.6 19.3 19.6 "
                   "C 18.1 19.6 17.2 19.0 16.5 17.9 L 15.4 16.2 L 8.6 16.2 L 7.5 17.9 C 6.8 19.0 5.9 19.6 4.7 19.6 "
                   "C 2.6 19.6 1.1 17.7 1.6 15.4 L 2.4 11.4 C 3.0 8.6 4.6 6.8 7.2 6.8 Z"));
    g.erase(rrect(5.2, 10.5, 4.8, 1.6, 0.5));
    g.erase(rrect(6.8, 8.9, 1.6, 4.8, 0.5));
    g.erase(circle(16.4, 10.2, 1.15));
    g.erase(circle(18.5, 12.6, 1.15));
}

void bellShape(G &g)
{
    g.fill(svgPath("M 12 3.2 C 15.4 3.2 17.8 5.8 17.8 9.2 L 17.8 12.8 C 17.8 13.9 18.3 14.9 19.1 15.7 L 19.6 16.2 "
                   "C 20.3 16.9 19.8 18 18.8 18 L 5.2 18 C 4.2 18 3.7 16.9 4.4 16.2 L 4.9 15.7 "
                   "C 5.7 14.9 6.2 13.9 6.2 12.8 L 6.2 9.2 C 6.2 5.8 8.6 3.2 12 3.2 Z"));
    g.fill(svgPath("M 9.8 19.0 C 9.8 20.3 10.8 21.2 12 21.2 C 13.2 21.2 14.2 20.3 14.2 19.0 Z"));
}

void photoShape(G &g)
{
    g.stroke(rrect(3.0, 4.6, 18.0, 14.8, 2.6), 1.9);
    g.fill(circle(8.6, 9.6, 1.9));
    g.fillRound(poly({{4.6, 18.4}, {9.7, 12.7}, {13.4, 16.6}, {15.7, 14.3}, {19.4, 18.4}}, true), 1.0);
}

void musicShape(G &g)
{
    g.fill(ellipse(7.3, 17.7, 2.8, 2.35));
    g.fill(ellipse(16.9, 15.7, 2.8, 2.35));
    g.stroke(line(9.75, 17.4, 9.75, 6.2), 1.9);
    g.stroke(line(19.35, 15.4, 19.35, 4.2), 1.9);
    g.stroke(line(9.75, 6.4, 19.35, 4.4), 2.6);
}

void powerShape(G &g)
{
    g.stroke(arc(12, 13, 7.6, 40, 320), 2.2);
    g.stroke(line(12, 3.2, 12, 11.4), 2.2);
}

void lockShape(G &g)
{
    g.fill(rrect(5.0, 10.6, 14.0, 10.4, 2.6));
    g.stroke(svgPath("M 8.2 10.9 L 8.2 7.9 C 8.2 5.6 9.9 4.0 12 4.0 C 14.1 4.0 15.8 5.6 15.8 7.9 L 15.8 10.9"), 2.1);
    g.erase(circle(12, 14.8, 1.5));
    g.erase(rrect(11.3, 15.0, 1.4, 3.2, 0.6));
}

void wifiShape(G &g)
{
    const double cy = 18.6;
    g.fill(circle(12, cy, 1.6));
    g.stroke(arc(12, cy, 4.5, -45, 45), 2.1);
    g.stroke(arc(12, cy, 8.4, -45, 45), 2.1);
    g.stroke(arc(12, cy, 12.3, -45, 45), 2.1);
}

void moonShape(G &g)
{
    g.fill(circle(11.2, 12.6, 8.6));
    g.erase(circle(16.4, 8.0, 7.0));
}

void infoShape(G &g)
{
    g.fill(circle(12, 12, 9.8));
    g.erase(circle(12, 7.6, 1.35));
    g.erase(rrect(10.95, 10.2, 2.1, 7.4, 1.05));
}

void starShape(G &g)
{
    g.fillRound(star(12, 12.8, 9.4, 4.0, 5, 0.0), 1.4);
}

void logoutShape(G &g)
{
    g.stroke(svgPath("M 12.6 4.2 L 7.4 4.2 Q 5.2 4.2 5.2 6.4 L 5.2 17.6 Q 5.2 19.8 7.4 19.8 L 12.6 19.8"), 1.9);
    g.stroke(line(10.4, 12, 20.0, 12), 1.9);
    g.stroke(poly({{16.6, 8.4}, {20.2, 12}, {16.6, 15.6}}, false), 1.9);
}

void refreshArrows(G &g, double cx, double cy, double r, double w)
{
    g.stroke(arc(cx, cy, r, 315, 115), w, Qt::FlatCap);
    g.fill(arcArrowHead(cx, cy, r, 115, w * 1.45));
    g.stroke(arc(cx, cy, r, 135, 295), w, Qt::FlatCap);
    g.fill(arcArrowHead(cx, cy, r, 295, w * 1.45));
}

const std::map<QString, std::pair<const char *, GlyphFn>> &glyphTable()
{
    static const std::map<QString, std::pair<const char *, GlyphFn>> table = {
        {QStringLiteral("user"), {"Utilisateur", [](G &g) {
             g.fill(circle(12, 7.6, 4.3));
             g.fill(svgPath("M 3.8 20.2 C 3.8 15.9 7.5 13.6 12 13.6 C 16.5 13.6 20.2 15.9 20.2 20.2 "
                            "C 20.2 21.2 19.5 21.8 18.6 21.8 L 5.4 21.8 C 4.5 21.8 3.8 21.2 3.8 20.2 Z"));
         }}},
        {QStringLiteral("user_circle"), {"Compte", [](G &g) {
             g.stroke(circle(12, 12, 9.6), 1.9);
             g.fill(circle(12, 9.6, 3.3));
             g.fill(svgPath("M 6.4 18.0 C 7.6 15.9 9.6 14.8 12 14.8 C 14.4 14.8 16.4 15.9 17.6 18.0 "
                            "C 16.1 19.6 14.2 20.4 12 20.4 C 9.8 20.4 7.9 19.6 6.4 18.0 Z"));
         }}},
        {QStringLiteral("settings"), {"Paramètres (engrenage)", [](G &g) {
             g.fillRound(gear(12, 12, 10.0, 7.7, 8, 1.35, 2.0), 1.1);
             g.erase(circle(12, 12, 3.4));
         }}},
        {QStringLiteral("photo"), {"Photo", photoShape}},
        {QStringLiteral("music"), {"Musique", musicShape}},
        {QStringLiteral("video"), {"Vidéo (lecture)", [](G &g) {
             g.fill(rrect(2.5, 5.0, 19.0, 14.0, 3.2));
             const QPainterPath play = poly({{10.0, 8.9}, {15.6, 12.0}, {10.0, 15.1}}, true);
             g.erase(play);
             g.eraseStroke(play, 1.1);
         }}},
        {QStringLiteral("games"), {"Manette", gamepad}},
        {QStringLiteral("globe"), {"Globe", [](G &g) {
             g.stroke(circle(12, 12, 9.3), 1.8);
             g.stroke(ellipse(12, 12, 4.0, 9.3), 1.6);
             g.stroke(line(3.0, 12, 21.0, 12), 1.6);
             g.stroke(line(4.4, 7.4, 19.6, 7.4), 1.4);
             g.stroke(line(4.4, 16.6, 19.6, 16.6), 1.4);
         }}},
        {QStringLiteral("apps"), {"Grille d'applications", [](G &g) {
             g.fill(rrect(3.2, 3.2, 7.6, 7.6, 2.2));
             g.fill(rrect(13.2, 3.2, 7.6, 7.6, 2.2));
             g.fill(rrect(3.2, 13.2, 7.6, 7.6, 2.2));
             g.fill(rrect(13.2, 13.2, 7.6, 7.6, 2.2));
         }}},
        {QStringLiteral("power"), {"Marche/arrêt", powerShape}},
        {QStringLiteral("chip"), {"Processeur (système)", [](G &g) {
             g.fill(rrect(6.0, 6.0, 12.0, 12.0, 2.2));
             g.erase(rrect(8.9, 8.9, 6.2, 6.2, 1.0));
             g.fill(rrect(10.3, 10.3, 3.4, 3.4, 0.7));
             for (double t : {9.4, 12.0, 14.6}) {
                 g.stroke(line(t, 2.8, t, 5.0), 1.5);
                 g.stroke(line(t, 19.0, t, 21.2), 1.5);
                 g.stroke(line(2.8, t, 5.0, t), 1.5);
                 g.stroke(line(19.0, t, 21.2, t), 1.5);
             }
         }}},
        {QStringLiteral("folder"), {"Dossier", [](G &g) { folderShape(g, false); }}},
        {QStringLiteral("folder_open"), {"Dossier vide", [](G &g) { folderShape(g, true); }}},
        {QStringLiteral("sparkles"), {"Étincelles (agent)", [](G &g) {
             g.fill(sparkle(10.4, 13.2, 8.6));
             g.fill(sparkle(18.4, 5.6, 3.6));
         }}},
        {QStringLiteral("question"), {"Point d'interrogation", [](G &g) {
             g.stroke(circle(12, 12, 9.6), 1.9);
             g.stroke(svgPath("M 9.3 9.4 C 9.3 7.8 10.5 6.8 12.0 6.8 C 13.6 6.8 14.8 7.8 14.8 9.3 "
                              "C 14.8 10.6 14.0 11.2 13.0 11.8 C 12.4 12.2 12.0 12.6 12.0 13.6"), 1.9);
             g.fill(circle(12, 16.9, 1.25));
         }}},
        {QStringLiteral("star"), {"Étoile", starShape}},
        {QStringLiteral("info"), {"Information", infoShape}},
        {QStringLiteral("logout"), {"Déconnexion", logoutShape}},
        {QStringLiteral("wifi"), {"Wi-Fi", wifiShape}},
        {QStringLiteral("moon"), {"Lune (veille)", moonShape}},
        {QStringLiteral("restart"), {"Redémarrer", [](G &g) {
             g.stroke(arc(12, 12.4, 7.6, 30, 330), 2.2, Qt::FlatCap);
             g.fill(arcArrowHead(12, 12.4, 7.6, 330, 3.2));
         }}},
        {QStringLiteral("lock"), {"Cadenas", lockShape}},
        {QStringLiteral("volume"), {"Volume", [](G &g) {
             g.fill(svgPath("M 3.4 9.6 C 3.4 9.0 3.9 8.6 4.4 8.6 L 7.2 8.6 L 11.1 5.2 C 11.7 4.7 12.6 5.1 12.6 5.9 "
                            "L 12.6 18.1 C 12.6 18.9 11.7 19.3 11.1 18.8 L 7.2 15.4 L 4.4 15.4 "
                            "C 3.9 15.4 3.4 15.0 3.4 14.4 Z"));
             g.stroke(arc(12.6, 12, 3.6, 45, 135), 1.9);
             g.stroke(arc(12.6, 12, 7.2, 40, 140), 1.9);
         }}},
        {QStringLiteral("sound_wave"), {"Onde sonore", [](G &g) {
             const double xs[5] = {4.0, 8.0, 12.0, 16.0, 20.0};
             const double hs[5] = {2.6, 5.6, 8.2, 4.6, 2.2};
             for (int i = 0; i < 5; ++i)
                 g.stroke(line(xs[i], 12 - hs[i], xs[i], 12 + hs[i]), 2.2);
         }}},
        {QStringLiteral("motion"), {"Mouvement", [](G &g) {
             g.fill(circle(15.2, 12, 5.6));
             g.stroke(line(2.8, 8.0, 7.2, 8.0), 1.9);
             g.stroke(line(1.8, 12.0, 7.6, 12.0), 1.9);
             g.stroke(line(2.8, 16.0, 7.2, 16.0), 1.9);
         }}},
        {QStringLiteral("bell"), {"Cloche", bellShape}},
        {QStringLiteral("bell_off"), {"Cloche barrée", [](G &g) {
             bellShape(g);
             g.eraseStroke(line(3.6, 3.6, 20.4, 20.4), 3.8);
             g.stroke(line(3.6, 3.6, 20.4, 20.4), 1.9);
         }}},
        {QStringLiteral("palette"), {"Palette", [](G &g) {
             g.fill(svgPath("M 12 3 C 7 3 3 6.9 3 11.8 C 3 16.7 7 20.6 11.9 20.6 C 13.2 20.6 13.9 19.7 13.6 18.6 "
                            "C 13.3 17.5 13.9 16.6 15.1 16.6 L 16.9 16.6 C 19.2 16.6 21 14.8 21 12.4 "
                            "C 21 7.1 17 3 12 3 Z"));
             g.erase(circle(7.6, 11.6, 1.45));
             g.erase(circle(9.6, 7.6, 1.45));
             g.erase(circle(14.2, 7.0, 1.45));
             g.erase(circle(17.4, 10.6, 1.45));
         }}},
        {QStringLiteral("refresh"), {"Actualiser", [](G &g) { refreshArrows(g, 12, 12, 7.8, 2.0); }}},
        {QStringLiteral("sliders"), {"Réglages (curseurs)", [](G &g) {
             const double ys[3] = {6.5, 12.0, 17.5}, xs[3] = {15.0, 8.5, 13.0};
             for (int i = 0; i < 3; ++i)
                 g.stroke(line(3.6, ys[i], 20.4, ys[i]), 1.9);
             for (int i = 0; i < 3; ++i) {
                 g.erase(circle(xs[i], ys[i], 3.7));
                 g.fill(circle(xs[i], ys[i], 2.6));
             }
         }}},
        {QStringLiteral("nodes"), {"Réseau (nœuds)", [](G &g) {
             const QPointF a(12, 5.4), b(5.4, 17.8), c(18.6, 17.8);
             g.stroke(line(a.x(), a.y(), b.x(), b.y()), 1.8);
             g.stroke(line(a.x(), a.y(), c.x(), c.y()), 1.8);
             g.stroke(line(b.x(), b.y(), c.x(), c.y()), 1.8);
             for (const QPointF &q : {a, b, c}) {
                 g.erase(circle(q.x(), q.y(), 3.8));
                 g.fill(circle(q.x(), q.y(), 2.6));
             }
         }}},
        {QStringLiteral("monitor"), {"Écran", [](G &g) {
             g.stroke(rrect(2.6, 4.0, 18.8, 12.6, 2.2), 1.9);
             g.stroke(line(12, 16.8, 12, 19.6), 1.9);
             g.stroke(line(8.0, 20.0, 16.0, 20.0), 1.9);
         }}},
        {QStringLiteral("film"), {"Pellicule", [](G &g) {
             g.fill(rrect(3.0, 3.5, 18.0, 17.0, 2.4));
             for (double y : {5.4, 9.4, 13.4, 17.4}) {
                 g.erase(rrect(4.4, y, 1.9, 1.6, 0.4));
                 g.erase(rrect(17.7, y, 1.9, 1.6, 0.4));
             }
             g.erase(rrect(8.0, 6.0, 8.0, 12.0, 1.0));
         }}},
        {QStringLiteral("search"), {"Loupe", [](G &g) {
             g.stroke(circle(10.4, 10.4, 6.6), 2.1);
             g.stroke(line(15.4, 15.4, 20.6, 20.6), 2.6);
         }}},
        {QStringLiteral("apps_gear"), {"Applications système", [](G &g) {
             g.fill(rrect(3.2, 3.2, 7.4, 7.4, 2.0));
             g.fill(rrect(13.4, 3.2, 7.4, 7.4, 2.0));
             g.fill(rrect(3.2, 13.4, 7.4, 7.4, 2.0));
             g.fillRound(gear(17.1, 17.1, 4.6, 3.5, 6, 0.8, 1.15), 0.7);
             g.erase(circle(17.1, 17.1, 1.4));
         }}},
        {QStringLiteral("arrow_left"), {"Retour", [](G &g) {
             g.stroke(line(19.6, 12, 5.2, 12), 2.1);
             g.stroke(poly({{11.0, 6.0}, {5.0, 12.0}, {11.0, 18.0}}, false), 2.1);
         }}},
        {QStringLiteral("signal"), {"Signal", [](G &g) {
             const double hs[4] = {4.0, 7.4, 10.8, 14.2};
             for (int i = 0; i < 4; ++i)
                 g.fill(rrect(3.4 + i * 4.6, 20.0 - hs[i], 3.0, hs[i], 1.1));
         }}},
    };
    return table;
}

} // namespace

const std::vector<GlyphInfo> &builtinGlyphs()
{
    static const std::vector<GlyphInfo> list = [] {
        std::vector<GlyphInfo> v;
        for (const auto &[id, entry] : glyphTable())
            v.push_back({id, QString::fromUtf8(entry.first)});
        return v;
    }();
    return list;
}

bool hasBuiltinGlyph(const QString &id) { return glyphTable().count(id) != 0; }

bool drawBuiltinGlyph(QPainter &painter, const QString &id, const QRectF &box)
{
    const auto it = glyphTable().find(id);
    if (it == glyphTable().end())
        return false;
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.translate(box.topLeft());
    painter.scale(box.width() / 24.0, box.height() / 24.0);
    G g(painter);
    it->second.second(g);
    painter.restore();
    return true;
}

QImage renderGlyphMask(const GlyphSource &source, int canvas, const QRectF &box, QString *error)
{
    QImage img(canvas, canvas, QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    if (source.isEmpty())
        return img.convertToFormat(QImage::Format_Alpha8);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    if (!source.file.isEmpty()) {
        const QString suffix = QFileInfo(source.file).suffix().toLower();
        if (suffix == QLatin1String("svg")) {
            QSvgRenderer svg(source.file);
            if (!svg.isValid()) {
                if (error)
                    *error = QStringLiteral("SVG illisible : %1").arg(source.file);
                return {};
            }
            QSizeF s = svg.defaultSize();
            if (s.isEmpty())
                s = QSizeF(24, 24);
            const double k = std::min(box.width() / s.width(), box.height() / s.height());
            const QSizeF fit = s * k;
            svg.render(&p, QRectF(box.center().x() - fit.width() / 2, box.center().y() - fit.height() / 2,
                                  fit.width(), fit.height()));
        } else {
            QImageReader reader(source.file);
            reader.setAutoTransform(true);
            QImage src = reader.read();
            if (src.isNull()) {
                if (error)
                    *error = QStringLiteral("Image illisible : %1 (%2)").arg(source.file, reader.errorString());
                return {};
            }
            if (source.fromLuminance || !src.hasAlphaChannel()) {
                // Pictogramme sombre sur fond clair : luminance inversée → alpha.
                QImage gray = src.convertToFormat(QImage::Format_Grayscale8);
                QImage alpha(gray.size(), QImage::Format_ARGB32_Premultiplied);
                for (int y = 0; y < gray.height(); ++y) {
                    const uchar *in = gray.constScanLine(y);
                    QRgb *out = reinterpret_cast<QRgb *>(alpha.scanLine(y));
                    for (int x = 0; x < gray.width(); ++x) {
                        const int a = 255 - in[x];
                        out[x] = qRgba(a, a, a, a);
                    }
                }
                src = alpha;
            }
            const QSizeF s = src.size();
            const double k = std::min(box.width() / s.width(), box.height() / s.height());
            const QSizeF fit = s * k;
            p.drawImage(QRectF(box.center().x() - fit.width() / 2, box.center().y() - fit.height() / 2, fit.width(),
                               fit.height()),
                        src);
        }
    } else if (!drawBuiltinGlyph(p, source.builtin, box)) {
        if (error)
            *error = QStringLiteral("Pictogramme inconnu : %1").arg(source.builtin);
        p.end();
        return {};
    }
    p.end();
    return img.convertToFormat(QImage::Format_Alpha8);
}

} // namespace ligt
