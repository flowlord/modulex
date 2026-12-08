#include "PreviewView.h"

#include <QPainter>

namespace ligt {

PreviewView::PreviewView(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(480, 270);
    setAttribute(Qt::WA_OpaquePaintEvent);
    setAccessibleName(QStringLiteral("Theme preview in OSAI"));
}

void PreviewView::setImage(const QImage &image)
{
    m_image = image;
    rescale();
    update();
}

void PreviewView::setBusy(bool busy)
{
    if (m_busy == busy)
        return;
    m_busy = busy;
    update();
}

void PreviewView::setActualSize(bool actual)
{
    m_actual = actual;
    rescale();
    update();
}

void PreviewView::resizeEvent(QResizeEvent *) { rescale(); }

void PreviewView::rescale()
{
    if (m_image.isNull()) {
        m_scaled = QPixmap();
        return;
    }
    const qreal dpr = devicePixelRatioF();
    QSizeF avail = QSizeF(size()) * dpr;
    QSizeF s = m_image.size();
    if (!m_actual || s.width() > avail.width() || s.height() > avail.height())
        s.scale(avail, Qt::KeepAspectRatio);
    QPixmap pm = QPixmap::fromImage(s.toSize() == m_image.size() ? m_image
                                                                   : m_image.scaled(s.toSize(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    pm.setDevicePixelRatio(dpr);
    m_scaled = pm;
    const QSizeF logical = s / dpr;
    m_target = QRect(int((width() - logical.width()) / 2), int((height() - logical.height()) / 2), int(logical.width()),
                     int(logical.height()));
}

void PreviewView::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), palette().window());
    if (!m_scaled.isNull())
        p.drawPixmap(m_target.topLeft(), m_scaled);
    if (m_busy) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0, 0, 0, 120));
        const QRect pill(width() - 132, 10, 120, 26);
        p.drawRoundedRect(pill, 13, 13);
        p.setPen(Qt::white);
        p.drawText(pill, Qt::AlignCenter, QStringLiteral("Rendering…"));
    }
}

} // namespace ligt
