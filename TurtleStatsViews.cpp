/*******************************************************************************
 * TurtleStatsViews.cpp                                                        *
 *                                                                             *
 * Copyright (C) 2026                                                          *
 *                                                                             *
 * This program is free software: you can redistribute it and/or modify        *
 * it under the terms of the GNU Affero General Public License as              *
 * published by the Free Software Foundation, either version 3 of the          *
 * License, or (at your option) any later version.                             *
 *                                                                             *
 * This program is distributed in the hope that it will be useful,             *
 * but WITHOUT ANY WARRANTY; without even the implied warranty of              *
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the                *
 * GNU Affero General Public License for more details.                         *
 *                                                                             *
 * You should have received a copy of the GNU Affero General Public License    *
 * along with this program. If not, see <https://www.gnu.org/licenses/>.       *
 *                                                                             *
 *******************************************************************************/

#include "TurtleStatsViews.h"

#include <QChart>
#include <QGradient>
#include <QGraphicsLayout>
#include <QHelpEvent>
#include <QPainter>
#include <QToolTip>

#include <algorithm>

namespace {

QColor mix(const QColor& from, const QColor& to, double amount)
{
    return QColor::fromRgbF(from.redF()   + (to.redF()   - from.redF())   * amount,
                            from.greenF() + (to.greenF() - from.greenF()) * amount,
                            from.blueF()  + (to.blueF()  - from.blueF())  * amount);
}

} // namespace

TurtleChartView::TurtleChartView(QWidget *parent)
    : QChartView(new QChart(), parent)
{
    setRenderHint(QPainter::Antialiasing);
    chart()->setAnimationOptions(QChart::NoAnimation);

    // Leave the space to the plot
    chart()->setMargins(QMargins(6, 4, 10, 4));
    chart()->layout()->setContentsMargins(0, 0, 0, 0);
}

QColor TurtleChartView::surfaceColor() const
{
    const QBrush brush = chart()->backgroundBrush();
    if (brush.gradient() && !brush.gradient()->stops().isEmpty())
        return brush.gradient()->stops().last().second;
    return brush.color();
}

TurtleHeatmap::TurtleHeatmap(QWidget *parent)
    : QWidget(parent)
    , mSurface(palette().color(QPalette::Base))
    , mText(palette().color(QPalette::Text))
    , mAccent(palette().color(QPalette::Highlight))
{
}

void TurtleHeatmap::setRows(const std::vector<Row>& rows)
{
    mRows = rows;
    mMaxAge = mMaxDepth = 0;

    for (const Row& row : mRows) {
        for (int value : row.byAge)   mMaxAge = std::max(mMaxAge, value);
        for (int value : row.byDepth) mMaxDepth = std::max(mMaxDepth, value);
    }

    updateGeometry(); // the height depends on the number of rows
    update();
}

void TurtleHeatmap::setColors(const QColor& surface, const QColor& text, const QColor& accent)
{
    mSurface = surface;
    mText = text;
    mAccent = accent;
    update();
}

TurtleHeatmap::Geometry TurtleHeatmap::geometryForSize() const
{
    const QFontMetrics fm(font());

    Geometry g;
    g.margin = fm.height() / 2;
    g.rowHeight = fm.height() + 4;
    g.headerHeight = 2 * fm.height() + 6; // title and scale
    g.totalWidth = fm.boundingRect("000000").width();
    g.nameWidth = fm.height() * 4;
    for (const Row& row : mRows)
        g.nameWidth = std::max(g.nameWidth, fm.boundingRect(row.name).width() + g.margin);
    g.nameWidth = std::min(g.nameWidth, width() / 4);

    const double gap = 2.0 * g.margin;
    const double available = std::max(100.0, width() - 2.0 * g.margin - g.nameWidth - g.totalWidth - 2 * gap);
    const double depthWidth = available * 0.24;
    const double top = g.margin + g.headerHeight;
    const double height = g.rowHeight * (double)mRows.size();

    g.age = QRectF(g.margin + g.nameWidth, top, available - depthWidth, height);
    g.depth = QRectF(g.age.right() + gap, top, depthWidth, height);
    return g;
}

QSize TurtleHeatmap::sizeHint() const
{
    return QSize(600, minimumSizeHint().height());
}

QSize TurtleHeatmap::minimumSizeHint() const
{
    const Geometry g = geometryForSize();
    return QSize(300, 2 * g.margin + g.headerHeight + g.rowHeight * (int)std::max<size_t>(mRows.size(), 1));
}

QColor TurtleHeatmap::cellColor(int value, int maximum) const
{
    if (value <= 0 || maximum <= 0)
        return mix(mSurface, mText, 0.07);

    // Start well above the color of empty cells, so that a single request is visible
    return mix(mSurface, mAccent, 0.25 + 0.75 * value / maximum);
}

void TurtleHeatmap::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.fillRect(rect(), mSurface);

    const Geometry g = geometryForSize();
    const QFontMetrics fm(font());
    const QColor mutedText = mix(mSurface, mText, 0.65);

    if (mRows.empty()) {
        painter.setPen(mutedText);
        painter.drawText(rect(), Qt::AlignCenter, tr("No requests in the last minute"));
        return;
    }

    // Header: title and scale
    const double titleTop = g.margin;
    const double scaleTop = titleTop + fm.height() + 2;

    painter.setPen(mText);
    painter.drawText(QRectF(g.age.left(), titleTop, g.age.width(), fm.height()), Qt::AlignLeft, tr("Age (seconds)"));
    painter.drawText(QRectF(g.depth.left(), titleTop, g.depth.width(), fm.height()), Qt::AlignLeft, tr("Hops"));
    painter.drawText(QRectF(g.depth.right(), titleTop, g.totalWidth + g.margin, fm.height()), Qt::AlignRight, tr("Total"));

    const double ageCell = g.age.width() / (MAX_AGE + 1);
    const double depthCell = g.depth.width() / (MAX_DEPTH + 1);

    painter.setPen(mutedText);
    for (int age = 0; age <= MAX_AGE; age += 10)
        painter.drawText(QRectF(g.age.left() + (age + 0.5) * ageCell - 30, scaleTop, 60, fm.height()), Qt::AlignHCenter, QString::number(age));
    for (int depth = 0; depth <= MAX_DEPTH; ++depth)
        painter.drawText(QRectF(g.depth.left() + depth * depthCell, scaleTop, depthCell, fm.height()), Qt::AlignHCenter, QString::number(depth));

    // Rows
    for (size_t r = 0; r < mRows.size(); ++r) {
        const Row& row = mRows[r];
        const double y = g.age.top() + r * g.rowHeight;

        painter.setPen(mText);
        painter.drawText(QRectF(g.margin, y, g.nameWidth - g.margin, g.rowHeight), Qt::AlignLeft | Qt::AlignVCenter,
                         fm.elidedText(row.name, Qt::ElideRight, g.nameWidth - g.margin));
        painter.drawText(QRectF(g.depth.right(), y, g.totalWidth + g.margin, g.rowHeight), Qt::AlignRight | Qt::AlignVCenter,
                         QString::number(row.total));

        for (size_t i = 0; i < row.byAge.size(); ++i)
            painter.fillRect(QRectF(g.age.left() + i * ageCell, y + 1, ageCell - 1, g.rowHeight - 2), cellColor(row.byAge[i], mMaxAge));
        for (size_t i = 0; i < row.byDepth.size(); ++i)
            painter.fillRect(QRectF(g.depth.left() + i * depthCell, y + 1, depthCell - 1, g.rowHeight - 2), cellColor(row.byDepth[i], mMaxDepth));
    }
}

bool TurtleHeatmap::event(QEvent *event)
{
    if (event->type() != QEvent::ToolTip)
        return QWidget::event(event);

    const QHelpEvent *help = static_cast<QHelpEvent*>(event);
    const Geometry g = geometryForSize();
    const QPointF pos = help->pos();
    const int r = (int)((pos.y() - g.age.top()) / g.rowHeight);

    QString text;
    if (pos.y() >= g.age.top() && r < (int)mRows.size()) {
        const Row& row = mRows[r];

        if (g.age.contains(pos)) {
            const int i = std::min((int)((pos.x() - g.age.left()) / g.age.width() * (MAX_AGE + 1)), (int)MAX_AGE);
            text = tr("%1\n%2 s ago: %3 requests").arg(row.name).arg(i).arg(row.byAge[i]);
        } else if (g.depth.contains(pos)) {
            const int i = std::min((int)((pos.x() - g.depth.left()) / g.depth.width() * (MAX_DEPTH + 1)), (int)MAX_DEPTH);
            text = tr("%1\n%2 hops: %3 requests").arg(row.name).arg(i).arg(row.byDepth[i]);
        } else if (pos.x() < g.age.left()) {
            text = row.name;
        }
    }

    if (text.isEmpty())
        QToolTip::hideText();
    else
        QToolTip::showText(help->globalPos(), text, this);
    return true;
}
