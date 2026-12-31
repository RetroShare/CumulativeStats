/*******************************************************************************
 * StatsUtils.h                                                                *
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

#include <QChart>
#include <QColor>
#include <QString>

#include <retroshare/rstypes.h>

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
QT_CHARTS_USE_NAMESPACE
#endif

// Helpers shared by the statistics pages

QString sizeString(double bytes);

/// Name and location of a friend, because a friend can have several nodes
QString friendName(const RsPeerId& id);

QColor mixColors(const QColor& from, const QColor& to, double amount);

/// Colors of a chart theme, for views that are not drawn by Qt Charts
struct ThemeColors
{
    QColor surface, text, accent;
};
ThemeColors themeColors(QChart::ChartTheme theme);
