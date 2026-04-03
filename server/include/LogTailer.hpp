#pragma once

#include <atomic>
#include <functional>
#include <string>
#include <thread>

namespace sysmon {

class LogTailer {
public:
    using LineCallback = std::function<void(const std::string &line)>;

    LogTailer();
    ~LogTailer();

    void start(const std::string &source, const std::string &path, LineCallback cb);
    void stop();

private:
    void run_(std::string source, std::string path);

    std::atomic<bool> running_{false};
    std::thread worker_;
    LineCallback cb_;
};

} // namespace sysmon
