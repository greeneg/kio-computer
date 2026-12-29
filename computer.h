/*
 *   SPDX-FileCopyrightText: 2026 Gary L. Greene Jr. <greeneg@kde.org>
 *   SPDX-License-Identifier: LGPL-2.1-or-later
 */

#ifndef COMPUTER_H
#define COMPUTER_H

#include <kio/global.h>
#include <kio/udsentry.h>
#include <kio/workerbase.h>

// Qt stuff
#include <QList>
#include <QObject>
#include <QString>

/*
 *   This class implements the computer KIO worker
 */
class Computer : public QObject, public KIO::WorkerBase {
    Q_OBJECT

  public:
    Computer(const QByteArray &pool, const QByteArray &app);
    ~Computer() override;
    KIO::WorkerResult get(const QUrl &url) override;
    KIO::WorkerResult stat(const QUrl &url) override;
    KIO::WorkerResult listDir(const QUrl &url) override;

  private:
    // Mounted local disks (internal and hot-plugged), via Solid.
    QList<KIO::UDSEntry> localStorageEntries() const;
    // Mounted network shares (already-active SMB/NFS/rclone/etc. mounts), via Solid.
    QList<KIO::UDSEntry> networkStorageEntries() const;
    // Shortcuts to system management tools (System Settings, KInfoCenter, KHelpCenter).
    QList<KIO::UDSEntry> toolEntries() const;
    // Redirect into the remote:/ KIO protocol.
    KIO::UDSEntry remoteEntry() const;
    // UDSEntry describing the computer:/ root folder itself.
    KIO::UDSEntry rootEntry() const;
};

#endif

