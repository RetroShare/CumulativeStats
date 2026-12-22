#pragma once

#include <retroshare/rsplugin.h>
#include <QIcon>

class CumulativeStatsWidget;
class CumulativeStatsStore;

class CumulativeStatsPlugin : public RsPlugin
{
public:
    void getPluginVersion(int&, int&, int&, int&) const override;
    void setPlugInHandler(RsPluginHandler*) override {}
    void setInterfaces(RsPlugInInterfaces&) override {}
    std::string getShortPluginDescription() const override { return "Cumulative traffic statistics"; }
    std::string getPluginName() const override { return "CumulativeStats"; }
    std::string configurationFileName() const override { return "cumulativestats.cfg"; }
    p3Config *p3_config() const override;
    MainPage *qt_page() const override;
    QIcon *qt_icon() const override;
private:
    CumulativeStatsStore *store() const;

    // Not deleted: RetroShare saves the configuration after the GUI is gone
    mutable CumulativeStatsStore *mStore = nullptr;
    mutable CumulativeStatsWidget *mPage = nullptr;
    mutable QIcon *mIcon = nullptr;
};
