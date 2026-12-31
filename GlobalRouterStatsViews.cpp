/*******************************************************************************
 * GlobalRouterStatsViews.cpp                                                  *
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

#include "GlobalRouterStatsViews.h"

#include <QHelpEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QToolTip>

#include <algorithm>

#include <retroshare/rsidentity.h>

namespace {

ThemeColors paletteColors(const QWidget *widget)
{
    ThemeColors colors;
    colors.surface = widget->palette().color(QPalette::Base);
    colors.text = widget->palette().color(QPalette::Text);
    colors.accent = widget->palette().color(QPalette::Highlight);
    return colors;
}

const int MIN_CELL_WIDTH = 14;
const int MAX_CELL_WIDTH = 60;

} // namespace

QString identityName(const RsGxsId& id, bool *known)
{
    RsIdentityDetails details;
    const bool found = rsIdentity && rsIdentity->getIdDetails(id, details) && !details.mNickname.empty();
    if (known) *known = found;

    return found ? QString::fromUtf8(details.mNickname.c_str())
                 : QString::fromStdString(id.toStdString()).left(12) + "...";
}

// ---------------------------------------------------------------- RankedBarView

RankedBarView::RankedBarView(QWidget *parent)
    : QWidget(parent), mColors(paletteColors(this))
{
}

void RankedBarView::setTitle(const QString& title, const QString& emptyText)
{
    mTitle = title;
    mEmptyText = emptyText;
    update();
}

void RankedBarView::setBars(const std::vector<Bar>& bars)
{
    mBars = bars;
    updateGeometry();
    update();
}

void RankedBarView::setColors(const ThemeColors& colors)
{
    mColors = colors;
    update();
}

QSize RankedBarView::minimumSizeHint() const
{
    return QSize(220, fontMetrics().height() * 7);
}

QSize RankedBarView::sizeHint() const
{
    return QSize(400, fontMetrics().height() * 14);
}

void RankedBarView::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), mColors.surface);

    const QFontMetrics fm(font());
    const int margin = fm.height() / 2;

    painter.setPen(mColors.text);
    painter.drawText(QRect(0, margin, width(), fm.height()), Qt::AlignCenter, mTitle);

    const int top = 2 * margin + fm.height();
    if (mBars.empty()) {
        painter.setPen(mixColors(mColors.surface, mColors.text, 0.65));
        painter.drawText(QRect(0, top, width(), height() - top), Qt::AlignCenter, mEmptyText);
        return;
    }

    const int minRowHeight = fm.height() + 4;
    const int available = height() - top - margin;
    const int rows = std::min((int)mBars.size(), std::max(1, available / minRowHeight));
    const int rowHeight = std::min(available / rows, fm.height() * 2);

    // If not all bars fit, the last row tells how many are missing
    const int count = rows < (int)mBars.size() ? std::max(1, rows - 1) : rows;

    int nameWidth = 0, textWidth = 0;
    double maximum = 0;
    for (int i = 0; i < count; ++i) {
        nameWidth = std::max(nameWidth, fm.boundingRect(mBars[i].name).width() + 4);
        textWidth = std::max(textWidth, fm.boundingRect(mBars[i].text).width() + 4);
        maximum = std::max(maximum, mBars[i].value);
    }
    nameWidth = std::min(nameWidth, width() * 2 / 5);

    const int left = 2 * margin + nameWidth;
    const double barSpace = std::max(10, width() - left - textWidth - 2 * margin);

    for (int i = 0; i < count; ++i) {
        const Bar& bar = mBars[i];
        const int y = top + i * rowHeight;

        painter.setPen(mColors.text);
        painter.drawText(QRect(margin, y, nameWidth, rowHeight), Qt::AlignLeft | Qt::AlignVCenter,
                         fm.elidedText(bar.name, Qt::ElideRight, nameWidth));

        const double length = maximum > 0 ? barSpace * bar.value / maximum : 0;
        if (length > 0) {
            const double barHeight = std::min(rowHeight - 4, fm.height());
            painter.setPen(Qt::NoPen);
            painter.setBrush(mColors.accent);
            painter.drawRoundedRect(QRectF(left, y + (rowHeight - barHeight) / 2.0, std::max(length, 3.0), barHeight), 2, 2);
        }

        painter.setPen(mColors.text);
        painter.drawText(QRectF(left + length + margin, y, textWidth, rowHeight), Qt::AlignLeft | Qt::AlignVCenter, bar.text);
    }

    if (count < rows) {
        painter.setPen(mixColors(mColors.surface, mColors.text, 0.65));
        painter.drawText(QRect(margin, top + count * rowHeight, width() - 2 * margin, rowHeight), Qt::AlignLeft | Qt::AlignVCenter,
                         tr("+ %1 more").arg(mBars.size() - count));
    }
}

// ------------------------------------------------------------ RoutingMatrixView

RoutingMatrixView::RoutingMatrixView(QWidget *parent)
    : QWidget(parent), mColors(paletteColors(this))
{
}

void RoutingMatrixView::setMatrix(const RsGRouter::GRouterRoutingMatrixInfo& info)
{
    const size_t nbFriends = info.friend_ids.size();
    std::vector<int> bestCount(nbFriends, 0);
    std::vector<bool> used(nbFriends, false);

    mColumns.clear();
    mRows.clear();

    for (const auto& entry : info.per_friend_probabilities) {
        const std::vector<float>& p = entry.second;

        int best = -1;
        for (size_t i = 0; i < std::min(p.size(), nbFriends); ++i)
            if (p[i] > 0) {
                used[i] = true;
                if (best < 0 || p[i] > p[best]) best = (int)i;
            }

        if (best < 0)
            continue; // destination without any route

        ++bestCount[best];
        mRows.push_back(Row{ entry.first, p, best });
    }

    // Columns: most important friends first
    std::vector<int> order;
    for (size_t i = 0; i < nbFriends; ++i)
        if (used[i]) order.push_back((int)i);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return bestCount[a] > bestCount[b]; });

    std::vector<int> columnOf(nbFriends, -1);
    for (size_t c = 0; c < order.size(); ++c) {
        columnOf[order[c]] = (int)c;
        mColumns.push_back(Column{ friendName(info.friend_ids[order[c]]), bestCount[order[c]] });
    }

    for (Row& row : mRows) {
        std::vector<float> sorted(order.size(), 0);
        for (size_t c = 0; c < order.size(); ++c)
            if ((size_t)order[c] < row.probabilities.size()) sorted[c] = row.probabilities[order[c]];
        row.probabilities.swap(sorted);
        row.best = columnOf[row.best];
    }

    // Rows: grouped by best route, clearest routes first
    std::stable_sort(mRows.begin(), mRows.end(), [](const Row& a, const Row& b) {
        return a.best != b.best ? a.best < b.best : a.probabilities[a.best] > b.probabilities[b.best];
    });

    setMinimumSize(minimumSizeHint());
    updateGeometry();
    update();
}

void RoutingMatrixView::setColors(const ThemeColors& colors)
{
    mColors = colors;
    update();
}

RoutingMatrixView::Geometry RoutingMatrixView::geometryForSize() const
{
    const QFontMetrics fm(font());

    Geometry g;
    g.margin = fm.height() / 2;
    g.rowHeight = fm.height() + 4;
    g.nameWidth = fm.height() * 11;

    int longest = 0;
    for (const Column& column : mColumns)
        longest = std::max(longest, fm.boundingRect(column.name).width());
    g.headerHeight = std::min(longest, fm.height() * 8) + g.margin; // vertical names

    const double available = width() - 2.0 * g.margin - g.nameWidth;
    g.cellWidth = mColumns.empty() ? MAX_CELL_WIDTH
                : std::max((double)MIN_CELL_WIDTH, std::min((double)MAX_CELL_WIDTH, available / mColumns.size()));
    return g;
}

QSize RoutingMatrixView::minimumSizeHint() const
{
    const Geometry g = geometryForSize();
    return QSize(2 * g.margin + g.nameWidth + (int)mColumns.size() * std::max(MIN_CELL_WIDTH, fontMetrics().height()),
                 2 * g.margin + g.headerHeight + g.rowHeight * std::max(1, rowCount()));
}

QSize RoutingMatrixView::sizeHint() const
{
    return minimumSizeHint();
}

QString RoutingMatrixView::destinationName(const GRouterKeyId& id)
{
    const auto it = mNames.find(id);
    if (it != mNames.end())
        return it->second;

    bool known = false;
    const QString name = identityName(id, &known);
    if (known) mNames[id] = name; // others may still be loaded, ask again next time
    return name;
}

void RoutingMatrixView::paintEvent(QPaintEvent *event)
{
    QPainter painter(this);
    painter.fillRect(event->rect(), mColors.surface);

    const QFontMetrics fm(font());
    const QColor empty = mixColors(mColors.surface, mColors.text, 0.07);

    if (mRows.empty()) {
        painter.setPen(mixColors(mColors.surface, mColors.text, 0.65));
        painter.drawText(rect(), Qt::AlignCenter, tr("No routes known yet"));
        return;
    }

    const Geometry g = geometryForSize();
    const int top = g.margin + g.headerHeight;
    const int left = g.margin + g.nameWidth;

    painter.setPen(mColors.text);
    if (event->rect().top() < top) {
        for (size_t c = 0; c < mColumns.size(); ++c) {
            painter.save();
            painter.translate(left + (c + 0.5) * g.cellWidth, top - g.margin / 2.0);
            painter.rotate(-90);
            painter.drawText(QRectF(0, -fm.height() / 2.0, g.headerHeight - g.margin, fm.height()), Qt::AlignLeft | Qt::AlignVCenter,
                             fm.elidedText(mColumns[c].name, Qt::ElideRight, g.headerHeight - g.margin));
            painter.restore();
        }
    }

    // Only the visible rows, there can be thousands of destinations
    const int first = std::max(0, (event->rect().top() - top) / g.rowHeight);
    const int last = std::min(rowCount() - 1, (event->rect().bottom() - top) / g.rowHeight);

    for (int r = first; r <= last; ++r) {
        const Row& row = mRows[r];
        const int y = top + r * g.rowHeight;

        painter.setPen(mColors.text);
        painter.drawText(QRect(g.margin, y, g.nameWidth - g.margin, g.rowHeight), Qt::AlignLeft | Qt::AlignVCenter,
                         fm.elidedText(destinationName(row.destination), Qt::ElideRight, g.nameWidth - g.margin));

        for (size_t c = 0; c < row.probabilities.size(); ++c) {
            const float p = row.probabilities[c];
            painter.fillRect(QRectF(left + c * g.cellWidth, y + 1, g.cellWidth - 2, g.rowHeight - 2),
                             p > 0 ? mixColors(mColors.surface, mColors.accent, 0.2 + 0.8 * p) : empty);
        }
    }
}

bool RoutingMatrixView::event(QEvent *event)
{
    if (event->type() != QEvent::ToolTip)
        return QWidget::event(event);

    const QHelpEvent *help = static_cast<QHelpEvent*>(event);
    const Geometry g = geometryForSize();
    const int x = help->pos().x() - g.margin - g.nameWidth;
    const int y = help->pos().y() - g.margin - g.headerHeight;
    const int c = x < 0 ? -1 : (int)(x / g.cellWidth);
    const int r = y < 0 ? -1 : y / g.rowHeight;
    const bool validColumn = c >= 0 && c < (int)mColumns.size();

    QString text;
    if (r < 0 && validColumn)
        text = tr("%1\nBest route for %2 destinations").arg(mColumns[c].name).arg(mColumns[c].bestRouteCount);
    else if (r >= 0 && r < rowCount()) {
        const Row& row = mRows[r];
        text = destinationName(row.destination) + "\n";
        text += validColumn ? tr("through %1: %2%").arg(mColumns[c].name).arg(100.0 * row.probabilities[c], 0, 'f', 1)
                            : QString::fromStdString(row.destination.toStdString());
    }

    if (text.isEmpty())
        QToolTip::hideText();
    else
        QToolTip::showText(help->globalPos(), text, this);
    return true;
}
