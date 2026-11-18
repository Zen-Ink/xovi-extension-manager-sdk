#pragma once

#include "xovi-sockets.h"
#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <cstring>
#include <cstdlib>

// Include the plugin's generated xovi.h before this header.
class XoviControlSocket {
public:
    using Handler = char *(*)(const char *);
    XoviControlSocket(const char *owner, Handler handler) : owner_(owner), handler_(handler) {}
    void start() {
        if (handle_ || !Environment || !Environment->createMetadataSearchingIterator ||
            !Environment->nextFunctionMetadataEntry || !Environment->getExtensionLoadState) return;
        ExtensionMetadataIterator it{};
        Environment->createMetadataSearchingIterator(&it, XEM_SOCKETS_METADATA);
        while (auto *entry = Environment->nextFunctionMetadataEntry(&it)) {
            if (!it.extensionName || std::strcmp(it.extensionName, "xovi-extension-manager") ||
                entry->type != METADATA_TYPE_INT || entry->value.i != XEM_SOCKETS_ABI ||
                !it.functionAddress || Environment->getExtensionLoadState(it.extensionName) != XOVI_EXTENSION_INITIALIZED) continue;
            api_ = reinterpret_cast<XemSocketsApiGetter>(it.functionAddress)();
            if (!api_ || api_->abiVersion != XEM_SOCKETS_ABI || api_->structSize < sizeof(*api_) ||
                !api_->registerService || !api_->unregisterService || !api_->send || !api_->freeString) { api_ = nullptr; continue; }
            const auto description = QJsonDocument(QJsonObject{{"ownerId", owner_}, {"serviceId", "control"}}).toJson(QJsonDocument::Compact);
            char *raw = api_->registerService(description.constData(), &onEvent, this);
            const auto result = QJsonDocument::fromJson(raw ? raw : "{}").object();
            api_->freeString(raw);
            if (!result.value("ok").toBool()) return;
            handle_ = result.value("serviceHandle").toInteger();
            QObject::connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, [this] {
                if (handle_) { api_->freeString(api_->unregisterService(handle_)); handle_ = 0; }
            });
            return;
        }
    }
private:
    static void onEvent(const char *json, void *context) {
        auto *self = static_cast<XoviControlSocket *>(context);
        const auto event = QJsonDocument::fromJson(json).object();
        if (event.value("type") != "message" || !self->handle_) return;
        const auto request = event.value("message").toObject();
        const auto id = request.value("id");
        if (!id.isString() || id.toString().isEmpty() || id.toString().size() > 128) return;
        const auto argument = request.value("argument");
        const QByteArray input = argument.isObject() ? QJsonDocument(argument.toObject()).toJson(QJsonDocument::Compact) : argument.toString().toUtf8();
        char *raw = self->handler_(input.constData());
        const auto result = QJsonDocument::fromJson(raw ? raw : "{}").object();
        std::free(raw);
        const auto response = QJsonDocument(QJsonObject{{"id", id}, {"result", result}}).toJson(QJsonDocument::Compact);
        self->api_->freeString(self->api_->send(self->handle_, event.value("connectionId").toInteger(), response.constData()));
    }
    const char *owner_;
    Handler handler_;
    const XemSocketsApi *api_ = nullptr;
    uint64_t handle_ = 0;
};
