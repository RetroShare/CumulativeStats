/*******************************************************************************
 * TurtleStatsWidget.cpp                                                       *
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

#include "TurtleStatsWidget.h"
#include "ui_TurtleStatsWidget.h"
#include "CumulativeStatsStore.h"

#include <QBarCategoryAxis>
#include <QBarSeries>
#include <QBarSet>
#include <QLegend>
#include <QLineSeries>
#include <QPen>
#include <QTimer>
#include <QToolTip>
#include <QValueAxis>

#include <algorithm>
#include <map>
#include <vector>

#include <retroshare/rspeers.h>

namespace {

const int NB_PROBABILITIES = 7; // as provided by the turtle router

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

QString rateString(double bytesPerSecond)
{
    return sizeString(bytesPerSecond) + "/s";
}

QString friendName(const RsPeerId& id)
{
    RsPeerDetails details;
    if (!rsPeers || !rsPeers->getPeerDetails(id, details))
        return QString::fromStdString(id.toStdString());

    // With the location, because a friend can have several nodes
    QString name = QString::fromUtf8(details.name.c_str());
    if (!details.location.empty())
        name += " (" + QString::fromUtf8(details.location.c_str()) + ")";
    return name;
}

template<class REQUEST>
std::vector<TurtleHeatmap::Row> requestsPerFriend(const std::vector<REQUEST>& requests)
{
    std::map<RsPeerId, TurtleHeatmap::Row> rows;

    for (const REQUEST& request : requests) {
        if (request.age > (uint32_t)TurtleHeatmap::MAX_AGE)
            continue;

        TurtleHeatmap::Row& row = rows[request.source_peer_id];
        if (row.byAge.empty()) {
            row.name = friendName(request.source_peer_id);
            row.byAge.resize(TurtleHeatmap::MAX_AGE + 1, 0);
            row.byDepth.resize(TurtleHeatmap::MAX_DEPTH + 1, 0);
        }

        ++row.total;
        ++row.byAge[request.age];
        if (request.depth <= (uint32_t)TurtleHeatmap::MAX_DEPTH)
            ++row.byDepth[request.depth];
    }

    std::vector<TurtleHeatmap::Row> result;
    for (const auto& entry : rows)
        result.push_back(entry.second);

    // Most active friends first
    std::stable_sort(result.begin(), result.end(), [](const TurtleHeatmap::Row& a, const TurtleHeatmap::Row& b) {
        return a.total > b.total;
    });
    return result;
}

} // namespace

TurtleStatsWidget::TurtleStatsWidget(CumulativeStatsStore *store, QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::TurtleStatsWidget)
    , mStore(store)
    , mSessionOnly(false)
{
    ui->setupUi(this);

    // Initial sizes only, the user can move the splitters
    ui->splitter->setSizes(QList<int>() << 1000 << 1000);
    ui->chartSplitter->setSizes(QList<int>() << 1500 << 1000);

    // --- Traffic of the last minutes ---
    QChart *traffic = ui->trafficChart->chart();
    traffic->setTitle(tr("Turtle traffic in KB/s, last 5 minutes"));
    traffic->legend()->setAlignment(Qt::AlignBottom);

    mTimeAxis = new QValueAxis(this);
    mTimeAxis->setRange(-5, 0);
    mTimeAxis->setTickCount(6);
    mTimeAxis->setTitleText(tr("Minutes"));
    mTimeAxis->setLabelFormat("%d");
    traffic->addAxis(mTimeAxis, Qt::AlignBottom);

    mRateAxis = new QValueAxis(this);
    mRateAxis->setRange(0, 1);
    mRateAxis->setLabelFormat("%.1f");
    mRateAxis->setTickCount(4);
    traffic->addAxis(mRateAxis, Qt::AlignLeft);

    auto addSeries = [&](const QString& name) {
        QLineSeries *series = new QLineSeries();
        series->setName(name);
        traffic->addSeries(series);
        series->attachAxis(mTimeAxis);
        series->attachAxis(mRateAxis);

        connect(series, &QLineSeries::hovered, this, [this, series](const QPointF& point, bool state) {
            if (state)
                QToolTip::showText(QCursor::pos(), series->name() + ": " + rateString(point.y() * 1024), ui->trafficChart);
            else
                QToolTip::hideText();
        });
        return series;
    };
    mDownloadSeries = addSeries(tr("Data in"));
    mUploadSeries = addSeries(tr("Data out"));
    mForwardedSeries = addSeries(tr("Forwarded"));
    mRequestSeries = addSeries(tr("Requests"));

    // --- Forwarding probability ---
    QChart *probability = ui->probabilityChart->chart();
    probability->setTitle(tr("Chance to forward a tunnel request"));
    probability->legend()->setVisible(false);

    mProbabilitySet = new QBarSet(tr("Probability"));
    QStringList hops;
    for (int i = 0; i < NB_PROBABILITIES; ++i) {
        *mProbabilitySet << 0;
        hops << QString::number(i);
    }

    QBarSeries *probabilitySeries = new QBarSeries();
    probabilitySeries->append(mProbabilitySet);
    probabilitySeries->setLabelsVisible(true);
    probabilitySeries->setLabelsFormat("@value%");
    probabilitySeries->setLabelsPosition(QAbstractBarSeries::LabelsOutsideEnd);
    probability->addSeries(probabilitySeries);

    QBarCategoryAxis *hopAxis = new QBarCategoryAxis(this);
    hopAxis->append(hops);
    hopAxis->setTitleText(tr("Hops"));
    probability->addAxis(hopAxis, Qt::AlignBottom);
    probabilitySeries->attachAxis(hopAxis);

    QValueAxis *percentAxis = new QValueAxis(this);
    percentAxis->setRange(0, 125); // room for the label of a 100% bar
    percentAxis->setVisible(false); // the bars have labels
    probability->addAxis(percentAxis, Qt::AlignLeft);
    probabilitySeries->attachAxis(percentAxis);

    updateColors();

    connect(ui->requestTypeSelector, SIGNAL(currentIndexChanged(int)), this, SLOT(updateRequests()));

    mTimer = new QTimer(this);
    connect(mTimer, &QTimer::timeout, this, &TurtleStatsWidget::sample);
    mTimer->start(SAMPLE_PERIOD_MS);
}

TurtleStatsWidget::~TurtleStatsWidget()
{
    delete ui;
}

void TurtleStatsWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    refresh();
}

void TurtleStatsWidget::setSessionOnly(bool sessionOnly)
{
    mSessionOnly = sessionOnly;
    refresh();
}

void TurtleStatsWidget::refresh()
{
    if (!isVisible())
        return;

    updateTraffic();
    updateRequests();
}

void TurtleStatsWidget::sample()
{
    if (!rsTurtle)
        return;

    TurtleTrafficStatisticsInfo info;
    rsTurtle->getTrafficStatistics(info);

    // The turtle router only provides speeds, so add up speed * time. The speeds are smoothed, but
    // without losing bytes, so the totals are right and only lag behind by some seconds.
    // The limit avoids counting the time the computer was suspended.
    const double seconds = mSinceLastSample.isValid() ? std::min(mSinceLastSample.elapsed() / 1000.0, 30.0)
                                                      : SAMPLE_PERIOD_MS / 1000.0;
    mSinceLastSample.start();

    TurtleTotals traffic;
    traffic.dataIn      = info.data_dn_Bps * seconds;
    traffic.dataOut     = info.data_up_Bps * seconds;
    traffic.forwarded   = info.unknown_updn_Bps * seconds;
    traffic.requestsIn  = info.tr_dn_Bps * seconds;
    traffic.requestsOut = info.tr_up_Bps * seconds;
    mStore->addTurtleTraffic(traffic);

    mHistory.push_back(info);
    while (mHistory.size() > (size_t)HISTORY_SAMPLES + 1)
        mHistory.pop_front();

    refresh();
}

void TurtleStatsWidget::updateTraffic()
{
    const TurtleTotals totals = mStore->turtleTotals(mSessionOnly);
    ui->downloadValue->setText(sizeString(totals.dataIn));
    ui->uploadValue->setText(sizeString(totals.dataOut));
    ui->forwardedValue->setText(sizeString(totals.forwarded));
    ui->requestsInValue->setText(sizeString(totals.requestsIn));
    ui->requestsOutValue->setText(sizeString(totals.requestsOut));

    if (mHistory.empty())
        return;

    const TurtleTrafficStatisticsInfo& now = mHistory.back();
    ui->downloadSpeed->setText(rateString(now.data_dn_Bps));
    ui->uploadSpeed->setText(rateString(now.data_up_Bps));
    ui->forwardedSpeed->setText(rateString(now.unknown_updn_Bps));
    ui->requestsInSpeed->setText(rateString(now.tr_dn_Bps));
    ui->requestsOutSpeed->setText(rateString(now.tr_up_Bps));

    QVector<QPointF> download, upload, forwarded, requests;
    double maximum = 0;

    for (size_t i = 0; i < mHistory.size(); ++i) {
        const TurtleTrafficStatisticsInfo& info = mHistory[i];
        const double minutes = -(double)(mHistory.size() - 1 - i) * SAMPLE_PERIOD_MS / 60000.0;
        const double values[4] = { info.data_dn_Bps / 1024.0, info.data_up_Bps / 1024.0,
                                   info.unknown_updn_Bps / 1024.0, (info.tr_dn_Bps + info.tr_up_Bps) / 1024.0 };

        download << QPointF(minutes, values[0]);
        upload << QPointF(minutes, values[1]);
        forwarded << QPointF(minutes, values[2]);
        requests << QPointF(minutes, values[3]);
        maximum = std::max(maximum, *std::max_element(values, values + 4));
    }

    mDownloadSeries->replace(download);
    mUploadSeries->replace(upload);
    mForwardedSeries->replace(forwarded);
    mRequestSeries->replace(requests);

    mRateAxis->setRange(0, std::max(1.0, maximum * 1.05));
    mRateAxis->setTickCount(4); // applyNiceNumbers() changes it
    mRateAxis->applyNiceNumbers();

    for (int i = 0; i < NB_PROBABILITIES; ++i) {
        const double p = i < (int)now.forward_probabilities.size() ? now.forward_probabilities[i] : 0;
        mProbabilitySet->replace(i, qRound(100 * p));
    }
}

void TurtleStatsWidget::updateRequests()
{
    if (!rsTurtle || !isVisible())
        return;

    std::vector<std::vector<std::string>> hashes, tunnels;
    std::vector<TurtleSearchRequestDisplayInfo> searchRequests;
    std::vector<TurtleTunnelRequestDisplayInfo> tunnelRequests;
    rsTurtle->getInfo(hashes, tunnels, searchRequests, tunnelRequests);

    const std::vector<TurtleHeatmap::Row> rows = ui->requestTypeSelector->currentIndex() == 1
            ? requestsPerFriend(searchRequests) : requestsPerFriend(tunnelRequests);

    int total = 0;
    for (const TurtleHeatmap::Row& row : rows)
        total += row.total;

    ui->requestSummary->setText(tr("%1 requests from %2 friends in the last minute").arg(total).arg(rows.size()));
    ui->heatmap->setRows(rows);
}

void TurtleStatsWidget::setTheme(QChart::ChartTheme theme)
{
    ui->trafficChart->chart()->setTheme(theme);
    ui->probabilityChart->chart()->setTheme(theme);
    updateColors();
}

void TurtleStatsWidget::updateColors()
{
    // Some themes use thick lines, too heavy for four series
    for (QLineSeries *series : { mDownloadSeries, mUploadSeries, mForwardedSeries, mRequestSeries }) {
        QPen pen = series->pen();
        pen.setWidthF(2);
        series->setPen(pen);
    }

    // The labels are drawn above the bars, so they need the text color of the theme
    const QColor text = ui->probabilityChart->chart()->titleBrush().color();
    mProbabilitySet->setLabelColor(text);

    ui->heatmap->setColors(ui->probabilityChart->surfaceColor(), text, mProbabilitySet->color());
}
