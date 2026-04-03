#include "LogTailer.hpp"

#include <array>
#include <cstdio>
#include <memory>
#include <stdexcept>

namespace sysmon {

LogTailer::LogTailer() = default;

LogTailer::~LogTailer()
{
    stop();
}

void LogTailer::start(const std::string &source, const std::string &path, LineCallback cb)
{
    stop();
    cb_ = std::move(cb);
    running_ = true;
    worker_ = std::thread(&LogTailer::run_, this, source, path);
}

void LogTailer::stop()
{
    running_ = false;
    if (worker_.joinable())
        worker_.join();
}

void LogTailer::run_(std::string source, std::string path)
{
    std::string cmd;
    if (source == "journal")
        cmd = "journalctl -f -n 100 --no-pager 2>/dev/null";
    else if (!path.empty())
        cmd = "tail -n 100 -F \"" + path + "\" 2>/dev/null";
    else
        cmd = "tail -n 100 -F /var/log/syslog 2>/dev/null";

    std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(cmd.c_str(), "r"), pclose);
    if (!pipe) {
        if (cb_)
            cb_("(sysmon) failed to start log tail");
        return;
    }

    std::array<char, 4096> buf{};
    std::string lineAccum;
    while (running_ && fgets(buf.data(), static_cast<int>(buf.size()), pipe.get())) {
        lineAccum += buf.data();
        while (true) {
            const auto nl = lineAccum.find('\n');
            if (nl == std::string::npos)
                break;
            std::string line = lineAccum.substr(0, nl);
            lineAccum.erase(0, nl + 1);
            if (cb_)
                cb_(line);
        }
    }
}

} // namespace sysmon
