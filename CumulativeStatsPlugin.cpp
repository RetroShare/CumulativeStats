#include "CumulativeStatsPlugin.h"
#include "CumulativeStatsWidget.h"
#include "CumulativeStatsStore.h"
#include "cumulativestats_version.h" // generated from cumulativestats_version.h.in
#include "gui/settings/rsharesettings.h"
#include <QCoreApplication>
#include <QTimer>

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

// Own version of the plugin, not the version of RetroShare. The revision is the git commit.
void CumulativeStatsPlugin::getPluginVersion(int &major, int &minor, int &build, int &revision) const
{
    major = CUMULATIVESTATS_VERSION_MAJOR;
    minor = CUMULATIVESTATS_VERSION_MINOR;
    build = CUMULATIVESTATS_VERSION_BUILD;
    revision = CUMULATIVESTATS_GIT_REV_NUM;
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

CumulativeStatsWidget *CumulativeStatsPlugin::page() const
{
#ifdef CUMULATIVESTATS_HAS_STATISTICS_PAGE
    const bool canMove = true;
#else
    const bool canMove = false;
#endif
    if (!mPage) mPage = new CumulativeStatsWidget(store(), canMove);
    return mPage;
}

bool CumulativeStatsPlugin::showInStatisticsWindow() const
{
#ifdef CUMULATIVESTATS_HAS_STATISTICS_PAGE
    // Read only once: a change applies after a restart, the page must never be in both windows
    static const bool inStatistics = Settings->valueFromGroup("CumulativeStats", "ShowInStatisticsWindow", false).toBool();
    return inStatistics;
#else
    return false;
#endif
}

void CumulativeStatsPlugin::startSampling() const
{
    if (mSampleTimer) return;

    // Collect traffic all the time, in whichever window the page is shown
    CumulativeStatsStore *s = store();
    mSampleTimer = new QTimer(QCoreApplication::instance());
    QObject::connect(mSampleTimer, &QTimer::timeout, mSampleTimer, [s]() { s->sample(); });
    QObject::connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, mSampleTimer, &QTimer::stop);
    mSampleTimer->start(CumulativeStatsStore::SAMPLE_PERIOD_MS);
}

// Called by the main window at startup
MainPage *CumulativeStatsPlugin::qt_page() const
{
    startSampling();

    // Also create the page now if it is for the Statistics window: its turtle page collects
    // traffic too, and that window may be opened much later or not at all.
    MainPage *p = page();
    return showInStatisticsWindow() ? nullptr : p;
}

#ifdef CUMULATIVESTATS_HAS_STATISTICS_PAGE
// Called when the Statistics window is opened for the first time
MainPage *CumulativeStatsPlugin::qt_statistics_page() const
{
    return showInStatisticsWindow() ? page() : nullptr;
}
#endif

QIcon *CumulativeStatsPlugin::qt_icon() const
{
    if (!mIcon) {
        Q_INIT_RESOURCE(CumulativeStats_images);
        mIcon = new QIcon(QStringLiteral(":/CumulativeStats/icons/stats.svg"));
    }
    return mIcon;
}
