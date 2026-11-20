#include "PalettePanel.h"

#include <QColorDialog>
#include <QPainter>
#include <cmath>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QToolButton>
#include <QVBoxLayout>

namespace ligt {

namespace {
QIcon swatch(const Rgba &c)
{
    QPixmap pm(28, 18);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    // Damier visible sous les couleurs translucides.
    for (int y = 0; y < 18; y += 6)
        for (int x = 0; x < 28; x += 6)
            p.fillRect(x, y, 6, 6, ((x + y) / 6) % 2 ? QColor(200, 200, 200) : QColor(255, 255, 255));
    p.fillRect(pm.rect(), color::toQColor(c));
    p.setPen(QColor(90, 100, 120));
    p.drawRect(pm.rect().adjusted(0, 0, -1, -1));
    return QIcon(pm);
}
} // namespace

PalettePanel::PalettePanel(QWidget *parent) : QWidget(parent)
{
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    m_summary = new QLabel(this);
    m_summary->setWordWrap(true);
    m_summary->setTextFormat(Qt::RichText);
    v->addWidget(m_summary);

    m_tokens = new QTableWidget(kTokenCount, 3, this);
    m_tokens->setHorizontalHeaderLabels({QStringLiteral("Couleur"), QStringLiteral("Valeur"), QString()});
    m_tokens->verticalHeader()->hide();
    m_tokens->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_tokens->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_tokens->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_tokens->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tokens->setSelectionMode(QAbstractItemView::NoSelection);
    m_tokens->setMinimumHeight(300);
    for (int i = 0; i < kTokenCount; ++i) {
        const Token t = tokenAt(i);
        auto *item = new QTableWidgetItem(tokenLabel(t));
        item->setToolTip(QStringLiteral("%1 — %2").arg(QString::fromLatin1(tokenKey(t)), tokenUsage(t)));
        m_tokens->setItem(i, 0, item);
        m_tokens->setItem(i, 1, new QTableWidgetItem());
        auto *cell = new QWidget(m_tokens);
        auto *h = new QHBoxLayout(cell);
        h->setContentsMargins(2, 0, 2, 0);
        auto *pick = new QToolButton(cell);
        pick->setText(QStringLiteral("Choisir…"));
        pick->setToolTip(QStringLiteral("Épingler une couleur choisie à la main"));
        auto *unpin = new QToolButton(cell);
        unpin->setText(QStringLiteral("Auto"));
        unpin->setToolTip(QStringLiteral("Rendre la couleur au système de couleurs opposées"));
        h->addWidget(pick);
        h->addWidget(unpin);
        m_tokens->setCellWidget(i, 2, cell);
        connect(pick, &QToolButton::clicked, this, [this, t]() {
            const QColor c = QColorDialog::getColor(color::toQColor(m_solved.palette[t]), this, tokenLabel(t),
                                                    QColorDialog::ShowAlphaChannel);
            if (c.isValid())
                emit pinChanged(t, true, color::fromQColor(c));
        });
        connect(unpin, &QToolButton::clicked, this, [this, t]() { emit pinChanged(t, false, Rgba{}); });
    }
    v->addWidget(m_tokens);

    auto *copy = new QPushButton(QStringLiteral("Copier le bloc « colors » du manifeste"), this);
    connect(copy, &QPushButton::clicked, this, &PalettePanel::copyManifestColors);
    v->addWidget(copy);

    auto *title = new QLabel(QStringLiteral("<b>Lisibilité mesurée là où OSAI dessine</b>"), this);
    v->addWidget(title);
    m_contrast = new QTableWidget(0, 3, this);
    m_contrast->setHorizontalHeaderLabels({QStringLiteral("Usage"), QStringLiteral("Mesuré"), QStringLiteral("Requis")});
    m_contrast->verticalHeader()->hide();
    m_contrast->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_contrast->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_contrast->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_contrast->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_contrast->setMinimumHeight(320);
    v->addWidget(m_contrast);

    m_icons = new QLabel(this);
    m_icons->setWordWrap(true);
    v->addWidget(m_icons);
    m_notes = new QLabel(this);
    m_notes->setWordWrap(true);
    m_notes->setTextFormat(Qt::RichText);
    v->addWidget(m_notes);
    v->addStretch(1);
}

void PalettePanel::showSolved(const SolvedPalette &solved, const std::map<Token, Rgba> &pins)
{
    m_solved = solved;
    m_pins = pins;
    for (int i = 0; i < kTokenCount; ++i) {
        const Token t = tokenAt(i);
        QTableWidgetItem *name = m_tokens->item(i, 0);
        name->setIcon(swatch(solved.palette[t]));
        const bool pinned = pins.count(t) != 0;
        const bool adjusted = solved.adjustedPins.count(t) != 0;
        QString state = pinned ? (adjusted ? QStringLiteral("  (épinglée, corrigée)") : QStringLiteral("  (épinglée)"))
                               : QStringLiteral("  (opposée auto)");
        m_tokens->item(i, 1)->setText(color::toHex(solved.palette[t]) + state);
    }
    const int fails = solved.report.failures();
    m_summary->setText(QStringLiteral("<b>%1</b> — fond %2, voile %3 %<br>%4")
                           .arg(solved.light ? QStringLiteral("Thème clair") : QStringLiteral("Thème sombre"),
                                solved.light ? QStringLiteral("affiché en « Fit »") : QStringLiteral("affiché en « Crop »"))
                           .arg(int(std::lround(solved.scrim.amount * 100)))
                           .arg(fails == 0 ? QStringLiteral("<span style='color:#3ccf7a'>✔ Toutes les règles de lisibilité passent.</span>")
                                           : QStringLiteral("<span style='color:#ff6b6b'>✖ %1 règle(s) non respectée(s).</span>").arg(fails)));
    const auto &results = solved.report.results;
    m_contrast->setRowCount(int(results.size()));
    for (int i = 0; i < int(results.size()); ++i) {
        const ContrastResult &r = results[size_t(i)];
        auto *label = new QTableWidgetItem((r.passed ? QStringLiteral("✔ ") : QStringLiteral("✖ ")) + r.rule.label);
        label->setForeground(r.passed ? QColor(60, 207, 122) : QColor(255, 107, 107));
        label->setToolTip(QStringLiteral("Minimum absolu %1:1 ; %2 % des points conformes")
                              .arg(QString::number(r.worst, 'f', 2))
                              .arg(int(std::lround(r.passRatio * 100))));
        m_contrast->setItem(i, 0, label);
        m_contrast->setItem(i, 1, new QTableWidgetItem(QStringLiteral("%1:1").arg(QString::number(r.measured, 'f', 2))));
        m_contrast->setItem(i, 2, new QTableWidgetItem(QStringLiteral("%1:1").arg(QString::number(r.required, 'f', 1))));
    }
    QString notes;
    for (const QString &n : solved.notes)
        notes += QStringLiteral("• %1<br>").arg(n.toHtmlEscaped());
    m_notes->setText(notes);
}

void PalettePanel::setIconContrast(const std::map<QString, float> &contrast)
{
    QStringList weak;
    for (const auto &[slot, k] : contrast)
        if (k > 0.0f && k < 3.0f)
            weak << QStringLiteral("%1 (%2:1)").arg(slot, QString::number(k, 'f', 1));
    m_icons->setText(weak.isEmpty() ? QStringLiteral("Pictogrammes : encre opposée à la plaque, contraste ≥ 3:1 partout.")
                                    : QStringLiteral("Pictogrammes peu contrastés : %1").arg(weak.join(QStringLiteral(", "))));
}

} // namespace ligt
