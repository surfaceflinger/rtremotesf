// SPDX-FileCopyrightText: 2015-2025 Alexey Rochev
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include <QList>

#include "scgi.h"

using namespace Qt::StringLiterals;

namespace tremotesf::scgi {
    namespace {
        qsizetype findHeaderEnd(const QByteArray& data, qsizetype& separatorSize) {
            auto headerEnd = data.indexOf("\r\n\r\n");
            separatorSize = 4;
            if (headerEnd == -1) {
                headerEnd = data.indexOf("\n\n");
                separatorSize = 2;
            }
            return headerEnd;
        }

        bool parseContentLength(const QByteArray& value, qsizetype& outLength) {
            bool ok{};
            const auto length = value.toLongLong(&ok);
            if (!ok || length < 0) {
                return false;
            }
            outLength = length;
            return true;
        }

        bool parseStatusCode(const QByteArray& value, int& outCode) {
            qsizetype end = 0;
            while (end < value.size() && value.at(end) >= '0' && value.at(end) <= '9') {
                ++end;
            }
            if (end == 0 || (end < value.size() && value.at(end) != ' ' && value.at(end) != '\t')) {
                return false;
            }
            bool ok{};
            outCode = value.first(end).toInt(&ok);
            return ok;
        }
    }

    QByteArray makeRequest(const QByteArray& body) {
        QByteArray headers{"CONTENT_LENGTH"};
        headers.append('\0');
        headers.append(QByteArray::number(body.size()));
        headers.append('\0');
        headers.append("SCGI"_ba);
        headers.append('\0');
        headers.append('1');
        headers.append('\0');

        QByteArray request{};
        request.reserve(headers.size() + body.size() + 16);
        request.append(QByteArray::number(headers.size()));
        request.append(':');
        request.append(headers);
        request.append(',');
        request.append(body);
        return request;
    }

    bool isResponseComplete(const QByteArray& data) {
        qsizetype separatorSize = 0;
        const auto headerEnd = findHeaderEnd(data, separatorSize);
        if (headerEnd == -1) {
            return false;
        }
        const auto lines = data.first(headerEnd).split('\n');
        for (const auto& line : lines) {
            const auto trimmed = line.trimmed();
            const auto colon = trimmed.indexOf(':');
            if (colon == -1) {
                continue;
            }
            const auto name = trimmed.first(colon).trimmed();
            if (name.compare("Content-Length"_L1, Qt::CaseInsensitive) != 0) {
                continue;
            }
            qsizetype contentLength = -1;
            const auto value = trimmed.sliced(colon + 1).trimmed();
            if (!parseContentLength(value, contentLength)) {
                return false;
            }
            return data.size() - (headerEnd + separatorSize) >= contentLength;
        }
        return false;
    }

    Response parseResponse(const QByteArray& data) {
        qsizetype separatorSize = 0;
        const auto headerEnd = findHeaderEnd(data, separatorSize);
        if (headerEnd == -1) {
            return {.errorMessage = "Incomplete response headers"_L1};
        }

        qsizetype contentLength = -1;
        const auto lines = data.first(headerEnd).split('\n');
        for (const auto& line : lines) {
            const auto trimmed = line.trimmed();
            const auto colon = trimmed.indexOf(':');
            if (colon == -1) {
                continue;
            }
            const auto name = trimmed.first(colon).trimmed();
            const auto value = trimmed.sliced(colon + 1).trimmed();
            if (name.compare("Content-Length"_L1, Qt::CaseInsensitive) == 0) {
                if (!parseContentLength(value, contentLength)) {
                    return {.errorMessage = "Invalid Content-Length header"_L1};
                }
            } else if (name.compare("Status"_L1, Qt::CaseInsensitive) == 0) {
                int statusCode = 0;
                if (!parseStatusCode(value, statusCode) || statusCode < 200 || statusCode >= 300) {
                    return {.errorMessage = "SCGI error status: "_L1 + QString::fromUtf8(value)};
                }
            }
        }

        const auto bodyStart = headerEnd + separatorSize;
        if (contentLength == -1) {
            return {.body = data.sliced(bodyStart)};
        }
        if (data.size() - bodyStart < contentLength) {
            return {.errorMessage = "Incomplete response body"_L1};
        }
        return {.body = data.sliced(bodyStart, contentLength)};
    }
}
