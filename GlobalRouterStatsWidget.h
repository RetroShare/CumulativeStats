/*******************************************************************************
 * GlobalRouterStatsWidget.h                                                   *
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
#include <QWidget>
#include <vector>

#include <retroshare/rsgrouter.h>

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
QT_CHARTS_USE_NAMESPACE
#endif

namespace Ui {
class GlobalRouterStatsWidget;
}

/// Live view of the global router: pending messages, routes and own keys
class GlobalRouterStatsWidget : public QWidget
{
    Q_OBJECT
public:
    explicit GlobalRouterStatsWidget(QWidget *parent = nullptr);
    ~GlobalRouterStatsWidget();

    void setTheme(QChart::ChartTheme theme);

    void refresh();

protected:
    void showEvent(QShowEvent *event) override;

private:
    typedef std::vector<RsGRouter::GRouterRoutingCacheInfo> Messages;

    void updateMessages(const Messages& messages);
    void updateRoutes(const RsGRouter::GRouterRoutingMatrixInfo& info);
    void updateOwnKeys(const RsGRouter::GRouterRoutingMatrixInfo& info);

    Ui::GlobalRouterStatsWidget *ui;
};
