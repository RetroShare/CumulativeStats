!include("../Common/retroshare_plugin.pri"): error("Could not include common plugin settings")

TARGET = CumulativeStats
DESTDIR = lib
QT += widgets network xml charts

SOURCES += CumulativeStatsPlugin.cpp CumulativeStatsStore.cpp CumulativeStatsWidget.cpp \
           TurtleStatsViews.cpp TurtleStatsWidget.cpp \
           GlobalRouterStatsViews.cpp GlobalRouterStatsWidget.cpp StatsUtils.cpp
HEADERS += CumulativeStatsPlugin.h CumulativeStatsStore.h CumulativeStatsWidget.h \
           TurtleStatsViews.h TurtleStatsWidget.h \
           GlobalRouterStatsViews.h GlobalRouterStatsWidget.h StatsUtils.h
FORMS += TurtleStatsWidget.ui GlobalRouterStatsWidget.ui
RESOURCES += CumulativeStats_images.qrc
