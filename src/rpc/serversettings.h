// SPDX-FileCopyrightText: 2015-2025 Alexey Rochev
//
// SPDX-License-Identifier: GPL-3.0-or-later

#ifndef TREMOTESF_RPC_SERVERSETTINGS_H
#define TREMOTESF_RPC_SERVERSETTINGS_H

#include <optional>

#include <QObject>
#include <QStringList>
#include <QVariantList>

#include "pathutils.h"

namespace tremotesf {
    class Rpc;

    struct ServerSettingsData {
        Q_GADGET
    public:
        enum class EncryptionMode { Allowed, Preferred, Required };
        Q_ENUM(EncryptionMode)

        int apiVersion = 0;

        QString configDirectory;
        PathOs pathOs = PathOs::Unix;

        QString downloadDirectory;

        bool downloadSpeedLimited = false;
        int downloadSpeedLimit = 0;
        bool uploadSpeedLimited = false;
        int uploadSpeedLimit = 0;

        int peerPort = 0;
        bool randomPortEnabled = false;

        EncryptionMode encryptionMode{};
        bool pexEnabled = false;
        bool dhtEnabled = false;

        int maximumPeersPerTorrent = 0;
    };

    struct ServerSettingsToSave {
        std::optional<QString> downloadDirectory;

        std::optional<bool> downloadSpeedLimited;
        std::optional<int> downloadSpeedLimit;
        std::optional<bool> uploadSpeedLimited;
        std::optional<int> uploadSpeedLimit;

        std::optional<int> peerPort;
        std::optional<bool> randomPortEnabled;

        std::optional<ServerSettingsData::EncryptionMode> encryptionMode;
        std::optional<bool> pexEnabled;
        std::optional<bool> dhtEnabled;

        std::optional<int> maximumPeersPerTorrent;
    };

    class ServerSettings final : public QObject {
        Q_OBJECT

    public:
        explicit ServerSettings(Rpc* rpc = nullptr, QObject* parent = nullptr);

        static QStringList requestCommands();

        void update(const QVariantList& values);
        void save(ServerSettingsToSave changes);

        [[nodiscard]] const ServerSettingsData& data() const { return mData; };

    private:
        Rpc* mRpc;
        ServerSettingsData mData;

    signals:
        void changed();
    };
}

#endif // TREMOTESF_RPC_SERVERSETTINGS_H
