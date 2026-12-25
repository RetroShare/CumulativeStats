/*******************************************************************************
 * gui/statistics/CumulativeStatsWidget.cpp                                    *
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

#include "CumulativeStatsWidget.h"
#include "CumulativeStatsStore.h"
#include "TurtleStatsWidget.h"
#include "GlobalRouterStatsWidget.h"

#include <algorithm>
#include <vector>

#include <QComboBox>
#include <QDateTime>
#include <QLocale>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTabWidget>
#include <QTreeWidget>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QMessageBox>
#include <QSplitter>
#include <QStackedWidget>

// Qt Charts includes
#include <QBarSeries>
#include <QBarSet>
#include <QPieSeries>
#include <QPieSlice>
#include <QBarCategoryAxis>
#include <QValueAxis>

#include "retroshare/rsconfig.h"
#include "retroshare/rspeers.h"
#include "retroshare/rsservicecontrol.h"
#include "retroshare/rstypes.h"

#include "gui/settings/rsharesettings.h"

class SizeSortWidgetItem : public QTreeWidgetItem {
public:
    using QTreeWidgetItem::QTreeWidgetItem;

    // This tells the TreeWidget how to compare two items
    bool operator<(const QTreeWidgetItem &other) const override {
        int column = treeWidget()->sortColumn();
        
        // If it's a numeric column (1, 2, or 3), sort by raw data
        if (column >= 1 && column <= 3) {
            return data(column, Qt::UserRole).toLongLong() < other.data(column, Qt::UserRole).toLongLong();
        }
        
        // Otherwise, use default string sorting (e.g., for Name column 0)
        return QTreeWidgetItem::operator<(other);
    }
};

namespace {

const int MAX_CHART_ITEMS = 10; // the charts show the top 10 for readability, the tables show everything

// Sort by total traffic (bytes in + bytes out), descending
template<class KEY>
std::vector<std::pair<KEY, RsCumulativeTrafficStats>> sortedByTraffic(const std::map<KEY, RsCumulativeTrafficStats>& stats)
{
    typedef std::pair<KEY, RsCumulativeTrafficStats> Entry;
    std::vector<Entry> result(stats.begin(), stats.end());
    std::sort(result.begin(), result.end(), [](const Entry& a, const Entry& b) {
        return (a.second.bytesIn + a.second.bytesOut) > (b.second.bytesIn + b.second.bytesOut);
    });
    return result;
}

// QBarCategoryAxis drops duplicate categories, which would shift the bars
QString uniqueCategory(const QStringList& categories, const QString& name)
{
    QString unique = name;
    for (int i = 2; categories.contains(unique); ++i)
        unique = QString("%1 #%2").arg(name).arg(i);
    return unique;
}

enum Page { PAGE_FRIENDS = 0, PAGE_SERVICES = 1, PAGE_TURTLE = 2, PAGE_GLOBAL_ROUTER = 3 };
enum ChartViewMode { VIEW_DEFAULT = 0, VIEW_DOWN_UP_PIE = 1 };

} // namespace

CumulativeStatsWidget::CumulativeStatsWidget(CumulativeStatsStore *store, bool canMove, QWidget *parent)
    : RsAutoUpdatePage(5000, parent)  // 5 seconds to reduce CPU usage
    , mUseSessionStats(false)
    , mStore(store)
{
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    
    m_bProcessSettings = false;

    // Create the Page Selector (ComboBox)
    pageSelector = new QComboBox(this);
    pageSelector->addItem(tr("Friends Statistics"), 0);
    pageSelector->addItem(tr("Services Statistics"), 1);
    pageSelector->addItem(tr("Turtle Statistics"), 2);
    pageSelector->addItem(tr("Global Router Statistics"), 3);
    
    connect(pageSelector, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &CumulativeStatsWidget::handlePageSwitch);

    // Setup the Stacked Widget
    stackedWidget = new QStackedWidget(this);

    // --- Create Friends Page ---
    peerPage = new QWidget();
    QVBoxLayout *friendsLayout = new QVBoxLayout(peerPage);
    // ... add peerTree and charts to peerLayout ...
    stackedWidget->addWidget(peerPage);

    // --- Create Services Page ---
    servicePage = new QWidget();
    QVBoxLayout *servicesLayout = new QVBoxLayout(servicePage);
    // ... add serviceTree and charts to serviceLayout ...
    stackedWidget->addWidget(servicePage);

    // --- Create Turtle Page ---
    turtlePage = new TurtleStatsWidget(mStore);
    stackedWidget->addWidget(turtlePage);

    // --- Create Global Router Page ---
    globalRouterPage = new GlobalRouterStatsWidget();
    globalRouterPage->setTheme(QChart::ChartThemeLight); // default, see processSettings()
    stackedWidget->addWidget(globalRouterPage);
    
    // Charts container
    friendChartSplitter = new QSplitter(Qt::Horizontal);

    // --- Theme Selection UI ---
    QHBoxLayout *bottomLayout = new QHBoxLayout();
    
    themeComboBox = new QComboBox(this);
    themeComboBox->addItem(tr("Light"), QChart::ChartThemeLight);
    themeComboBox->addItem(tr("Blue Cerulean"), QChart::ChartThemeBlueCerulean);
    themeComboBox->addItem(tr("Dark"), QChart::ChartThemeDark);
    themeComboBox->addItem(tr("Brown Sand"), QChart::ChartThemeBrownSand);
    themeComboBox->addItem(tr("Blue NCS"), QChart::ChartThemeBlueNcs);
    themeComboBox->addItem(tr("High Contrast"), QChart::ChartThemeHighContrast);
    themeComboBox->addItem(tr("Blue Icy"), QChart::ChartThemeBlueIcy);
    themeComboBox->addItem(tr("Qt"), QChart::ChartThemeQt);
    
    // Chart view: bar chart and pie chart, or one pie chart each for downloads and uploads
    viewSelector = new QComboBox(this);
    viewSelector->addItem(tr("Default"), VIEW_DEFAULT);
    viewSelector->addItem(tr("Down/Up"), VIEW_DOWN_UP_PIE);

    connect(viewSelector, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &CumulativeStatsWidget::handleViewSwitch);

    // Window that shows this page
    locationSelector = new QComboBox(this);
    locationSelector->addItem(tr("Main window"));
    locationSelector->addItem(tr("Statistics window"));
    locationSelector->setToolTip(tr("Where to show this page. Changes apply after restarting RetroShare."));
    locationSelector->setVisible(canMove);

    connect(locationSelector, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &CumulativeStatsWidget::handleLocationSwitch);

    connect(themeComboBox, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &CumulativeStatsWidget::updateTheme);
            
    modeToggleButton = new QPushButton(this);
    modeToggleButton->setCheckable(true);
    updateModeButton();
    connect(modeToggleButton, &QPushButton::toggled, this, &CumulativeStatsWidget::toggleStatsMode);
    
    // Bar Chart for friends
    peerBarChartView = new QChartView(new QChart());
    peerBarChartView->setRenderHint(QPainter::Antialiasing);
    peerBarChartView->chart()->setTitle("Data Transfer per Friend");
    peerBarChartView->chart()->setAnimationOptions(QChart::NoAnimation);
    peerBarChartView->chart()->legend()->setVisible(true);
    peerBarChartView->chart()->legend()->setAlignment(Qt::AlignBottom);
    
    // Pie Chart for friends
    peerPieChartView = new QChartView(new QChart());
    peerPieChartView->setRenderHint(QPainter::Antialiasing);
    peerPieChartView->chart()->setTitle("Traffic Distribution");
    peerPieChartView->chart()->legend()->setVisible(true);
    peerPieChartView->chart()->legend()->setAlignment(Qt::AlignRight);

    // Second pie chart, only used by the Down/Up view
    peerUploadPieChartView = new QChartView(new QChart());
    peerUploadPieChartView->setRenderHint(QPainter::Antialiasing);
    peerUploadPieChartView->chart()->legend()->setVisible(true);
    peerUploadPieChartView->chart()->legend()->setAlignment(Qt::AlignRight);
    
    friendChartSplitter->addWidget(peerBarChartView);
    friendChartSplitter->addWidget(peerPieChartView);
    friendChartSplitter->addWidget(peerUploadPieChartView);
    friendChartSplitter->setStretchFactor(0, 3);
    friendChartSplitter->setStretchFactor(1, 2);
    friendChartSplitter->setStretchFactor(2, 2);
    
    // Table for friends
    peerTree = new QTreeWidget();
    peerTree->setHeaderLabels(QStringList() << tr("Friend") << tr("Bytes In") << tr("Bytes Out") << tr("Total"));
    peerTree->setSortingEnabled(true);
    peerTree->header()->setStretchLastSection(false);
    peerTree->header()->resizeSection(0, 200);
    
    friendsLayout->addWidget(friendChartSplitter, 3);
    friendsLayout->addWidget(peerTree, 1);

    // Charts container
    serviceChartSplitter = new QSplitter(Qt::Horizontal);
    
    // Bar Chart for services
    serviceBarChartView = new QChartView(new QChart());
    serviceBarChartView->setRenderHint(QPainter::Antialiasing);
    serviceBarChartView->chart()->setTitle("Data Transfer per Service");
    serviceBarChartView->chart()->setAnimationOptions(QChart::NoAnimation);
    serviceBarChartView->chart()->legend()->setVisible(true);
    serviceBarChartView->chart()->legend()->setAlignment(Qt::AlignBottom);
    
    // Pie Chart for services
    servicePieChartView = new QChartView(new QChart());
    servicePieChartView->setRenderHint(QPainter::Antialiasing);
    servicePieChartView->chart()->setTitle("Service Distribution");
    servicePieChartView->chart()->legend()->setVisible(true);
    servicePieChartView->chart()->legend()->setAlignment(Qt::AlignRight);

    // Second pie chart, only used by the Down/Up view
    serviceUploadPieChartView = new QChartView(new QChart());
    serviceUploadPieChartView->setRenderHint(QPainter::Antialiasing);
    serviceUploadPieChartView->chart()->legend()->setVisible(true);
    serviceUploadPieChartView->chart()->legend()->setAlignment(Qt::AlignRight);
    
    serviceChartSplitter->addWidget(serviceBarChartView);
    serviceChartSplitter->addWidget(servicePieChartView);
    serviceChartSplitter->addWidget(serviceUploadPieChartView);
    serviceChartSplitter->setStretchFactor(0, 3);
    serviceChartSplitter->setStretchFactor(1, 2);
    serviceChartSplitter->setStretchFactor(2, 2);
    
    // Table for services
    serviceTree = new QTreeWidget();
    serviceTree->setHeaderLabels(QStringList() << tr("Service") << tr("Bytes In") << tr("Bytes Out") << tr("Total"));
    serviceTree->setSortingEnabled(true);
    serviceTree->header()->setStretchLastSection(false);
    serviceTree->header()->resizeSection(0, 200);
    
    servicesLayout->addWidget(serviceChartSplitter, 3);
    servicesLayout->addWidget(serviceTree, 1);
    
    // Clear button
    clearButton = new QPushButton(tr("Clear All Statistics"));
    connect(clearButton, &QPushButton::clicked, this, &CumulativeStatsWidget::clearStatistics);
    
    bottomLayout->addWidget(new QLabel(tr("Chart Theme:")));
    bottomLayout->addWidget(themeComboBox);
    bottomLayout->addWidget(pageSelector); 
    bottomLayout->addWidget(viewSelector);
    bottomLayout->addWidget(locationSelector);
    bottomLayout->addStretch();
    sinceLabel = new QLabel(this);
    bottomLayout->addWidget(sinceLabel);
    bottomLayout->addWidget(modeToggleButton);
    bottomLayout->addWidget(clearButton);

    mainLayout->addWidget(stackedWidget); 
    mainLayout->addLayout(bottomLayout);
    setLayout(mainLayout);
    
    applyChartView();

    // load settings
    processSettings(true);
}

CumulativeStatsWidget::~CumulativeStatsWidget()
{
    // save settings
    processSettings(false);
}

void CumulativeStatsWidget::updateDisplay()
{
    updateSinceLabel();

    switch (stackedWidget->currentIndex()) {
    case PAGE_FRIENDS:  updatePeerStats(); break;
    case PAGE_SERVICES: updateServiceStats(); break;
    case PAGE_GLOBAL_ROUTER: globalRouterPage->refresh(); break;
    default: break; // the turtle page updates itself
    }
}

void CumulativeStatsWidget::updatePeerStats()
{
    const auto stats = sortedByTraffic(mStore->peerStats(mUseSessionStats));
    
    // Clear existing charts - remove series AND axes to prevent accumulation
    peerBarChartView->chart()->removeAllSeries();
    peerPieChartView->chart()->removeAllSeries();
    peerUploadPieChartView->chart()->removeAllSeries();
    
    // Remove old axes (critical fix for accumulation bug)
    for (QAbstractAxis *axis : peerBarChartView->chart()->axes()) {
        peerBarChartView->chart()->removeAxis(axis);
        delete axis;
    }
    
    // Prepare data
    QBarSet *bytesInSet = new QBarSet(tr("Bytes In"));
    QBarSet *bytesOutSet = new QBarSet(tr("Bytes Out"));
    QStringList categories;
    QPieSeries *pieSeries = new QPieSeries();
    PieEntries downloads, uploads;
    
    peerTree->clear();
    
    int count = 0;
    
    for (const auto& kv : stats) {
        QString fullName;
        RsPeerDetails details;
        if (rsPeers && rsPeers->getPeerDetails(kv.first, details)) {
            fullName = QString::fromUtf8(details.name.c_str());
            if (!details.location.empty())
                fullName += " (" + QString::fromUtf8(details.location.c_str()) + ")";
        } else {
            // no longer a friend
            fullName = QString::fromStdString(kv.first.toStdString());
        }
        
        uint64_t total = kv.second.bytesIn + kv.second.bytesOut;
        downloads.push_back(std::make_pair(fullName, kv.second.bytesIn));
        uploads.push_back(std::make_pair(fullName, kv.second.bytesOut));
        
        if (count < MAX_CHART_ITEMS) {
            QString name = fullName;
            if (name.length() > 20) name = name.left(17) + "...";
            name = uniqueCategory(categories, name);
            
            categories << name;
            
            // Bar chart data (convert to MB for better scale)
            double mbIn = kv.second.bytesIn / (1024.0 * 1024.0);
            double mbOut = kv.second.bytesOut / (1024.0 * 1024.0);
            *bytesInSet << mbIn;
            *bytesOutSet << mbOut;
            
            // Pie chart data (total)
            if (total > 0) {
                QPieSlice *slice = pieSeries->append(name, (double)total);
                slice->setLabelVisible(true);
                slice->setLabel(QString("%1: %2").arg(name).arg(formatSize(total)));
            }
        }
        
        // Tree widget
        SizeSortWidgetItem *item = new SizeSortWidgetItem();
        item->setText(0, fullName);
        item->setText(1, formatSize(kv.second.bytesIn));
        item->setData(1, Qt::UserRole, (qlonglong)kv.second.bytesIn);
        item->setText(2, formatSize(kv.second.bytesOut));
        item->setData(2, Qt::UserRole, (qlonglong)kv.second.bytesOut);
        item->setText(3, formatSize(total));
        item->setData(3, Qt::UserRole, (qlonglong)total);

        item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
        item->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
        item->setTextAlignment(3, Qt::AlignRight | Qt::AlignVCenter);
        peerTree->addTopLevelItem(item);
        
        count++;
    }
    
    if (!categories.isEmpty()) {
        // Configure Bar Chart
        QBarSeries *barSeries = new QBarSeries();
        barSeries->append(bytesInSet);
        barSeries->append(bytesOutSet);
        
        peerBarChartView->chart()->addSeries(barSeries);
        
        QBarCategoryAxis *axisX = new QBarCategoryAxis();
        axisX->append(categories);
        peerBarChartView->chart()->addAxis(axisX, Qt::AlignBottom);
        barSeries->attachAxis(axisX);
        
        QValueAxis *axisY = new QValueAxis();
        axisY->setTitleText("MB");
        axisY->setLabelFormat("%.1f");
        peerBarChartView->chart()->addAxis(axisY, Qt::AlignLeft);
        barSeries->attachAxis(axisY);
        
        // Configure Pie Chart
        if (viewSelector->currentIndex() == VIEW_DOWN_UP_PIE) {
            delete pieSeries;
            addPieSeries(peerPieChartView, downloads);
            addPieSeries(peerUploadPieChartView, uploads);
        } else {
            peerPieChartView->chart()->addSeries(pieSeries);
        }
    } else {
        delete bytesInSet;
        delete bytesOutSet;
        delete pieSeries;
    }
}

void CumulativeStatsWidget::updateServiceStats()
{
    const auto statsVector = sortedByTraffic(mStore->serviceStats(mUseSessionStats));

    // --- FIX: Calculate the sum for the top 10 items first ---
    uint64_t totalTrafficSum = 0;
    for (int i = 0; i < std::min((int)statsVector.size(), MAX_CHART_ITEMS); ++i) {
        totalTrafficSum += (statsVector[i].second.bytesIn + statsVector[i].second.bytesOut);
    }
    
    // Clear existing charts
    serviceBarChartView->chart()->removeAllSeries();
    servicePieChartView->chart()->removeAllSeries();
    serviceUploadPieChartView->chart()->removeAllSeries();
    
    // Remove old axes (critical fix for accumulation bug)
    for (QAbstractAxis *axis : serviceBarChartView->chart()->axes()) {
        serviceBarChartView->chart()->removeAxis(axis);
        delete axis;
    }
    
    // Prepare data
    QBarSet *bytesInSet = new QBarSet(tr("Bytes In"));
    QBarSet *bytesOutSet = new QBarSet(tr("Bytes Out"));
    QStringList categories;
    QPieSeries *pieSeries = new QPieSeries();
    PieEntries downloads, uploads;
    
    serviceTree->clear();
   
    // Service name mapping
    QMap<uint16_t, QString> serviceNames;
    serviceNames[0x0011] = "Discovery";
    serviceNames[0x0012] = "Chat";
    serviceNames[0x0013] = "Messages";
    serviceNames[0x0014] = "Turtle Router";
    serviceNames[0x0016] = "Heartbeat";
    serviceNames[0x0017] = "File Transfer";
    serviceNames[0x0018] = "Global Router";
    serviceNames[0x0019] = "File Database";
    serviceNames[0x0020] = "Service Info";
    serviceNames[0x0021] = "Bandwidth";
    serviceNames[0x0101] = "Banlist";
    serviceNames[0x0102] = "Status";
    serviceNames[0x0028] = "Tunnels";
    serviceNames[0x0211] = "Identity";
    serviceNames[0x0213] = "Wiki";
    serviceNames[0x0214] = "Wire";
    serviceNames[0x0215] = "Forums";
    serviceNames[0x0216] = "Boards";
    serviceNames[0x0217] = "Channels";
    serviceNames[0x0218] = "Circles";
    serviceNames[0x0219] = "Reputation";
    serviceNames[0x0230] = "Mails";
    serviceNames[0x1011] = "RTT";
    serviceNames[0x2003] = "FeedReader";
    serviceNames[0xa021] = "VOIP";
    serviceNames[0xb1c7] = "BlueChat";
    serviceNames[0xc4e5] = "RetroChess";
    serviceNames[0xc5e5] = "RetroGit";
    serviceNames[0xc6e5] = "RsWiki";
    serviceNames[0xc6e6] = "BugShare";
    
    // All others, e.g. of other plugins: use the name the service was registered with
    if (rsServiceControl) {
        RsPeerServiceInfo ownServices;
        rsServiceControl->getOwnServices(ownServices);
        
        for (auto& service : ownServices.mServiceList) {
            const uint16_t serviceId = service.second.serviceTypeUInt16();
            const QString serviceName = QString::fromUtf8(service.second.mServiceName.c_str());
            
            if (!serviceName.isEmpty() && !serviceNames.contains(serviceId))
                serviceNames[serviceId] = serviceName;
        }
    }
    
    int count = 0;
    for (const auto& kv : statsVector) {
        uint64_t currentIn = kv.second.bytesIn;
        uint64_t currentOut = kv.second.bytesOut;

        QString name = serviceNames.value(kv.first, QString("Service 0x%1").arg(kv.first, 4, 16, QChar('0')));
        uint64_t total = currentIn + currentOut;
        downloads.push_back(std::make_pair(name, currentIn));
        uploads.push_back(std::make_pair(name, currentOut));
        
        if (count < MAX_CHART_ITEMS) {
            categories << uniqueCategory(categories, name);
        
            // Bar chart data (MB)
            double mbIn = kv.second.bytesIn / (1024.0 * 1024.0);
            double mbOut = kv.second.bytesOut / (1024.0 * 1024.0);
            *bytesInSet << mbIn;
            *bytesOutSet << mbOut;
        
            // Pie chart data
            if (total > 0) {
                QPieSlice *slice = pieSeries->append(name, (double)total);
            
                // Calculate percentage to decide label visibility
                double percentage = (totalTrafficSum > 0) ? ((double)total / totalTrafficSum) : 0;
        
                if (percentage < 0.03) { // If less than 3%, hide label to reduce clutter
                    slice->setLabelVisible(false);
                } else {
                    slice->setLabelVisible(true);
                    slice->setLabelPosition(QPieSlice::LabelOutside);
                }
        
                // Customize the label arm (the line pointing to the slice)
                // A value of 0.5 means the arm length is 50% of the pie radius
                //slice->setLabelArmLengthFactor(0.25); 
            
                slice->setLabel(QString("%1: %2").arg(name).arg(formatSize(total)));
            }
        }
        
        // Tree widget
        SizeSortWidgetItem *item = new SizeSortWidgetItem();
        item->setText(0, name);
        item->setText(1, formatSize(currentIn));
        item->setData(1, Qt::UserRole, (qlonglong)kv.second.bytesIn);
        item->setText(2, formatSize(currentOut));
        item->setData(2, Qt::UserRole, (qlonglong)kv.second.bytesOut);
        item->setText(3, formatSize(total));
        item->setData(3, Qt::UserRole, (qlonglong)total);
    
        item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
        item->setTextAlignment(2, Qt::AlignRight | Qt::AlignVCenter);
        item->setTextAlignment(3, Qt::AlignRight | Qt::AlignVCenter);
        serviceTree->addTopLevelItem(item);
    
        count++;
    }
    
    if (!categories.isEmpty()) {
        // Configure Bar Chart
        QBarSeries *barSeries = new QBarSeries();
        barSeries->append(bytesInSet);
        barSeries->append(bytesOutSet);
        
        serviceBarChartView->chart()->addSeries(barSeries);
        
        QBarCategoryAxis *axisX = new QBarCategoryAxis();
        axisX->append(categories);
        serviceBarChartView->chart()->addAxis(axisX, Qt::AlignBottom);
        barSeries->attachAxis(axisX);
        
        QValueAxis *axisY = new QValueAxis();
        axisY->setTitleText("MB");
        axisY->setLabelFormat("%.1f");
        serviceBarChartView->chart()->addAxis(axisY, Qt::AlignLeft);
        barSeries->attachAxis(axisY);
        
        // Configure Pie Chart
        if (viewSelector->currentIndex() == VIEW_DOWN_UP_PIE) {
            delete pieSeries;
            addPieSeries(servicePieChartView, downloads);
            addPieSeries(serviceUploadPieChartView, uploads);
        } else {
            servicePieChartView->chart()->addSeries(pieSeries);
        }
    } else {
        delete bytesInSet;
        delete bytesOutSet;
        delete pieSeries;
    }
}

// Shows the largest entries, independent of the order in the bar chart
void CumulativeStatsWidget::addPieSeries(QChartView *chartView, PieEntries entries)
{
    std::sort(entries.begin(), entries.end(), [](const PieEntries::value_type& a, const PieEntries::value_type& b) {
        return a.second > b.second;
    });
    if (entries.size() > (size_t)MAX_CHART_ITEMS)
        entries.resize(MAX_CHART_ITEMS);

    uint64_t sum = 0;
    for (const auto& entry : entries)
        sum += entry.second;

    QPieSeries *series = new QPieSeries();
    for (const auto& entry : entries) {
        if (entry.second == 0)
            break;

        QString name = entry.first;
        if (name.length() > 20) name = name.left(17) + "...";

        QPieSlice *slice = series->append(QString("%1: %2").arg(name).arg(formatSize(entry.second)), (double)entry.second);
        // Hide the labels of slices below 3% to reduce clutter, they are still in the legend
        slice->setLabelVisible((double)entry.second / sum >= 0.03);
    }
    chartView->chart()->addSeries(series);
}

QString CumulativeStatsWidget::formatSize(uint64_t bytes)
{
    const char *sizes[] = { "B", "KB", "MB", "GB", "TB" };
    int i = 0;
    double dblByte = bytes;
    while (dblByte >= 1024 && i < 4) {
        dblByte /= 1024;
        i++;
    }
    return QString::number(dblByte, 'f', 2) + " " + sizes[i];
}

void CumulativeStatsWidget::clearStatistics()
{
    QMessageBox::StandardButton reply = QMessageBox::question(
        this,
        tr("Clear Statistics"),
        tr("Are you sure you want to clear all cumulative traffic statistics? This cannot be undone."),
        QMessageBox::Yes | QMessageBox::No
    );
    
    if (reply == QMessageBox::Yes) {
        mStore->clear();
        updateDisplay();
        turtlePage->refresh();
    }
}

void CumulativeStatsWidget::updateTheme(int index)
{
    // Retrieve the theme enum from the item's user data
    QChart::ChartTheme theme = static_cast<QChart::ChartTheme>(
        themeComboBox->itemData(index).toInt()
    );

    // Apply to Peer Charts
    peerBarChartView->chart()->setTheme(theme);
    peerPieChartView->chart()->setTheme(theme);
    peerUploadPieChartView->chart()->setTheme(theme);

    // Apply to Service Charts
    serviceBarChartView->chart()->setTheme(theme);
    servicePieChartView->chart()->setTheme(theme);
    serviceUploadPieChartView->chart()->setTheme(theme);

    turtlePage->setTheme(theme);
    globalRouterPage->setTheme(theme);

    // save immediately, so that the choice is not lost if RetroShare isn't closed properly
    if (!m_bProcessSettings)
        processSettings(false);
}

void CumulativeStatsWidget::toggleStatsMode(bool checked)
{
    mUseSessionStats = checked;
    updateModeButton();
    turtlePage->setSessionOnly(checked);
    updateDisplay(); // Refresh immediately
}

void CumulativeStatsWidget::updateModeButton()
{
    if (mUseSessionStats) {
        modeToggleButton->setToolTip(tr("Click to view Lifetime Stats"));
        modeToggleButton->setText(tr("Showing: Session Stats"));
    } else {
        modeToggleButton->setToolTip(tr("Click to view Session Stats"));
        modeToggleButton->setText(tr("Showing: Lifetime Stats"));
    }
}

// Tells how old the lifetime statistics are
void CumulativeStatsWidget::updateSinceLabel()
{
    sinceLabel->setVisible(!mUseSessionStats && stackedWidget->currentIndex() != PAGE_GLOBAL_ROUTER);

    const QDateTime start = QDateTime::fromSecsSinceEpoch(mStore->lifetimeStart());
    const qint64 days = start.date().daysTo(QDate::currentDate());

    QString age;
    if (days <= 0)
        age = tr("today");
    else if (days == 1)
        age = tr("1 day");
    else
        age = tr("%1 days").arg(days);

    sinceLabel->setText(tr("Since %1 (%2)").arg(QLocale().toString(start.date(), QLocale::ShortFormat), age));
    sinceLabel->setToolTip(tr("Lifetime statistics are collected since %1.\nThis is the last time they were cleared, or the first use of the plugin.")
                           .arg(QLocale().toString(start, QLocale::ShortFormat)));
}

void CumulativeStatsWidget::handlePageSwitch(int index)
{
    stackedWidget->setCurrentIndex(index);
    updateControls();

    // Not while hidden, showEvent() refreshes the page. Drawing the charts already while the
    // settings are loaded would leave a second set of axes behind: axes replaced before the
    // main event loop runs are never deleted by Qt.
    if (isVisible())
        updateDisplay();

    if (!m_bProcessSettings)
        processSettings(false);
}

void CumulativeStatsWidget::handleViewSwitch(int /*index*/)
{
    applyChartView();

    // see handlePageSwitch()
    if (isVisible())
        updateDisplay();

    if (!m_bProcessSettings)
        processSettings(false);
}

// The router pages have their own charts, without the Default and Down/Up views.
// The global router page only shows its current state: no lifetime statistics and nothing to clear.
void CumulativeStatsWidget::updateControls()
{
    const int page = stackedWidget->currentIndex();

    viewSelector->setVisible(page == PAGE_FRIENDS || page == PAGE_SERVICES);
    modeToggleButton->setVisible(page != PAGE_GLOBAL_ROUTER);
    clearButton->setVisible(page != PAGE_GLOBAL_ROUTER);
    updateSinceLabel();
}

void CumulativeStatsWidget::handleLocationSwitch(int index)
{
    if (m_bProcessSettings)
        return;

    processSettings(false);

    QMessageBox::information(this, tr("Cumulative Statistics"),
        index == 1 ? tr("This page will be shown in the Statistics window after you restart RetroShare.")
                   : tr("This page will be shown in the main window after you restart RetroShare."));
}
}

void CumulativeStatsWidget::applyChartView()
{
    const bool downUp = viewSelector->currentIndex() == VIEW_DOWN_UP_PIE;

    peerBarChartView->setVisible(!downUp);
    peerPieChartView->chart()->setTitle(downUp ? tr("Downloads per Friend") : QString("Traffic Distribution"));
    peerUploadPieChartView->chart()->setTitle(tr("Uploads per Friend"));
    peerUploadPieChartView->setVisible(downUp);

    serviceBarChartView->setVisible(!downUp);
    servicePieChartView->chart()->setTitle(downUp ? tr("Downloads per Service") : QString("Service Distribution"));
    serviceUploadPieChartView->chart()->setTitle(tr("Uploads per Service"));
    serviceUploadPieChartView->setVisible(downUp);

    // The splitters scale these to their width: 3:2 for bar and pie chart, 1:1 for the two pie charts
    const QList<int> sizes = downUp ? QList<int>{0, 1000, 1000} : QList<int>{1500, 1000, 0};
    friendChartSplitter->setSizes(sizes);
    serviceChartSplitter->setSizes(sizes);
}

void CumulativeStatsWidget::processSettings(bool bLoad)
{
    m_bProcessSettings = true;

    if (bLoad) {
        // load settings
        // Default to 0 (Light theme, Friends page, default view) if no setting exists
        int themeIndex = Settings->valueFromGroup("CumulativeStats", "ChartThemeIndex", 0).toInt();
        int pageIndex = Settings->valueFromGroup("CumulativeStats", "PageIndex", 0).toInt();
        int viewIndex = Settings->valueFromGroup("CumulativeStats", "ViewIndex", 0).toInt();

        if (themeIndex >= 0 && themeIndex < themeComboBox->count())
            themeComboBox->setCurrentIndex(themeIndex);
        if (pageIndex >= 0 && pageIndex < pageSelector->count())
            pageSelector->setCurrentIndex(pageIndex);
        if (viewIndex >= 0 && viewIndex < viewSelector->count())
            viewSelector->setCurrentIndex(viewIndex);
        locationSelector->setCurrentIndex(Settings->valueFromGroup("CumulativeStats", "ShowInStatisticsWindow", false).toBool() ? 1 : 0);
    } else {
        // save settings
        Settings->setValueToGroup("CumulativeStats", "ChartThemeIndex", themeComboBox->currentIndex());
        Settings->setValueToGroup("CumulativeStats", "PageIndex", pageSelector->currentIndex());
        Settings->setValueToGroup("CumulativeStats", "ViewIndex", viewSelector->currentIndex());
        Settings->setValueToGroup("CumulativeStats", "ShowInStatisticsWindow", locationSelector->currentIndex() == 1);
    }

    m_bProcessSettings = false;
}
