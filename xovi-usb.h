#pragma once

// Read-only UDC observation. The caller supplies the actual device paths and
// owns the observer on its Qt event-loop thread; this never changes USB mode.
#include <QByteArray>
#include <QFile>
#include <QObject>
#include <QSocketNotifier>
#include <QString>
#include <functional>
#include <utility>
#include <fcntl.h>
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
        powerPath_ = powerOnlinePath;
        callback_ = std::move(callback);
        notifier_ = new QSocketNotifier(fd_, QSocketNotifier::Exception, this);
        QObject::connect(notifier_, &QSocketNotifier::activated, this, [this] { publish(); });
        publish();
        return true;
    }
    void stop() {
        delete notifier_;
        notifier_ = nullptr;
        if (fd_ >= 0) ::close(fd_);
        fd_ = -1;
        callback_ = {};
        state_ = State::Unknown;
        published_ = false;
    }
    State state() const { return state_; }

private:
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
    QSocketNotifier *notifier_ = nullptr;
    QString powerPath_;
    Callback callback_;
    State state_ = State::Unknown;
    bool published_ = false;
};
}
