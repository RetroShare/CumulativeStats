# CumulativeStats plugin

The CumulativeStats plugin adds a graphical page for viewing RetroShare traffic statistics.

It displays:

- cumulative traffic by friend;
- cumulative traffic by service;
- bar charts and pie charts for the top ten entries;
- lifetime statistics (saved across restarts), with the date of the last reset, or
  statistics of the current session;
- tables with all friends and services;
- turtle router statistics: transferred sizes, traffic of the last 5 minutes, chance to forward a
  tunnel request, and tunnel or search requests per friend by age and hops;
- global router state: pending messages, best routes, routing matrix and own keys;
- configurable Qt Charts themes;
- a button to clear cumulative traffic statistics.

The page is shown in the main window by default (`RsPlugin::qt_page()`). It can be
moved to the Statistics window with the selector at the bottom of the page, the
change applies after restarting RetroShare. This needs a RetroShare version with
`RsPlugin::qt_statistics_page()` (plugin API 0x000102), otherwise the selector is hidden.

## Preview

![CumulativeStats plugin preview](docs/cumulative-stats-preview.png)

## Dependencies

### Required Qt modules

The plugin project requires:

```qmake
QT += charts
```

### Arch Linux:

`sudo pacman -S qt6-charts`


### Debian / Ubuntu / Linux Mint:

Qt 5: `sudo apt install libqt5charts5-dev`

Qt 6: `sudo apt install qt6-charts-dev`

For Qt 6 use `qmake6` instead of `qmake` to build the plugin.

### MSYS2 (Windows):

Qt 5: `pacman -S mingw-w64-ucrt-x86_64-qt5-charts`

Qt 6: `pacman -S mingw-w64-x86_64-qt6-charts`

Qt Charts must be installed for the selected Qt toolchain. On MinGW/Windows,
the corresponding Qt Charts development package and runtime DLL must be
available.

The plugin supports the Qt 5/Qt 6 chart include layout used by the supplied
widget source. Note that Qt Charts has been deprecated since Qt 6.10 and Qt
recommends Qt Graphs for new projects. This plugin still uses the Qt Charts
Widgets/C++ API, so the selected Qt installation must provide the Charts
module. See the [Qt Charts documentation](https://doc.qt.io/qt-6/qtcharts-index.html)
for the current status and migration guidance.

The plugin also needs the same compiler, architecture, build configuration,
and Qt version as the RetroShare executable that loads it.

## Build with qmake

From this directory:

```sh
qmake CumulativeStats.pro
make
```

On Windows with MinGW:

```bat
qmake CumulativeStats.pro
mingw32-make
```

The plugin library is written to the `lib` directory according to the common
RetroShare plugin settings. Copy the resulting plugin library into the
RetroShare plugin directory, normally the same `lib/retroshare/plugins`
directory used by the other plugins.

## Build with CMake

The plugin directory must be `plugins/CumulativeStats` inside the RetroShare source.
From the plugin directory:

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The plugin library is written to `build/plugins`. Qt 6 is used if it is installed,
add `-DCMAKE_DISABLE_FIND_PACKAGE_Qt6=ON` for Qt 5.

On Windows, RetroShare must be built with CMake first, because the plugin links
against it. Its build directory is expected in `Build-cmake`, use
`-DRS_BUILD_DIR=<path>` for another one.

To build it together with RetroShare (`-DRS_PLUGINS=ON`), add this line next to the
other plugins in `plugins/CMakeLists.txt`:

```cmake
add_subdirectory(CumulativeStats)
```

## Files

- `CumulativeStatsPlugin.cpp/.h` — RetroShare plugin entry point and metadata;
- `CumulativeStatsStore.cpp/.h` — collects the traffic totals and saves them;
- `CumulativeStatsWidget.cpp/.h` — statistics page and chart implementation;
- `TurtleStatsWidget.cpp/.h/.ui` — turtle router page, the layout can be edited in Designer;
- `TurtleStatsViews.cpp/.h` — grid with the requests per friend and chart view for Designer;
- `GlobalRouterStatsWidget.cpp/.h/.ui` — global router page, the layout can be edited in Designer;
- `GlobalRouterStatsViews.cpp/.h` — routing matrix and bar view of that page, drawn with QPainter;
- `StatsUtils.cpp/.h` — helpers shared by the pages;
- `CumulativeStats_images.qrc` and `stats.svg` — plugin page icon;
- `cumulativestats_version.h.in` — version number of the plugin;
- `CumulativeStats.pro` — qmake project file;
- `CMakeLists.txt` — CMake project file.

## Notes

The plugin reads statistics through RetroShare's existing `rsConfig` and
`rsPeers` interfaces and does not create a new network service. It collects
traffic from the start of RetroShare, also while its page is not visible:

- **Friends** uses the byte counters of the connections, i.e. the bytes really
  sent and received.
- **Services** adds up the one-second traffic chunks reported by libretroshare,
  based on the size of the items when they are queued or received. The totals
  can therefore differ slightly from the Friends page. A chunk can be missed if
  the GUI is blocked for more than about a second.

It does not use `rsConfig->getCumulativeTrafficByPeer()` and
`getCumulativeTrafficByService()`, because their results depend on how often they
are called. The numbers will therefore not match other programs using them.

Lifetime statistics start with the first use of this plugin version. They are
saved in RetroShare's encrypted configuration (`cumulativestats.cfg`) about once
an hour and when RetroShare is closed. The clear action deletes the plugin's
saved and session statistics after asking for confirmation. It does not touch
the statistics kept by libretroshare.
