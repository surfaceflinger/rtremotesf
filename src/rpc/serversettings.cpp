// SPDX-FileCopyrightText: 2015-2025 Alexey Rochev
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "serversettings.h"

#include <QVariantMap>

#include "log/log.h"
#include "rpc.h"
#include "stdutils.h"

using namespace Qt::StringLiterals;

namespace tremotesf {
    namespace {
        constexpr int bytesInKilobyte = 1024;

        ServerSettingsData::EncryptionMode encryptionModeFromString(const QString& value) {
            if (value.contains("require"_L1)) {
                return ServerSettingsData::EncryptionMode::Required;
            }
            if (value.contains("prefer"_L1)) {
                return ServerSettingsData::EncryptionMode::Preferred;
            }
            return ServerSettingsData::EncryptionMode::Allowed;
        }

        QString encryptionModeToString(ServerSettingsData::EncryptionMode mode) {
            switch (mode) {
            case ServerSettingsData::EncryptionMode::Allowed:
                return "allow"_L1;
            case ServerSettingsData::EncryptionMode::Preferred:
                return "prefer"_L1;
            case ServerSettingsData::EncryptionMode::Required:
                return "require"_L1;
            }
            return "allow"_L1;
        }

        void applySpeedLimit(
            const std::optional<bool>& limited,
            const std::optional<int>& limit,
            bool& dataLimited,
            int& dataLimit,
            QLatin1String key,
            QVariantMap& properties
        ) {
            if (!limited && !limit) {
                return;
            }
            if (limited) {
                dataLimited = *limited;
            }
            if (limit) {
                dataLimit = *limit;
            }
            properties.insert(key, dataLimited ? static_cast<qint64>(dataLimit) * bytesInKilobyte : qint64{0});
        }
    }

    QStringList ServerSettings::requestCommands() {
        return {
            "session.path"_L1,
            "system.api_version"_L1,
            "directory.default"_L1,
            "throttle.global_down.max_rate"_L1,
            "throttle.global_up.max_rate"_L1,
            "network.listen.port"_L1,
            "network.listen.port.random"_L1,
            "protocol.encryption"_L1,
            "protocol.pex"_L1,
            "dht.statistics"_L1,
            "throttle.max_peers.normal"_L1
        };
    }

    ServerSettings::ServerSettings(Rpc* rpc, QObject* parent) : QObject(parent), mRpc(rpc) {}

    void ServerSettings::update(const QVariantList& values) {
        if (values.size() < requestCommands().size()) {
            warning().log("Server settings update has fewer values than expected: {}", values.size());
            return;
        }

        bool changed = false;

        const auto apiVersion = values.at(1).toInt();
        setChanged(mData.apiVersion, apiVersion, changed);

        if (const auto configDirectory = values.at(0).toString(); configDirectory != mData.configDirectory) {
            mData.configDirectory = configDirectory;
            mData.pathOs = PathOs::Unix;
            changed = true;
        }

        setChanged(mData.downloadDirectory, normalizePath(values.at(2).toString(), PathOs::Unix), changed);

        const auto downloadLimit = values.at(3).toLongLong() / bytesInKilobyte;
        setChanged(mData.downloadSpeedLimited, downloadLimit > 0, changed);
        setChanged(mData.downloadSpeedLimit, static_cast<int>(downloadLimit), changed);

        const auto uploadLimit = values.at(4).toLongLong() / bytesInKilobyte;
        setChanged(mData.uploadSpeedLimited, uploadLimit > 0, changed);
        setChanged(mData.uploadSpeedLimit, static_cast<int>(uploadLimit), changed);

        setChanged(mData.peerPort, values.at(5).toInt(), changed);
        setChanged(mData.randomPortEnabled, values.at(6).toBool() || values.at(6).toInt() != 0, changed);
        setChanged(mData.encryptionMode, encryptionModeFromString(values.at(7).toString()), changed);
        setChanged(mData.pexEnabled, values.at(8).toBool() || values.at(8).toInt() != 0, changed);

        const auto dht = values.at(9).toMap().value("dht"_L1).toString();
        setChanged(mData.dhtEnabled, !dht.isEmpty() && dht != "disable"_L1 && dht != "off"_L1, changed);

        setChanged(mData.maximumPeersPerTorrent, values.at(10).toInt(), changed);

        if (changed) {
            emit this->changed();
        }
    }

    void ServerSettings::save(ServerSettingsToSave changes) {
        QVariantMap properties{};

        if (changes.downloadDirectory) {
            mData.downloadDirectory = std::move(*changes.downloadDirectory);
            properties.insert("directory.default.set"_L1, mData.downloadDirectory);
        }

        applySpeedLimit(
            changes.downloadSpeedLimited,
            changes.downloadSpeedLimit,
            mData.downloadSpeedLimited,
            mData.downloadSpeedLimit,
            "throttle.global_down.max_rate.set"_L1,
            properties
        );
        applySpeedLimit(
            changes.uploadSpeedLimited,
            changes.uploadSpeedLimit,
            mData.uploadSpeedLimited,
            mData.uploadSpeedLimit,
            "throttle.global_up.max_rate.set"_L1,
            properties
        );

        if (changes.peerPort) {
            mData.peerPort = *changes.peerPort;
            properties.insert("network.listen.port.set"_L1, mData.peerPort);
        }
        if (changes.randomPortEnabled) {
            mData.randomPortEnabled = *changes.randomPortEnabled;
            properties.insert("network.listen.port.random.set"_L1, mData.randomPortEnabled ? 1 : 0);
        }
        if (changes.encryptionMode) {
            mData.encryptionMode = *changes.encryptionMode;
            properties.insert("protocol.encryption.set"_L1, encryptionModeToString(mData.encryptionMode));
        }
        if (changes.pexEnabled) {
            mData.pexEnabled = *changes.pexEnabled;
            properties.insert("protocol.pex.set"_L1, mData.pexEnabled ? 1 : 0);
        }
        if (changes.dhtEnabled) {
            mData.dhtEnabled = *changes.dhtEnabled;
            properties.insert("dht.mode.set"_L1, mData.dhtEnabled ? "auto"_L1 : "disable"_L1);
        }
        if (changes.maximumPeersPerTorrent) {
            mData.maximumPeersPerTorrent = *changes.maximumPeersPerTorrent;
            properties.insert("throttle.max_peers.normal.set"_L1, mData.maximumPeersPerTorrent);
        }

        if (!properties.isEmpty()) {
            emit changed();
            mRpc->setSessionProperties(std::move(properties));
        }
    }
}
