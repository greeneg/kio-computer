/*
 *   This file implements the computer KIO worker.
 * 
 *   SPDX-FileCopyrightText: 2026 Gary L. Greene Jr. <greeneg@kde.org>
 *   SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include "computer.h"

#include <QCoreApplication>
#include <QDebug>
#include <QStandardPaths>
#include <QUrl>

#include <KDesktopFile>
#include <KIO/WorkerFactory>

#include <Solid/Device>
#include <Solid/StorageAccess>
#include <Solid/StorageVolume>

#include <sys/stat.h>

namespace {
    constexpr mode_t DirPermissions = S_IRUSR | S_IXUSR | S_IRGRP | S_IXGRP | S_IROTH | S_IXOTH; // r-xr-xr-x, read-only virtual folders
    constexpr mode_t FilePermissions = S_IRUSR | S_IRGRP | S_IROTH; // r--r--r--

    // Looks up the first installed .desktop file matching one of several known names,
    // since the same application can ship under different desktop file IDs across distros.
    QString findDesktopFile(const QStringList &candidates) {
        for (const QString &name : candidates) {
            const QString path = QStandardPaths::locate(QStandardPaths::ApplicationsLocation, name);
            if (!path.isEmpty()) {
                return path;
            }
        }

        return QString();
    }

    // Builds a UDSEntry for a launcher shortcut backed by a real .desktop file on disk.
    // Setting UDS_LOCAL_PATH lets KIO/Dolphin treat it like the real local file for
    // "run on click" behavior. The icon and display name are read from the desktop
    // file's own Icon=/Name= keys, since different distros package the same tool
    // under different icon names (e.g. KInfoCenter ships as Icon=hwinfo here).
    KIO::UDSEntry desktopEntry(const QString &name, const QStringList &desktopFileCandidates, const QString &fallbackDisplayName, const QString &fallbackIcon) {
        KIO::UDSEntry entry;
        entry.fastInsert(KIO::UDSEntry::UDS_NAME, name);
        entry.fastInsert(KIO::UDSEntry::UDS_DISPLAY_NAME, fallbackDisplayName);
        entry.fastInsert(KIO::UDSEntry::UDS_ICON_NAME, fallbackIcon);
        entry.fastInsert(KIO::UDSEntry::UDS_FILE_TYPE, static_cast<long long>(S_IFREG));
        entry.fastInsert(KIO::UDSEntry::UDS_ACCESS, FilePermissions);
        entry.fastInsert(KIO::UDSEntry::UDS_SIZE, 0);

        const QString desktopFile = findDesktopFile(desktopFileCandidates);
        if (!desktopFile.isEmpty()) {
            entry.fastInsert(KIO::UDSEntry::UDS_LOCAL_PATH, desktopFile);
            // As with mounted volumes, UDS_TARGET_URL (not just UDS_LOCAL_PATH) is what's
            // needed for KIO to treat opening this item as opening the real local file -
            // without it, the desktop file ends up opened as plain text instead of launched.
            entry.fastInsert(KIO::UDSEntry::UDS_TARGET_URL, QUrl::fromLocalFile(desktopFile).toString());
            entry.fastInsert(KIO::UDSEntry::UDS_MIME_TYPE, QStringLiteral("application/x-desktop"));

            const KDesktopFile desktop(desktopFile);
            const QString icon = desktop.readIcon();
            if (!icon.isEmpty()) {
                entry.replace(KIO::UDSEntry::UDS_ICON_NAME, icon);
            }
            const QString displayName = desktop.readName();
            if (!displayName.isEmpty()) {
                entry.replace(KIO::UDSEntry::UDS_DISPLAY_NAME, displayName);
            }
        } else {
            entry.fastInsert(KIO::UDSEntry::UDS_MIME_TYPE, QStringLiteral("application/octet-stream"));
        }

        return entry;
    }

    // Registered via computer-mimetypes.xml, a subclass of inode/directory with
    // its own "Network Share" label so Dolphin's Group By > Type can tell mounted
    // network shares (and the remote:/ shortcut) apart from plain local folders.
    const QString NetworkShareMimeType = QStringLiteral("inode/directory-network-share");

    // Builds a UDSEntry for a single mounted volume (local disk or network share).
    // UDS_TARGET_URL makes double-clicking jump straight to the real mount point
    // instead of trying to list "computer:/<name>" as a subfolder of us.
    KIO::UDSEntry storageEntry(const Solid::Device &device, const Solid::StorageAccess &access, const Solid::StorageVolume *volume, bool isNetworkShare) {
        QString displayName = volume ? volume->label() : QString();
        if (displayName.isEmpty()) {
            displayName = device.description();
        }
        if (displayName.isEmpty()) {
            displayName = device.product();
        }

        QString name = device.udi().section(QLatin1Char('/'), -1);
        if (name.isEmpty()) {
            name = displayName;
        }

        const QString mountPath = access.filePath();

        KIO::UDSEntry entry;
        entry.fastInsert(KIO::UDSEntry::UDS_NAME, name);
        entry.fastInsert(KIO::UDSEntry::UDS_DISPLAY_NAME, displayName);
        entry.fastInsert(KIO::UDSEntry::UDS_LOCAL_PATH, mountPath);
        entry.fastInsert(KIO::UDSEntry::UDS_TARGET_URL, QUrl::fromLocalFile(mountPath).toString());
        entry.fastInsert(KIO::UDSEntry::UDS_MIME_TYPE, isNetworkShare ? NetworkShareMimeType : QStringLiteral("inode/directory"));
        entry.fastInsert(KIO::UDSEntry::UDS_ICON_NAME, device.icon());
        entry.fastInsert(KIO::UDSEntry::UDS_FILE_TYPE, static_cast<long long>(S_IFDIR));
        entry.fastInsert(KIO::UDSEntry::UDS_ACCESS, DirPermissions);
        entry.fastInsert(KIO::UDSEntry::UDS_SIZE, 0);

        return entry;
    }

    // Collects mounted volumes matching wantNetworkShare (true: network shares such as
    // SMB/NFS/rclone mounts, false: local internal/hot-plugged disks), via Solid.
    QList<KIO::UDSEntry> collectStorageEntries(bool wantNetworkShare) {
        QList<KIO::UDSEntry> result;

        const QList<Solid::Device> devices = Solid::Device::listFromType(Solid::DeviceInterface::StorageAccess);
        for (const Solid::Device &device : devices) {
            if (device.isDeviceInterface(Solid::DeviceInterface::NetworkShare) != wantNetworkShare) {
                continue;
            }

            const Solid::StorageAccess *access = device.as<Solid::StorageAccess>();
            if (!access || !access->isAccessible()) {
                continue; // only show currently mounted volumes
            }

            const Solid::StorageVolume *volume = device.as<Solid::StorageVolume>();
            if (volume && volume->usage() != Solid::StorageVolume::FileSystem) {
                continue; // skip partition tables, raid members, encrypted containers, etc.
            }

            result.append(storageEntry(device, *access, volume, wantNetworkShare));
        }

        return result;
    }
} // namespace

QList<KIO::UDSEntry> Computer::localStorageEntries() const {
    return collectStorageEntries(false);
}

QList<KIO::UDSEntry> Computer::networkStorageEntries() const {
    return collectStorageEntries(true);
}

QList<KIO::UDSEntry> Computer::toolEntries() const {
    QList<KIO::UDSEntry> result;

    result.append(desktopEntry(QStringLiteral("systemsettings"),
                               {QStringLiteral("org.kde.systemsettings.desktop"), QStringLiteral("systemsettings.desktop"), QStringLiteral("kdesystemsettings.desktop")},
                               QStringLiteral("System Settings"),
                               QStringLiteral("preferences-system")));

    result.append(desktopEntry(QStringLiteral("kinfocenter"),
                               {QStringLiteral("org.kde.kinfocenter.desktop"), QStringLiteral("kinfocenter.desktop")},
                               QStringLiteral("Info Center"),
                               QStringLiteral("kinfocenter")));

    result.append(desktopEntry(QStringLiteral("khelpcenter"),
                               {QStringLiteral("org.kde.khelpcenter.desktop"), QStringLiteral("khelpcenter.desktop")},
                               QStringLiteral("Help Center"),
                               QStringLiteral("help-browser")));

    return result;
}

KIO::UDSEntry Computer::remoteEntry() const {
    // Not a .desktop shortcut: a plain redirect into the remote:/ KIO protocol,
    // same as "Network" in Dolphin's Places panel. Grouped with network shares
    // (not local storage) since it is itself a gateway to network locations.
    KIO::UDSEntry entry;
    entry.fastInsert(KIO::UDSEntry::UDS_NAME, QStringLiteral("remote"));
    entry.fastInsert(KIO::UDSEntry::UDS_DISPLAY_NAME, QStringLiteral("Network"));
    entry.fastInsert(KIO::UDSEntry::UDS_TARGET_URL, QStringLiteral("remote:/"));
    entry.fastInsert(KIO::UDSEntry::UDS_MIME_TYPE, NetworkShareMimeType);
    entry.fastInsert(KIO::UDSEntry::UDS_ICON_NAME, QStringLiteral("folder-network"));
    entry.fastInsert(KIO::UDSEntry::UDS_FILE_TYPE, static_cast<long long>(S_IFDIR));
    entry.fastInsert(KIO::UDSEntry::UDS_ACCESS, DirPermissions);
    entry.fastInsert(KIO::UDSEntry::UDS_SIZE, 0);

    return entry;
}

KIO::UDSEntry Computer::rootEntry() const {
    KIO::UDSEntry entry;
    entry.fastInsert(KIO::UDSEntry::UDS_NAME, QStringLiteral("."));
    entry.fastInsert(KIO::UDSEntry::UDS_DISPLAY_NAME, QStringLiteral("Computer"));
    entry.fastInsert(KIO::UDSEntry::UDS_MIME_TYPE, QStringLiteral("inode/directory"));
    entry.fastInsert(KIO::UDSEntry::UDS_ICON_NAME, QStringLiteral("computer"));
    entry.fastInsert(KIO::UDSEntry::UDS_FILE_TYPE, static_cast<long long>(S_IFDIR));
    entry.fastInsert(KIO::UDSEntry::UDS_ACCESS, DirPermissions);
    entry.fastInsert(KIO::UDSEntry::UDS_SIZE, 0);

    return entry;
}

KIO::WorkerResult Computer::get(const QUrl &url) {
    // Every entry we expose is either a directory or carries UDS_LOCAL_PATH, so
    // real file content is always read directly by KIO rather than through us.
    return KIO::WorkerResult::fail(KIO::ERR_IS_DIRECTORY, url.toDisplayString());
}

KIO::WorkerResult Computer::listDir(const QUrl &url) {
    const QString path = url.path();
    if (!path.isEmpty() && path != QLatin1String("/")) {
        return KIO::WorkerResult::fail(KIO::ERR_CANNOT_ENTER_DIRECTORY, url.toDisplayString());
    }

    // Emitted as local storage, then network storage, then remote:/ and the
    // tool shortcuts, so the storage entries are grouped together whenever the
    // view is sorted "Unsorted" (by insertion order) rather than alphabetically.
    const auto local = localStorageEntries();
    for (const KIO::UDSEntry &entry : local) {
        listEntry(entry);
    }

    const auto network = networkStorageEntries();
    for (const KIO::UDSEntry &entry : network) {
        listEntry(entry);
    }

    listEntry(remoteEntry());

    const auto tools = toolEntries();
    for (const KIO::UDSEntry &entry : tools) {
        listEntry(entry);
    }

    return KIO::WorkerResult::pass();
}

KIO::WorkerResult Computer::stat(const QUrl &url) {
    const QString path = url.path();
    if (path.isEmpty() || path == QLatin1String("/")) {
        statEntry(rootEntry());
        return KIO::WorkerResult::pass();
    }

    const QString name = path.mid(1); // strip leading '/'
    if (name.contains(QLatin1Char('/'))) {
        return KIO::WorkerResult::fail(KIO::ERR_DOES_NOT_EXIST, url.toDisplayString());
    }

    auto candidates = localStorageEntries() + networkStorageEntries() + toolEntries();
    candidates.append(remoteEntry());
    for (const KIO::UDSEntry &entry : candidates) {
        if (entry.stringValue(KIO::UDSEntry::UDS_NAME) == name) {
            statEntry(entry);
            return KIO::WorkerResult::pass();
        }
    }

    return KIO::WorkerResult::fail(KIO::ERR_DOES_NOT_EXIST, url.toDisplayString());
}

Computer::~Computer() {}

Computer::Computer(const QByteArray& pool, const QByteArray& app) :
    WorkerBase("computer", pool, app) {}

class KIOPluginFactory : public KIO::WorkerFactory {
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.kde.kio.worker.computer" FILE "computer.json")

  public:
    std::unique_ptr<KIO::WorkerBase> createWorker(const QByteArray &pool, const QByteArray &app) override {
        return std::make_unique<Computer>(pool, app);
    }
};

// The generic out-of-process "kioworker" host still loads workers by resolving
// this symbol (KIO::WorkerFactory above is only used for protocol metadata
// discovery and for the handful of protocols KIO runs in-process via threads).
extern "C" Q_DECL_EXPORT int kdemain(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("kio_computer"));

    if (argc != 4) {
        qWarning() << "Usage: kio_computer protocol domain-socket1 domain-socket2";
        return -1;
    }

    Computer worker(argv[2], argv[3]);
    worker.dispatchLoop();
    return 0;
}

#include "computer.moc"
