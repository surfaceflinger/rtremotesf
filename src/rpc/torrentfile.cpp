// SPDX-FileCopyrightText: 2015-2025 Alexey Rochev
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "torrentfile.h"

#include <algorithm>

#include "stdutils.h"

namespace tremotesf {
    namespace {
        qint64 completedSizeFromChunks(const QVariantList& row, qint64 size, qint64 chunkSize) {
            if (row.size() < 3 || chunkSize <= 0 || size <= 0) {
                return 0;
            }
            const auto completedChunks = row.at(2).toLongLong();
            if (completedChunks <= 0) {
                return 0;
            }
            if (completedChunks > size / chunkSize) {
                return size;
            }
            return std::min(size, completedChunks * chunkSize);
        }

        TorrentFile::Priority priorityFromInt(int priorityValue) {
            return priorityValue == 2 ? TorrentFile::Priority::High : TorrentFile::Priority::Normal;
        }
    }

    TorrentFile::TorrentFile(const QVariantList& row, qint64 chunkSize) {
        if (row.size() >= 2) {
            path = row.at(0).toString();
            size = row.at(1).toLongLong();
        }
        update(row, chunkSize);
    }

    bool TorrentFile::update(const QVariantList& row, qint64 chunkSize) {
        bool changed = false;
        setChanged(completedSize, completedSizeFromChunks(row, size, chunkSize), changed);
        if (row.size() >= 5) {
            const auto priorityValue = row.at(4).toInt();
            setChanged(wanted, priorityValue > 0, changed);
            setChanged(priority, priorityFromInt(priorityValue), changed);
        }
        return changed;
    }
}
