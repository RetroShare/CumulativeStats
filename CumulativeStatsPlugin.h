#pragma once

#include <retroshare/rsplugin.h>
#include <QIcon>

class CumulativeStatsWidget;

class CumulativeStatsPlugin : public RsPlugin
{
public:
    void getPluginVersion(int&, int&, int&, int&) const override;
    void setPlugInHandler(RsPluginHandler*) override {}
    void setInterfaces(RsPlugInInterfaces&) override {}
    std::string getShortPluginDescription() const override { return "Cumulative traffic statistics"; }
    std::string getPluginName() const override { return "CumulativeStats"; }
    MainPage *qt_page() const override;
    QIcon *qt_icon() const override;
private:
    mutable CumulativeStatsWidget *mPage = nullptr;
    mutable QIcon *mIcon = nullptr;
};
