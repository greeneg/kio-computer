# kio-computer - A KIO Worker Representing a Computer's Storage and Other System Places

A KDE Frameworks 6 [KIO](https://develop.kde.org/docs/features/kio/introduction/) worker that presents a
"My Computer"-style overview of the local machine in Dolphin (or any KIO-aware application), reachable at the
`computer:/` URL.

![The computer:/ protocol shown in Dolphin](docs/dolphin-screenshot.png)

## Features

- **Local storage:** every currently mounted internal/hot-plugged disk and partition (e.g. `System`, `EFI`,
  `Home`, `Users`, `Windows` above), detected via [Solid](https://api.kde.org/frameworks/solid/html/index.html).
  Clicking one jumps straight to its real mount point.
- **Network storage:** currently mounted network shares (SMB, NFS, rclone/gvfs mounts, etc.), listed separately
  from local disks and tagged with their own `inode/directory-network-share` MIME type (comment "Network Share")
  so Dolphin's **View -> Group By -> Type** can visually tell them apart from local folders.
- **Network:** a shortcut into the [`remote:/`](https://userbase.kde.org/index.php?title=Network:/) KIO protocol,
  for browsing/adding new network locations, grouped with network storage.
- **System Settings**, **Info Center** and **Help Center** shortcuts: real, clickable launchers for
  `systemsettings`, `kinfocenter` and `khelpcenter`, backed by whatever `.desktop` files are actually installed on
  the system (several known desktop-file IDs are tried, since distros name/ship them differently).

## Requirements

- Qt 6.6 or newer
- KDE Frameworks 6.0 or newer, specifically:
  - KIO
  - KCoreAddons
  - Solid
  - KConfig (for `KDesktopFile`)
- [Extra CMake Modules (ECM)](https://api.kde.org/ecm/)
- [shared-mime-info](https://gitlab.freedesktop.org/xdg/shared-mime-info) (`update-mime-database`)

## Building

```sh
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build .
```

## Installing

```sh
cmake --install build
```

This installs the worker plugin to `${KDE_INSTALL_PLUGINDIR}/kf6/kio/computer.so` and registers the
`inode/directory-network-share` MIME type with the system's shared MIME database (via `update-mime-database`).

## Usage

Once installed, open `computer:/` in Dolphin (type it into the address bar, or use **Go -> Computer** if you've
bound it to a Places entry) to see the overview shown above. No further configuration is required.

### Testing without installing

To try the worker without a system-wide install, point `QT_PLUGIN_PATH` at the build output and launch Dolphin
with it set:

```sh
QT_PLUGIN_PATH="$(pwd)/build/bin:$QT_PLUGIN_PATH" dolphin computer:/
```

## License

This project is licensed under the GNU Lesser General Public License v2.1 - see [LICENSE](LICENSE) for details.
