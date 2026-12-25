#pragma once

#include <retroshare/rsplugin.h>
#include <QIcon>
#include <QPointer>

// Not available in older RetroShare versions, the page is always in the main window then
#if __has_include("retroshare-gui/RsStatisticsPagePlugin.h")
#include "retroshare-gui/RsStatisticsPagePlugin.h"
#define CUMULATIVESTATS_HAS_STATISTICS_PAGE
#endif

#include "CumulativeStatsWidget.h"

class CumulativeStatsStore;

class CumulativeStatsPlugin : public RsPlugin
#ifdef CUMULATIVESTATS_HAS_STATISTICS_PAGE
        , public RsStatisticsPagePlugin
#endif
{
public:
    void getPluginVersion(int&, int&, int&, int&) const override;
    void setPlugInHandler(RsPluginHandler*) override {}
    void setInterfaces(RsPlugInInterfaces&) override {}
    std::string getShortPluginDescription() const override { return "Cumulative traffic statistics"; }
    std::string getPluginName() const override { return "C-Stats"; }
    std::string configurationFileName() const override { return "cumulativestats.cfg"; }
    p3Config *p3_config() const override;
    MainPage *qt_page() const override;
#ifdef CUMULATIVESTATS_HAS_STATISTICS_PAGE
    MainPage *qt_statistics_page() const override;
#endif
    QIcon *qt_icon() const override;
private:
    CumulativeStatsStore *store() const;
    CumulativeStatsWidget *page() const;
    bool showInStatisticsWindow() const;
    void startSampling() const;

    // Not deleted: RetroShare saves the configuration after the GUI is gone
    mutable CumulativeStatsStore *mStore = nullptr;
    mutable QPointer<CumulativeStatsWidget> mPage; // deleted by the window that shows it
    mutable QTimer *mSampleTimer = nullptr;
    mutable QIcon *mIcon = nullptr;
};
