#pragma once

#include <map>
#include <string>

#include <nlohmann/json.hpp>

namespace sysmon {

class MetricsCollector {
public:
    MetricsCollector();

    /** 单次快照：CPU%、内存、磁盘、网络速率（网络为相对上次快照的粗估 Mbps） */
    nlohmann::json snapshot();

private:
    unsigned long long prevIdle_ = 0;
    unsigned long long prevTotal_ = 0;
    bool cpuPrimed_ = false;

    struct NetDev {
        unsigned long long rx = 0;
        unsigned long long tx = 0;
    };
    std::map<std::string, NetDev> prevNet_;
    bool netPrimed_ = false;
    int64_t prevTsMs_ = 0;
};

} // namespace sysmon
