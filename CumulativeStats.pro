!include("../Common/retroshare_plugin.pri"): error("Could not include common plugin settings")

TARGET = CumulativeStats
DESTDIR = lib
QT += widgets network xml charts

# Own version of the plugin: the numbers are in cumulativestats_version.h.in, the git commit is read here
CUMULATIVESTATS_GIT_REV = 0000000
exists($$PWD/.git/HEAD) {
	CUMULATIVESTATS_GIT_SHA = $$cat($$PWD/.git/HEAD)
	contains(CUMULATIVESTATS_GIT_SHA, "ref:"): CUMULATIVESTATS_GIT_SHA = $$cat($$PWD/.git/$$last(CUMULATIVESTATS_GIT_SHA))
	!isEmpty(CUMULATIVESTATS_GIT_SHA): CUMULATIVESTATS_GIT_REV = $$str_member($$CUMULATIVESTATS_GIT_SHA, 0, 6)
	# re-run qmake on the next "make" after a commit, pull or checkout
	QMAKE_INTERNAL_INCLUDED_FILES += $$PWD/.git/HEAD $$PWD/.git/logs/HEAD
}
QMAKE_SUBSTITUTES += cumulativestats_version.h.in
INCLUDEPATH += $$OUT_PWD

SOURCES += CumulativeStatsPlugin.cpp CumulativeStatsStore.cpp CumulativeStatsWidget.cpp \
           TurtleStatsViews.cpp TurtleStatsWidget.cpp \
           GlobalRouterStatsViews.cpp GlobalRouterStatsWidget.cpp StatsUtils.cpp
HEADERS += CumulativeStatsPlugin.h CumulativeStatsStore.h CumulativeStatsWidget.h \
           TurtleStatsViews.h TurtleStatsWidget.h \
           GlobalRouterStatsViews.h GlobalRouterStatsWidget.h StatsUtils.h
FORMS += TurtleStatsWidget.ui GlobalRouterStatsWidget.ui
RESOURCES += CumulativeStats_images.qrc
