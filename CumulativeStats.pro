!include("../Common/retroshare_plugin.pri"): error("Could not include common plugin settings")

TARGET = CumulativeStats
DESTDIR = lib
QT += widgets network xml charts

SOURCES += CumulativeStatsPlugin.cpp CumulativeStatsStore.cpp CumulativeStatsWidget.cpp
HEADERS += CumulativeStatsPlugin.h CumulativeStatsStore.h CumulativeStatsWidget.h
RESOURCES += CumulativeStats_images.qrc
