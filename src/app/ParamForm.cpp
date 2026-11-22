#include "ParamForm.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QSet>
#include <QSignalBlocker>
#include <QSlider>
#include <QToolButton>
#include <QVBoxLayout>
#include <cmath>

namespace ligt {

namespace {
QString defaultText(const ParamDesc &d)
{
    switch (d.type) {
    case ParamType::Choice:
        return d.choices.empty() ? QString() : d.choices[size_t(d.def)].label;
    case ParamType::Color:
        return d.defColor;
    case ParamType::Bool:
        return d.def != 0.0 ? QStringLiteral("activé") : QStringLiteral("désactivé");
    case ParamType::Int:
    case ParamType::Real:
        return QLocale().toString(d.def, 'g', 6) + (d.unit.isEmpty() ? QString() : QStringLiteral(" ") + d.unit);
    }
    return {};
}

void paintSwatch(QPushButton *b, const Rgba &c)
{
    const QColor q = color::toQColor(c);
    b->setText(color::toHex(c));
    b->setStyleSheet(QStringLiteral("QPushButton { background:%1; color:%2; border:1px solid #556; border-radius:4px; padding:3px 8px; }")
                         .arg(q.name(), color::luminance(c) > 0.4f ? QStringLiteral("#111") : QStringLiteral("#fff")));
}
} // namespace

ParamForm::ParamForm(const QStringList &groups, QWidget *parent) : QWidget(parent)
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(10);
    QGroupBox *box = nullptr;
    QFormLayout *form = nullptr;
    QString current;
    for (const ParamDesc &d : paramSchema()) {
        if (!groups.contains(d.group))
            continue;
        if (d.group != current) {
            current = d.group;
            box = new QGroupBox(d.group, this);
            form = new QFormLayout(box);
            form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
            form->setRowWrapPolicy(QFormLayout::DontWrapRows);
            form->setLabelAlignment(Qt::AlignLeft);
            outer->addWidget(box);
        }
        Row row;
        row.desc = &d;
        row.form = form;
        auto *label = new QLabel(d.label + (d.unit.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(d.unit)), box);
        label->setToolTip(d.help);
        // Pas de retour à la ligne : QFormLayout gère mal la hauteur selon la
        // largeur des lignes masquées puis réaffichées (lignes écrasées).
        label->setWordWrap(false);
        row.label = label;
        QWidget *field = makeEditor(d, row);
        field->setToolTip(d.help);
        field->setAccessibleName(d.label);
        label->setBuddy(field);
        // Champ + bouton ↺ : chaque réglage revient seul à sa valeur par défaut.
        auto *cell = new QWidget(box);
        auto *ch = new QHBoxLayout(cell);
        ch->setContentsMargins(0, 0, 0, 0);
        ch->setSpacing(4);
        ch->addWidget(field, 1);
        auto *reset = new QToolButton(cell);
        reset->setText(QStringLiteral("↺"));
        reset->setAutoRaise(true);
        reset->setFocusPolicy(Qt::TabFocus);
        reset->setAccessibleName(QStringLiteral("Réinitialiser « %1 »").arg(d.label));
        reset->setToolTip(QStringLiteral("Revenir à la valeur par défaut : %1").arg(defaultText(d)));
        ch->addWidget(reset);
        row.reset = reset;
        row.editor = cell;
        form->addRow(label, cell);
        m_rows.push_back(std::move(row));
    }
    for (Row &r : m_rows)
        connect(r.reset, &QToolButton::clicked, this, [this, &r]() { resetRow(r); });
    outer->addStretch(1);
    setValues(ParamValues());
}

QWidget *ParamForm::makeEditor(const ParamDesc &d, Row &row)
{
    const QString key = d.key;
    switch (d.type) {
    case ParamType::Bool: {
        auto *cb = new QCheckBox(this);
        connect(cb, &QCheckBox::toggled, this, [this, key](bool on) {
            if (m_loading)
                return;
            m_values.set(key, on);
            refreshVisibility();
            emit valueChanged(key, on);
        });
        row.load = [cb, key](const ParamValues &v) {
            const QSignalBlocker b(cb);
            cb->setChecked(v.flag(key));
        };
        return cb;
    }
    case ParamType::Choice: {
        auto *combo = new QComboBox(this);
        for (const ParamChoice &c : d.choices)
            combo->addItem(c.label, c.key);
        connect(combo, &QComboBox::currentIndexChanged, this, [this, combo, key](int) {
            if (m_loading)
                return;
            const QString v = combo->currentData().toString();
            m_values.set(key, v);
            refreshVisibility();
            emit valueChanged(key, v);
        });
        row.load = [combo, key](const ParamValues &v) {
            const QSignalBlocker b(combo);
            combo->setCurrentIndex(std::max(0, combo->findData(v.choice(key))));
        };
        return combo;
    }
    case ParamType::Color: {
        auto *btn = new QPushButton(this);
        connect(btn, &QPushButton::clicked, this, [this, btn, key]() {
            const QColor picked = QColorDialog::getColor(color::toQColor(m_values.colorValue(key)), this, btn->toolTip());
            if (!picked.isValid())
                return;
            const QString hex = color::toHex(color::fromQColor(picked));
            m_values.set(key, hex);
            paintSwatch(btn, m_values.colorValue(key));
            refreshResetButtons();
            emit valueChanged(key, hex);
        });
        row.load = [btn, key](const ParamValues &v) { paintSwatch(btn, v.colorValue(key)); };
        return btn;
    }
    case ParamType::Int:
    case ParamType::Real: {
        auto *w = new QWidget(this);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        auto *slider = new QSlider(Qt::Horizontal, w);
        const double step = d.step > 0 ? d.step : 0.01;
        const int steps = std::max(1, int(std::lround((d.max - d.min) / step)));
        slider->setRange(0, steps);
        slider->setAccessibleName(d.label);
        auto *spin = new QDoubleSpinBox(w);
        const int decimals = d.type == ParamType::Int ? 0 : std::clamp(int(std::ceil(-std::log10(step))), 0, 3);
        spin->setDecimals(decimals);
        spin->setRange(d.min, d.max);
        spin->setSingleStep(step);
        spin->setMinimumWidth(78);
        spin->setKeyboardTracking(false);
        h->addWidget(slider, 1);
        h->addWidget(spin);
        const double mn = d.min;
        connect(slider, &QSlider::valueChanged, this, [this, spin, mn, step, key](int pos) {
            const double v = mn + pos * step;
            const QSignalBlocker b(spin);
            spin->setValue(v);
            if (m_loading)
                return;
            m_values.set(key, v);
            refreshVisibility();
            emit valueChanged(key, v);
        });
        connect(spin, &QDoubleSpinBox::valueChanged, this, [this, slider, mn, step, key](double v) {
            const QSignalBlocker b(slider);
            slider->setValue(int(std::lround((v - mn) / step)));
            if (m_loading)
                return;
            m_values.set(key, v);
            refreshVisibility();
            emit valueChanged(key, v);
        });
        row.load = [slider, spin, mn, step, key](const ParamValues &v) {
            const QSignalBlocker b1(slider), b2(spin);
            const double x = v.real(key);
            spin->setValue(x);
            slider->setValue(int(std::lround((x - mn) / step)));
        };
        return w;
    }
    }
    return new QWidget(this);
}

void ParamForm::setValues(const ParamValues &values)
{
    m_loading = true;
    m_values = values;
    for (Row &r : m_rows)
        if (r.load)
            r.load(values);
    m_loading = false;
    refreshVisibility();
}

void ParamForm::resetRow(Row &row)
{
    const QString key = row.desc->key;
    m_values.reset(key);
    m_loading = true;
    if (row.load)
        row.load(m_values);
    m_loading = false;
    refreshVisibility();
    emit valueChanged(key, m_values.raw(key));
}

void ParamForm::refreshResetButtons()
{
    for (Row &r : m_rows)
        if (r.reset)
            r.reset->setEnabled(!m_values.equalsDefault(r.desc->key));
}

void ParamForm::refreshVisibility()
{
    refreshResetButtons();
    QSet<QFormLayout *> touched;
    for (Row &r : m_rows) {
        const bool v = m_values.visible(*r.desc);
        if (v == r.shown)
            continue;
        // Ligne entière masquée (libellé, champ et espacement).
        r.form->setRowVisible(r.editor, v);
        r.shown = v;
        touched.insert(r.form);
    }
    if (touched.isEmpty())
        return;
    // Les libellés à retour à la ligne rendent la hauteur dépendante de la
    // largeur : le cache de chaque formulaire touché doit être vidé, sinon la
    // zone défilante garde l'ancienne hauteur et écrase les lignes réaffichées.
    for (QFormLayout *f : std::as_const(touched)) {
        f->invalidate();
        if (QWidget *box = f->parentWidget())
            box->updateGeometry();
    }
    if (layout()) {
        layout()->invalidate();
        layout()->activate();
    }
    updateGeometry();
}

} // namespace ligt
