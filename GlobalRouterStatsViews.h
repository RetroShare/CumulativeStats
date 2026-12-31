/*******************************************************************************
 * GlobalRouterStatsViews.h                                                    *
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

#pragma once

#include <QWidget>
#include <map>
#include <vector>

#include <retroshare/rsgrouter.h>

#include "StatsUtils.h"

/// Horizontal bars with a title, one line per entry: name, bar, text
class RankedBarView : public QWidget
{
    Q_OBJECT
public:
    struct Bar
    {
        QString name;
        double value;
        QString text; // at the end of the bar
    };

    explicit RankedBarView(QWidget *parent = nullptr);

    void setTitle(const QString& title, const QString& emptyText);
    void setBars(const std::vector<Bar>& bars);
    void setColors(const ThemeColors& colors);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QString mTitle, mEmptyText;
    std::vector<Bar> mBars;
    ThemeColors mColors;
};

/**
 * Routing matrix: one row per known destination, one column per friend. The color
 * is the probability that a message for the destination is sent through the friend.
 *
 * Friends without any route are left out. The friends that are the best route most
 * often come first, and the destinations are grouped by their best route.
 */
class RoutingMatrixView : public QWidget
{
    Q_OBJECT
public:
    explicit RoutingMatrixView(QWidget *parent = nullptr);

    struct Column
    {
        QString name;
        int bestRouteCount; // number of destinations that are best reached through this friend
    };

    void setMatrix(const RsGRouter::GRouterRoutingMatrixInfo& info);
    void setColors(const ThemeColors& colors);

    const std::vector<Column>& columns() const { return mColumns; }
    int rowCount() const { return (int)mRows.size(); }

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    bool event(QEvent *event) override; // tooltips

private:
    struct Row
    {
        GRouterKeyId destination;
        std::vector<float> probabilities; // one per column
        int best;                         // column
    };
    struct Geometry { int margin, rowHeight, headerHeight, nameWidth; double cellWidth; };
    Geometry geometryForSize() const;
    QString destinationName(const GRouterKeyId& id);

    std::vector<Column> mColumns;
    std::vector<Row> mRows;
    std::map<GRouterKeyId, QString> mNames; // only known identities
    ThemeColors mColors;
};

/// Nickname of an identity, or its shortened id if it is not known (yet)
QString identityName(const RsGxsId& id, bool *known = nullptr);
