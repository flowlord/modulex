#include "IconsPanel.h"

#include "Glyphs.h"
#include "IconSlots.h"

#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QToolButton>
#include <QVBoxLayout>

namespace ligt {

namespace {
const char *kFileFilter = "Pictogrammes (*.svg *.png *.webp *.jpg *.jpeg *.bmp *.gif)";
}

IconsPanel::IconsPanel(QWidget *parent) : QWidget(parent)
{
    auto *v = new QVBoxLayout(this);
    v->setContentsMargins(0, 0, 0, 0);
    auto *help = new QLabel(QStringLiteral("Chaque icône reçoit la forme arrondie, la matière et l'encre opposée choisies. "
                                           "Remplacez le pictogramme par un dessin intégré ou un fichier SVG/PNG ; "
                                           "un PNG sans transparence est lu par sa luminance."),
                            this);
    help->setWordWrap(true);
    v->addWidget(help);

    const auto &slotList = iconSlots();
    m_table = new QTableWidget(int(slotList.size()) - 1, 3, this);
    m_table->setHorizontalHeaderLabels({QStringLiteral("Icône"), QStringLiteral("Emplacement"), QStringLiteral("Pictogramme")});
    m_table->verticalHeader()->hide();
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->setIconSize(QSize(40, 40));
    m_table->verticalHeader()->setDefaultSectionSize(46);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    int row = 0;
    for (const IconSlot &slot : slotList) {
        if (slot.group == SlotGroup::Logo)
            continue;
        m_table->setItem(row, 0, new QTableWidgetItem());
        auto *name = new QTableWidgetItem(QStringLiteral("%1\n%2").arg(slot.label, slot.key));
        name->setToolTip(QStringLiteral("%1 — %2").arg(slotGroupLabel(slot.group), slot.usage));
        name->setData(Qt::UserRole, slot.key);
        m_table->setItem(row, 1, name);
        auto *cell = new QWidget(m_table);
        auto *h = new QHBoxLayout(cell);
        h->setContentsMargins(2, 0, 2, 0);
        auto *combo = new QComboBox(cell);
        combo->setObjectName(slot.key);
        combo->addItem(QStringLiteral("Par défaut (%1)").arg(slot.glyph), QString());
        for (const GlyphInfo &g : builtinGlyphs())
            combo->addItem(g.label, g.id);
        combo->addItem(QStringLiteral("Fichier…"), QStringLiteral("@file"));
        h->addWidget(combo);
        m_table->setCellWidget(row, 2, cell);
        const QString key = slot.key;
        connect(combo, &QComboBox::activated, this, [this, combo, key](int) {
            if (m_loading)
                return;
            GlyphOverride ov;
            const QString id = combo->currentData().toString();
            if (id == QLatin1String("@file")) {
                const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Pictogramme pour %1").arg(key), QString(),
                                                                  QString::fromLatin1(kFileFilter));
                if (path.isEmpty())
                    return;
                ov.file = path;
                combo->setItemText(combo->count() - 1, QStringLiteral("Fichier : %1").arg(QFileInfo(path).fileName()));
            } else {
                ov.glyph = id;
            }
            emit glyphChanged(key, ov);
        });
        ++row;
    }
    v->addWidget(m_table, 1);

    auto *logoRow = new QHBoxLayout();
    logoRow->addWidget(new QLabel(QStringLiteral("Logo (icons/logo.png, facultatif) :"), this));
    m_logo = new QLineEdit(this);
    m_logo->setReadOnly(true);
    m_logo->setPlaceholderText(QStringLiteral("logo intégré d'OSAI"));
    logoRow->addWidget(m_logo, 1);
    auto *browse = new QToolButton(this);
    browse->setText(QStringLiteral("…"));
    auto *clear = new QToolButton(this);
    clear->setText(QStringLiteral("✕"));
    logoRow->addWidget(browse);
    logoRow->addWidget(clear);
    v->addLayout(logoRow);
    connect(browse, &QToolButton::clicked, this, [this]() {
        const QString path = QFileDialog::getOpenFileName(this, QStringLiteral("Logo du bureau"), QString(),
                                                          QStringLiteral("Images (*.png *.webp *.jpg *.svg)"));
        if (!path.isEmpty())
            emit logoChanged(path);
    });
    connect(clear, &QToolButton::clicked, this, [this]() { emit logoChanged(QString()); });
}

void IconsPanel::setRecipe(const Recipe &recipe)
{
    m_loading = true;
    for (int row = 0; row < m_table->rowCount(); ++row) {
        const QString key = m_table->item(row, 1)->data(Qt::UserRole).toString();
        auto *combo = m_table->cellWidget(row, 2)->findChild<QComboBox *>(key);
        if (!combo)
            continue;
        const QSignalBlocker b(combo);
        const auto it = recipe.glyphs.find(key);
        if (it == recipe.glyphs.end()) {
            combo->setCurrentIndex(0);
        } else if (!it->second.file.isEmpty()) {
            combo->setItemText(combo->count() - 1, QStringLiteral("Fichier : %1").arg(QFileInfo(it->second.file).fileName()));
            combo->setCurrentIndex(combo->count() - 1);
        } else {
            combo->setCurrentIndex(std::max(0, combo->findData(it->second.glyph)));
        }
    }
    m_logo->setText(recipe.logoFile);
    m_loading = false;
}

void IconsPanel::setIcons(const std::map<QString, QImage> &icons)
{
    for (int row = 0; row < m_table->rowCount(); ++row) {
        const QString key = m_table->item(row, 1)->data(Qt::UserRole).toString();
        const auto it = icons.find(key);
        QIcon icon;
        if (it != icons.end())
            icon = QIcon(QPixmap::fromImage(it->second.scaled(80, 80, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
        m_table->item(row, 0)->setIcon(icon);
        m_table->item(row, 0)->setText(it == icons.end() ? QStringLiteral("—") : QString());
    }
}

} // namespace ligt
