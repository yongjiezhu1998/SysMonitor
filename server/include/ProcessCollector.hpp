#pragma once

#include <nlohmann/json.hpp>

namespace sysmon {

class ProcessCollector {
public:
    static nlohmann::json listProcesses();
    static bool killProcess(int pid, int signal);
};

} // namespace sysmon
