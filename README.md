# CumulativeStats plugin

The CumulativeStats plugin adds a graphical page for viewing RetroShare traffic statistics.

It displays:

- cumulative traffic by friend;
- cumulative traffic by service;
- bar charts and pie charts for the top ten entries;
- lifetime statistics or statistics accumulated during the current session;
- configurable Qt Charts themes;
- a button to clear cumulative traffic statistics.

The plugin exposes the widget through
`RsPlugin::qt_page()` and does not require changes to the main RetroShare GUI
statistics window.

## Preview

![CumulativeStats plugin preview](docs/cumulative-stats-preview.png)

## Dependencies

### Required Qt modules

The plugin project requires:

```qmake
QT += widgets network xml charts
```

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

## Files

- `CumulativeStatsPlugin.cpp/.h` — RetroShare plugin entry point and metadata;
- `CumulativeStatsWidget.cpp/.h` — statistics page and chart implementation;
- `CumulativeStats_images.qrc` and `stats.svg` — plugin page icon;
- `CumulativeStats.pro` — qmake project file.

## Notes

The plugin reads statistics through RetroShare's existing `rsConfig` and
`rsPeers` interfaces. It does not create a new network service or persistent
database. The clear action changes RetroShare's cumulative statistics, so it
asks for confirmation before clearing them.
