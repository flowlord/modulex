#include "Xmb.h"

#include "OsaiFormat.h"

#include <algorithm>

namespace ligt {

using C = osai::XmbConstants;

XmbGeometry XmbGeometry::forSize(const QSizeF &size, double bottomMargin)
{
    XmbGeometry g;
    g.size = QSizeF(size.width(), size.height() - bottomMargin);
    const double w = g.size.width(), h = g.size.height();
    g.catSelX = w * C::catSelXRatio;
    g.baseY = h * C::baseYRatio;
    g.catSpacing = std::max(C::catSpacingMin, std::min(C::catSpacingMax, w * C::catSpacingRatio));
    g.itemSelY = g.baseY + std::max(C::itemSelMin, h * C::itemSelRatio);
    g.itemsX = g.catSelX + C::itemsXOffset;
    return g;
}

QRectF XmbGeometry::categoryCell(double offset) const
{
    return QRectF(catSelX + offset * catSpacing - C::cell / 2.0, baseY - C::cell / 2.0, C::cell, C::cell);
}

QRectF XmbGeometry::selectedIconBox() const
{
    const QRectF cell = categoryCell(0);
    // y = (cell - 92) / 2 - 7 dans XmbCategory.qml.
    return QRectF(cell.x() + (C::cell - C::iconSelected) / 2.0, cell.y() + (C::cell - C::iconSelected) / 2.0 - 7.0,
                  C::iconSelected, C::iconSelected);
}

QRectF XmbGeometry::idleIconBox(double offset) const
{
    const QRectF cell = categoryCell(offset);
    const QRectF box(cell.x() + (C::cell - C::iconSelected) / 2.0, cell.y() + (C::cell - C::iconSelected) / 2.0 - 7.0,
                     C::iconSelected, C::iconSelected);
    const double s = C::iconIdle;
    return QRectF(box.center().x() - s / 2.0, box.center().y() - s / 2.0, s, s);
}

QRectF XmbGeometry::categoryLabelBox(double labelWidth) const
{
    const QRectF box = selectedIconBox();
    // anchors.top: iconBox.bottom ; topMargin 12 ; police 15 px.
    return QRectF(catSelX - labelWidth / 2.0, box.bottom() + 12.0, labelWidth, 19.0);
}

QRectF XmbGeometry::rowRect(int k) const
{
    return QRectF(itemsX, itemSelY + k * C::itemPitch, 590.0, C::itemPitch);
}

QRectF XmbGeometry::rowIconBox(int k) const
{
    const double cy = rowCenterY(k);
    return QRectF(itemsX, cy - C::itemIcon / 2.0, C::itemIcon, C::itemIcon);
}

double XmbGeometry::edgeOpacity(int k) const
{
    if (k == 0)
        return 1.0;
    const double yy = itemSelY + k * C::itemPitch;
    const double top = baseY + 74.0;
    const double bottom = size.height() - 46.0;
    if (yy < top)
        return std::max(0.0, 1.0 - (top - yy) / 82.0);
    if (yy > bottom)
        return std::max(0.0, 1.0 - (yy - bottom) / 78.0);
    return 1.0;
}

XmbZones zonesForSize(const QSizeF &size)
{
    const XmbGeometry g = XmbGeometry::forSize(size);
    const double w = size.width(), h = size.height();
    auto norm = [&](const QRectF &r) {
        const QRectF n(r.x() / w, r.y() / h, r.width() / w, r.height() / h);
        return n.intersected(QRectF(0, 0, 1, 1));
    };
    XmbZones z;
    const double listTop = g.baseY + 74.0 - 24.0, listBottom = h - 46.0 + 30.0;
    z.list = norm(QRectF(g.itemsX - 15.0, listTop, 15.0 + 560.0, listBottom - listTop));
    const double rowCy = g.rowCenterY(0);
    z.selectedRow = norm(QRectF(g.itemsX - 15.0, rowCy - C::plateHeight / 2.0, 430.0, C::plateHeight));
    const QRectF icon = g.selectedIconBox();
    z.categoryRow = norm(QRectF(0, icon.y(), w, icon.height()));
    z.categoryLabel = norm(g.categoryLabelBox(150.0));
    z.statusBar = norm(QRectF(0, 0, w, C::statusBarHeight));
    return z;
}

QVector<QSizeF> referenceScreens()
{
    return {QSizeF(1280, 720), QSizeF(1920, 1080), QSizeF(2560, 1440)};
}

XmbZones commonZones()
{
    XmbZones u;
    bool first = true;
    for (const QSizeF &s : referenceScreens()) {
        const XmbZones z = zonesForSize(s);
        if (first) {
            u = z;
            first = false;
            continue;
        }
        u.list = u.list.united(z.list);
        u.selectedRow = u.selectedRow.united(z.selectedRow);
        u.categoryRow = u.categoryRow.united(z.categoryRow);
        u.categoryLabel = u.categoryLabel.united(z.categoryLabel);
        u.statusBar = u.statusBar.united(z.statusBar);
    }
    return u;
}

} // namespace ligt
