#pragma once

// Read-only UDC observation. The caller supplies the actual device paths and
// owns the observer on its Qt event-loop thread; this never changes USB mode.
#include <QByteArray>
#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QSocketNotifier>
#include <QString>
#include <functional>
#include <utility>
#include <fcntl.h>
#include <linux/netlink.h>
#include <sys/socket.h>
#include <unistd.h>

namespace XoviUsb {
enum class State { Unknown, Disconnected, Connected };

class Observer : public QObject {
public:
    using Callback = std::function<void(State)>;
    explicit Observer(QObject *parent = nullptr) : QObject(parent) {}
    ~Observer() override { stop(); }

    // Install the callback before sampling. A false return leaves no watcher;
    // callers must treat the state as unknown, not as disconnected.
    bool start(const QString &udcStatePath, const QString &powerOnlinePath, Callback callback) {
        stop();
        if (!callback || !udcStatePath.startsWith('/') || !powerOnlinePath.startsWith('/')) return false;
        fd_ = ::open(QFile::encodeName(udcStatePath).constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd_ < 0) return false;
        const auto powerDevice = QFileInfo(powerOnlinePath).canonicalPath();
        if (!powerDevice.startsWith("/sys/")) { stop(); return false; }
        powerDevPath_ = QFile::encodeName(powerDevice.mid(4));
        eventFd_ = ::socket(AF_NETLINK, SOCK_DGRAM | SOCK_NONBLOCK | SOCK_CLOEXEC, NETLINK_KOBJECT_UEVENT);
        sockaddr_nl address{};
        address.nl_family = AF_NETLINK;
        address.nl_groups = 1;
        if (eventFd_ < 0 || ::bind(eventFd_, reinterpret_cast<sockaddr *>(&address), sizeof(address)) < 0) {
            stop();
            return false;
        }
        powerPath_ = powerOnlinePath;
        callback_ = std::move(callback);
        notifier_ = new QSocketNotifier(fd_, QSocketNotifier::Exception, this);
        QObject::connect(notifier_, &QSocketNotifier::activated, this, [this] { publish(); });
        powerNotifier_ = new QSocketNotifier(eventFd_, QSocketNotifier::Read, this);
        QObject::connect(powerNotifier_, &QSocketNotifier::activated, this, [this] { readPowerEvents(); });
        publish();
        return true;
    }
    void stop() {
        delete notifier_;
        notifier_ = nullptr;
        delete powerNotifier_;
        powerNotifier_ = nullptr;
        if (fd_ >= 0) ::close(fd_);
        if (eventFd_ >= 0) ::close(eventFd_);
        fd_ = -1;
        eventFd_ = -1;
        callback_ = {};
        state_ = State::Unknown;
        published_ = false;
    }
    State state() const { return state_; }

private:
    void readPowerEvents() {
        char buffer[8192];
        for (int i = 0; i < 32; ++i) {
            const auto count = ::recv(eventFd_, buffer, sizeof(buffer), MSG_DONTWAIT);
            if (count <= 0) break;
            const auto fields = QByteArray(buffer, int(count)).split('\0');
            if (fields.contains("SUBSYSTEM=power_supply") && fields.contains("DEVPATH=" + powerDevPath_)) publish();
        }
    }
    void publish() {
        char buffer[128];
        State next = State::Unknown;
        if (::lseek(fd_, 0, SEEK_SET) >= 0) {
            const auto count = ::read(fd_, buffer, sizeof(buffer));
            const auto raw = count > 0 ? QByteArray(buffer, int(count)).trimmed() : QByteArray();
            QFile power(powerPath_);
            if (power.open(QIODevice::ReadOnly)) {
                const auto online = power.readAll().trimmed();
                if (raw == "configured" && online == "1") next = State::Connected;
                else if (raw == "not attached" && online == "0") next = State::Disconnected;
            }
        }
        if (!published_ || next != state_) {
            state_ = next;
            published_ = true;
            callback_(next);
        }
    }
    int fd_ = -1;
    int eventFd_ = -1;
    QSocketNotifier *notifier_ = nullptr;
    QSocketNotifier *powerNotifier_ = nullptr;
    QString powerPath_;
    QByteArray powerDevPath_;
    Callback callback_;
    State state_ = State::Unknown;
    bool published_ = false;
};
}
