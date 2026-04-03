#pragma once

#include "LogTailer.hpp"
#include "MetricsCollector.hpp"

#include <nlohmann/json.hpp>

#include <atomic>
#include <memory>
#include <mutex>
#include <thread>

namespace sysmon {

class ClientSession {
public:
    ClientSession(int fd, bool shellEnabled, std::shared_ptr<MetricsCollector> metrics);

    void run();

private:
    void sendJson_(const nlohmann::json &j);

    int fd_;
    bool shellEnabled_;
    std::shared_ptr<MetricsCollector> metrics_;
    std::mutex sendMutex_;

    std::atomic<bool> metricsStop_{false};
    std::thread metricsThread_;
    int metricsIntervalMs_ = 1000;

    LogTailer tailer_;
};

} // namespace sysmon
