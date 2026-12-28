/*******************************************************************************
 * TurtleStatsWidget.h                                                         *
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
#include <QElapsedTimer>
#include <QWidget>
#include <deque>

#include <retroshare/rsturtle.h>

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
QT_CHARTS_USE_NAMESPACE
#endif

QT_BEGIN_NAMESPACE
class QTimer;
QT_END_NAMESPACE

#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
QT_CHARTS_BEGIN_NAMESPACE
#endif
class QBarSet;
class QLineSeries;
class QValueAxis;
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
QT_CHARTS_END_NAMESPACE
#endif

class CumulativeStatsStore;

namespace Ui {
class TurtleStatsWidget;
}

/// Live statistics of the turtle router: traffic, forwarding probability and requests per friend
class TurtleStatsWidget : public QWidget
{
    Q_OBJECT
public:
    explicit TurtleStatsWidget(CumulativeStatsStore *store, QWidget *parent = nullptr);
    ~TurtleStatsWidget();

    void setTheme(QChart::ChartTheme theme);

    /// Sizes of this session, or including past sessions
    void setSessionOnly(bool sessionOnly);

    void refresh();

protected:
    void showEvent(QShowEvent *event) override;

private slots:
    void sample();
    void updateRequests();

private:
    void updateTraffic();
    void updateColors();

    static const int SAMPLE_PERIOD_MS = 2000;
    static const int HISTORY_SAMPLES = 5 * 60 * 1000 / SAMPLE_PERIOD_MS; // 5 minutes

    Ui::TurtleStatsWidget *ui;
    CumulativeStatsStore *mStore; // owned by the plugin
    bool mSessionOnly;
    QTimer *mTimer;

    // Collected all the time, so that the chart is already filled when the page is opened
    std::deque<TurtleTrafficStatisticsInfo> mHistory; // newest last

    QElapsedTimer mSinceLastSample;

    QLineSeries *mDownloadSeries;
    QLineSeries *mUploadSeries;
    QLineSeries *mForwardedSeries;
    QLineSeries *mRequestSeries;
    QValueAxis *mTimeAxis;
    QValueAxis *mRateAxis;

    QBarSet *mProbabilitySet;
};
