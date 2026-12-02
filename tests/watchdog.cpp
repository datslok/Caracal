#include "watchdog.h"

#include <utility>

namespace test {

Watchdog::Watchdog(std::chrono::milliseconds limit, OnExpired onExpired)
    : limit(limit), onExpired(std::move(onExpired)), thread([this] { run(); }) {}

Watchdog::~Watchdog() {
    {
        std::lock_guard lock(mutex);
        stopping = true;
    }
    changed.notify_one();
    thread.join();
}

void Watchdog::watch(std::string name) {
    {
        std::lock_guard lock(mutex);
        watched = std::move(name);
        deadline = std::chrono::steady_clock::now() + limit;
    }
    changed.notify_one();
}

void Watchdog::rest() {
    {
        std::lock_guard lock(mutex);
        deadline.reset();
    }
    changed.notify_one();
}

void Watchdog::run() {
    std::unique_lock lock(mutex);
    while (!stopping) {
        if (!deadline) {
            changed.wait(lock);
            continue;
        }
        const auto due = *deadline;
        if (changed.wait_until(lock, due) == std::cv_status::no_timeout || deadline != due) {
            continue;
        }
        // Expired: reported once, outside the lock, so the callback may watch again.
        const std::string name = watched;
        deadline.reset();
        lock.unlock();
        onExpired(name);
        lock.lock();
    }
}

} // namespace test
