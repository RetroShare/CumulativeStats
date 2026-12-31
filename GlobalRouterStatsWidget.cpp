/*******************************************************************************
 * GlobalRouterStatsWidget.cpp                                                 *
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

#include "GlobalRouterStatsWidget.h"
#include "ui_GlobalRouterStatsWidget.h"
#include "StatsUtils.h"

#include <QDateTime>
#include <QHeaderView>
#include <QLocale>
#include <QTreeWidgetItem>

#include <algorithm>
#include <ctime>
#include <map>

#include <retroshare/rspeers.h>

namespace {

enum MessageColumn { COL_DESTINATION, COL_STATUS, COL_TUNNEL, COL_SIZE, COL_WAITING, COL_LAST_SENT, COL_COPIES, COL_FROM, COL_ID };

const int ROLE_SORT = Qt::UserRole;

// Sorts by the raw value if there is one
class SortItem : public QTreeWidgetItem
{
public:
    bool operator<(const QTreeWidgetItem& other) const override
    {
        const int column = treeWidget() ? treeWidget()->sortColumn() : 0;
        const QVariant a = data(column, ROLE_SORT), b = other.data(column, ROLE_SORT);
        if (a.isValid() && b.isValid())
            return a.toLongLong() < b.toLongLong();
        return QTreeWidgetItem::operator<(other);
    }
};

// Values of RS_GROUTER_DATA_STATUS_* in libretroshare/src/grouter/groutertypes.h
const int NB_DATA_STATUS = 6;
QString dataStatusName(uint32_t status)
{
    switch (status) {
    case 1:  return QObject::tr("Waiting");
    case 2:  return QObject::tr("Sent");
    case 3:  return QObject::tr("Delivered");
    case 4:  return QObject::tr("Sending");
    case 5:  return QObject::tr("Done");
    default: return QObject::tr("Unknown");
    }
}

// Values of RS_GROUTER_TUNNEL_STATUS_*
QString tunnelStatusName(uint32_t status)
{
    switch (status) {
    case 0:  return QObject::tr("None");
    case 1:  return QObject::tr("Requested");
    case 2:  return QObject::tr("Ready");
    default: return QObject::tr("Unknown");
    }
}

QString durationString(qint64 seconds)
{
    seconds = std::max<qint64>(0, seconds);
    if (seconds < 60)    return QObject::tr("%1 s").arg(seconds);
    if (seconds < 3600)  return QObject::tr("%1 min").arg(seconds / 60);
    if (seconds < 86400) return QObject::tr("%1 h %2 min").arg(seconds / 3600).arg(seconds % 3600 / 60);
    return QObject::tr("%1 d %2 h").arg(seconds / 86400).arg(seconds % 86400 / 3600);
}

QString dateString(qint64 time)
{
    return QLocale().toString(QDateTime::fromSecsSinceEpoch(time), QLocale::ShortFormat);
}

} // namespace

GlobalRouterStatsWidget::GlobalRouterStatsWidget(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::GlobalRouterStatsWidget)
{
    ui->setupUi(this);

    // Initial sizes only, the user can move the splitters
    ui->splitter->setSizes(QList<int>() << 700 << 300);
    ui->chartSplitter->setSizes(QList<int>() << 1500 << 1000);

    ui->routeChart->setTitle(tr("Best routes: destinations per friend"), tr("No routes known yet"));
    ui->statusChart->setTitle(tr("Messages by status"), tr("No pending messages"));

    ui->messageList->sortByColumn(COL_WAITING, Qt::DescendingOrder);
    ui->messageList->header()->resizeSection(COL_DESTINATION, 170);
    ui->messageList->header()->resizeSection(COL_LAST_SENT, 130);
    ui->messageList->header()->resizeSection(COL_COPIES, 60);
    ui->messageList->header()->resizeSection(COL_FROM, 170);
    ui->keyList->header()->resizeSection(0, 200);
}

GlobalRouterStatsWidget::~GlobalRouterStatsWidget()
{
    delete ui;
}

void GlobalRouterStatsWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    refresh();
}

void GlobalRouterStatsWidget::refresh()
{
    if (!rsGRouter || !isVisible())
        return;

    Messages messages;
    rsGRouter->getRoutingCacheInfo(messages);
    updateMessages(messages);

    RsGRouter::GRouterRoutingMatrixInfo info;
    rsGRouter->getRoutingMatrixInfo(info);
    updateRoutes(info);
    updateOwnKeys(info);
}

void GlobalRouterStatsWidget::updateMessages(const Messages& messages)
{
    const qint64 now = time(nullptr);
    const RsPeerId ownId = rsPeers ? rsPeers->getOwnId() : RsPeerId();

    std::vector<int> perStatus(NB_DATA_STATUS, 0);
    double size = 0;
    qint64 oldest = now;

    // Update the existing items, to keep the selection and the scroll position
    std::map<QString, QTreeWidgetItem*> oldItems;
    for (int i = 0; i < ui->messageList->topLevelItemCount(); ++i) {
        QTreeWidgetItem *item = ui->messageList->topLevelItem(i);
        oldItems[item->text(COL_ID)] = item;
    }
    ui->messageList->setSortingEnabled(false);

    for (const auto& message : messages) {
        ++perStatus[message.data_status < (uint32_t)NB_DATA_STATUS ? message.data_status : 0];
        size += message.data_size;
        oldest = std::min(oldest, (qint64)message.routing_time);

        const QString id = QString::number(message.mid, 16).rightJustified(16, '0');

        QTreeWidgetItem *item;
        const auto old = oldItems.find(id);
        if (old != oldItems.end()) {
            item = old->second;
            oldItems.erase(old);
        } else {
            item = new SortItem();
            item->setText(COL_ID, id);
            item->setTextAlignment(COL_SIZE, Qt::AlignRight | Qt::AlignVCenter);
            item->setTextAlignment(COL_COPIES, Qt::AlignRight | Qt::AlignVCenter);
            ui->messageList->addTopLevelItem(item);
        }

        QStringList origins;
        for (const RsPeerId& origin : message.local_origin)
            origins << (origin == ownId ? tr("Me") : friendName(origin));

        item->setText(COL_DESTINATION, identityName(message.destination));
        item->setToolTip(COL_DESTINATION, QString::fromStdString(message.destination.toStdString()));
        item->setText(COL_STATUS, dataStatusName(message.data_status));
        item->setText(COL_TUNNEL, tunnelStatusName(message.tunnel_status));
        item->setText(COL_SIZE, sizeString(message.data_size));
        item->setData(COL_SIZE, ROLE_SORT, (qlonglong)message.data_size);
        item->setText(COL_WAITING, durationString(now - message.routing_time));
        item->setData(COL_WAITING, ROLE_SORT, (qlonglong)(now - message.routing_time));
        item->setToolTip(COL_WAITING, tr("Since %1").arg(dateString(message.routing_time)));

        const bool sent = message.last_sent_time > 0;
        item->setText(COL_LAST_SENT, sent ? tr("%1 ago").arg(durationString(now - message.last_sent_time)) : tr("Never"));
        item->setData(COL_LAST_SENT, ROLE_SORT, (qlonglong)message.last_sent_time);
        item->setToolTip(COL_LAST_SENT, sent ? dateString(message.last_sent_time) : QString());

        item->setText(COL_COPIES, QString::number(message.duplication_factor));
        item->setData(COL_COPIES, ROLE_SORT, (qlonglong)message.duplication_factor);
        item->setText(COL_FROM, origins.join(", "));
    }

    for (const auto& entry : oldItems)
        delete entry.second;
    ui->messageList->setSortingEnabled(true);

    ui->pendingValue->setText(QString::number(messages.size()));
    ui->pendingInfo->setText(sizeString(size));
    ui->oldestValue->setText(messages.empty() ? QString("-") : durationString(now - oldest));
    ui->oldestInfo->setText(messages.empty() ? QString() : tr("since %1").arg(dateString(oldest)));
    ui->tabWidget->setTabText(0, tr("Pending messages (%1)").arg(messages.size()));

    std::vector<RankedBarView::Bar> bars;
    for (uint32_t status : { 1u, 4u, 2u, 3u, 5u, 0u }) // in the order a message passes them
        if (!messages.empty() && (perStatus[status] > 0 || (status != 0 && status != 5)))
            bars.push_back(RankedBarView::Bar{ dataStatusName(status), (double)perStatus[status], QString::number(perStatus[status]) });
    ui->statusChart->setBars(bars);
}

void GlobalRouterStatsWidget::updateRoutes(const RsGRouter::GRouterRoutingMatrixInfo& info)
{
    ui->matrix->setMatrix(info);

    const int routed = ui->matrix->rowCount();
    std::vector<RankedBarView::Bar> bars;
    int routingFriends = 0;
    for (const RoutingMatrixView::Column& column : ui->matrix->columns()) {
        if (column.bestRouteCount == 0)
            break; // sorted
        ++routingFriends;
        bars.push_back(RankedBarView::Bar{ column.name, (double)column.bestRouteCount,
                                           QString("%1 (%2%)").arg(column.bestRouteCount).arg(qRound(100.0 * column.bestRouteCount / routed)) });
    }
    ui->routeChart->setBars(bars);

    ui->destinationsValue->setText(QString::number(info.per_friend_probabilities.size()));
    ui->destinationsInfo->setText(tr("%1 with a route").arg(routed));
    ui->friendsValue->setText(QString::number(routingFriends));
    ui->friendsInfo->setText(tr("of %1 friend nodes").arg(info.friend_ids.size()));
    ui->tabWidget->setTabText(1, tr("Routing matrix (%1)").arg(routed));
}

void GlobalRouterStatsWidget::updateOwnKeys(const RsGRouter::GRouterRoutingMatrixInfo& info)
{
    ui->keysValue->setText(QString::number(info.published_keys.size()));
    ui->tabWidget->setTabText(2, tr("Own keys (%1)").arg(info.published_keys.size()));

    std::map<QString, QTreeWidgetItem*> oldItems;
    for (int i = 0; i < ui->keyList->topLevelItemCount(); ++i) {
        QTreeWidgetItem *item = ui->keyList->topLevelItem(i);
        oldItems[item->data(0, ROLE_SORT + 1).toString()] = item;
    }

    for (const auto& entry : info.published_keys) {
        const QString hash = QString::fromStdString(entry.first.toStdString());

        QTreeWidgetItem *item;
        const auto old = oldItems.find(hash);
        if (old != oldItems.end()) {
            item = old->second;
            oldItems.erase(old);
        } else {
            item = new QTreeWidgetItem(ui->keyList);
            item->setData(0, ROLE_SORT + 1, hash);
        }

        item->setText(0, identityName(entry.second.authentication_key));
        item->setText(1, QString::fromUtf8(entry.second.description_string.c_str()));
        item->setText(2, "0x" + QString::number(entry.second.service_id, 16));
        item->setText(3, QString::fromStdString(entry.second.authentication_key.toStdString()));
    }

    for (const auto& entry : oldItems)
        delete entry.second;
}

void GlobalRouterStatsWidget::setTheme(QChart::ChartTheme theme)
{
    const ThemeColors colors = themeColors(theme);
    ui->routeChart->setColors(colors);
    ui->statusChart->setColors(colors);
    ui->matrix->setColors(colors);
}
