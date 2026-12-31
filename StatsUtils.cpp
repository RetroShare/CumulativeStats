/*******************************************************************************
 * StatsUtils.cpp                                                              *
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

#include "StatsUtils.h"
#include "TurtleStatsViews.h"

#include <QBarSeries>
#include <QBarSet>

#include <retroshare/rspeers.h>

QString sizeString(double bytes)
{
    static const char *units[] = { "B", "KB", "MB", "GB", "TB" };
    int unit = 0;
    while (bytes >= 1024 && unit < 4) {
        bytes /= 1024;
        ++unit;
    }
    return QString::number(bytes, 'f', unit == 0 ? 0 : 2) + " " + units[unit];
}

QString friendName(const RsPeerId& id)
{
    RsPeerDetails details;
    if (!rsPeers || !rsPeers->getPeerDetails(id, details))
        return QString::fromStdString(id.toStdString());

    QString name = QString::fromUtf8(details.name.c_str());
    if (!details.location.empty())
        name += " (" + QString::fromUtf8(details.location.c_str()) + ")";
    return name;
}

QColor mixColors(const QColor& from, const QColor& to, double amount)
{
    return QColor::fromRgbF(from.redF()   + (to.redF()   - from.redF())   * amount,
                            from.greenF() + (to.greenF() - from.greenF()) * amount,
                            from.blueF()  + (to.blueF()  - from.blueF())  * amount);
}

ThemeColors themeColors(QChart::ChartTheme theme)
{
    TurtleChartView view;
    QBarSet *set = new QBarSet(QString());
    *set << 1;
    QBarSeries *series = new QBarSeries();
    series->append(set);
    view.chart()->addSeries(series);
    view.chart()->setTheme(theme);

    ThemeColors colors;
    colors.surface = view.surfaceColor();
    colors.text = view.chart()->titleBrush().color();
    colors.accent = set->color();
    return colors;
}
