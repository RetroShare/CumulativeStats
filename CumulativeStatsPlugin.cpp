#include "CumulativeStatsPlugin.h"
#include "CumulativeStatsWidget.h"
#include "CumulativeStatsStore.h"
#include <cstdlib>

extern "C" {
#ifdef WIN32
__declspec(dllexport)
#endif
RsPlugin *RETROSHARE_PLUGIN_provide() { return new CumulativeStatsPlugin; }
#ifdef WIN32
__declspec(dllexport)
#endif
uint32_t RETROSHARE_PLUGIN_revision = 0;
#ifdef WIN32
__declspec(dllexport)
#endif
uint32_t RETROSHARE_PLUGIN_api = RS_PLUGIN_API_VERSION;
}

void CumulativeStatsPlugin::getPluginVersion(int &major, int &minor, int &build, int &revision) const
{
    major = RS_MAJOR_VERSION; minor = RS_MINOR_VERSION; build = RS_MINI_VERSION;
    revision = abs(atoi(RS_EXTRA_VERSION));
}

CumulativeStatsStore *CumulativeStatsPlugin::store() const
{
    if (!mStore) mStore = new CumulativeStatsStore;
    return mStore;
}

p3Config *CumulativeStatsPlugin::p3_config() const
{
    return store();
}

MainPage *CumulativeStatsPlugin::qt_page() const
{
    if (!mPage) mPage = new CumulativeStatsWidget(store());
    return mPage;
}

QIcon *CumulativeStatsPlugin::qt_icon() const
{
    if (!mIcon) {
        Q_INIT_RESOURCE(CumulativeStats_images);
        mIcon = new QIcon(QStringLiteral(":/CumulativeStats/icons/stats.svg"));
    }
    return mIcon;
}
