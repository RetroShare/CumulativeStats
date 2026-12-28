/*******************************************************************************
 * TurtleStatsViews.h                                                          *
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

#include <QChartView>
#include <QColor>
#include <QString>
#include <QWidget>
#include <vector>

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
QT_CHARTS_USE_NAMESPACE
#endif

/// QChartView that can be used as a promoted widget in Designer with Qt 5 and Qt 6
class TurtleChartView : public QChartView
{
public:
    explicit TurtleChartView(QWidget *parent = nullptr);

    /// Plot background, also if the theme uses a gradient
    QColor surfaceColor() const;
};

/**
 * Requests per friend: one row per friend, with the requests of the last minute
 * by age on the left and by number of hops on the right. Each part has its own
 * color scale, otherwise the few busy hop counts would hide the differences by age.
 */
class TurtleHeatmap : public QWidget
{
    Q_OBJECT
public:
    static const int MAX_AGE = 60;  // seconds, inclusive
    static const int MAX_DEPTH = 7; // hops, inclusive

    struct Row
    {
        QString name;
        std::vector<int> byAge;   // MAX_AGE + 1 entries
        std::vector<int> byDepth; // MAX_DEPTH + 1 entries
        int total = 0;
    };

    explicit TurtleHeatmap(QWidget *parent = nullptr);

    void setRows(const std::vector<Row>& rows);
    void setColors(const QColor& surface, const QColor& text, const QColor& accent);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    bool event(QEvent *event) override; // tooltips

private:
    struct Geometry
    {
        int margin, rowHeight, headerHeight, nameWidth, totalWidth;
        QRectF age, depth; // plot areas without header
    };
    Geometry geometryForSize() const;
    QColor cellColor(int value, int maximum) const;

    std::vector<Row> mRows;
    int mMaxAge = 0;
    int mMaxDepth = 0;

    QColor mSurface, mText, mAccent;
};
