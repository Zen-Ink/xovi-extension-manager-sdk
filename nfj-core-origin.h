#pragma once

#include <QDir>
#include <QFile>
#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

// Read on each operation: Core configuration may appear after xochitl starts.
inline QUrl nfjCoreOrigin()
{
    const QString path = qEnvironmentVariable("NFJ_CORE_RUNTIME_CONFIG");
    if (!QDir::isAbsolutePath(path)) return {};
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) return {};
    const auto value = document.object().value(QStringLiteral("listen"));
    if (!value.isString()) return {};
    const QString listen = value.toString();
    QString host, port;
    if (listen.startsWith('[')) {
        const int end = listen.indexOf(']');
        if (end <= 1 || end + 1 >= listen.size() || listen.at(end + 1) != ':') return {};
        host = listen.mid(1, end - 1);
        port = listen.mid(end + 2);
        QHostAddress address;
        if (!address.setAddress(host) || address.protocol() != QAbstractSocket::IPv6Protocol) return {};
        if (address == QHostAddress::AnyIPv6) host = QStringLiteral("::1");
    } else {
        const int colon = listen.indexOf(':');
        if (colon < 0 || listen.indexOf(':', colon + 1) >= 0) return {};
        host = listen.left(colon);
        port = listen.mid(colon + 1);
        if (host.isEmpty() || host == QStringLiteral("0.0.0.0")) host = QStringLiteral("127.0.0.1");
    }
    bool ok = false;
    const uint number = port.toUInt(&ok);
    if (!ok || number == 0 || number > 65535 || QString::number(number) != port) return {};
    QUrl origin;
    origin.setScheme(QStringLiteral("http"));
    origin.setHost(host, QUrl::DecodedMode);
    origin.setPort(static_cast<int>(number));
    return origin.isValid() && !origin.host().isEmpty() ? origin : QUrl();
}
