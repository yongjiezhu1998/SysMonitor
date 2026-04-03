#include "MetricsCollector.hpp"

#include <chrono>
#include <fstream>
#include <limits>
#include <map>
#include <sstream>
#include <sys/statvfs.h>

#if defined(SYSMON_LINUX)
#include <unistd.h>
#endif

namespace sysmon {

namespace {

bool readFirstLine(const std::string &path, std::string &out)
{
    std::ifstream f(path);
    if (!f)
        return false;
    std::getline(f, out);
    return true;
}

} // namespace

MetricsCollector::MetricsCollector() = default;

nlohmann::json MetricsCollector::snapshot()
{
    const int64_t nowMs = static_cast<int64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count());
    nlohmann::json j;
    j["ts_ms"] = nowMs;

#if defined(SYSMON_LINUX)
    std::string statLine;
    if (readFirstLine("/proc/stat", statLine)) {
        std::istringstream iss(statLine);
        std::string cpuLabel;
        iss >> cpuLabel;
        unsigned long long user = 0, nice = 0, system = 0, idle = 0, iowait = 0, irq = 0, softirq = 0,
                       steal = 0, guest = 0, guestNice = 0;
        iss >> user >> nice >> system >> idle >> iowait >> irq >> softirq >> steal >> guest >> guestNice;
        const unsigned long long idleAll = idle + iowait;
        const unsigned long long nonIdle = user + nice + system + irq + softirq + steal;
        const unsigned long long total = idleAll + nonIdle;
        double cpuPct = 0.0;
        if (cpuPrimed_ && total > prevTotal_) {
            const unsigned long long id = idleAll - prevIdle_;
            const unsigned long long tot = total - prevTotal_;
            if (tot > 0)
                cpuPct = 100.0 * static_cast<double>(tot - id) / static_cast<double>(tot);
        }
        prevIdle_ = idleAll;
        prevTotal_ = total;
        cpuPrimed_ = true;
        j["cpu_percent"] = cpuPct;
    } else {
        j["cpu_percent"] = nullptr;
    }

    std::ifstream mem("/proc/meminfo");
    if (mem) {
        std::string name;
        unsigned long kb = 0;
        unsigned long memTotalKb = 0, memAvailKb = 0;
        while (mem >> name >> kb) {
            if (name == "MemTotal:")
                memTotalKb = kb;
            else if (name == "MemAvailable:")
                memAvailKb = kb;
            mem.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
        }
        if (memTotalKb > 0) {
            j["memory_total_mb"] = static_cast<double>(memTotalKb) / 1024.0;
            j["memory_used_mb"] = static_cast<double>(memTotalKb - memAvailKb) / 1024.0;
            j["memory_percent"] = 100.0 * static_cast<double>(memTotalKb - memAvailKb)
                                  / static_cast<double>(memTotalKb);
        }
    }

    struct statvfs sv {};
    if (statvfs("/", &sv) == 0) {
        const unsigned long long total = static_cast<unsigned long long>(sv.f_blocks) * sv.f_frsize;
        const unsigned long long free = static_cast<unsigned long long>(sv.f_bavail) * sv.f_frsize;
        j["disk_total_gb"] = static_cast<double>(total) / (1024.0 * 1024.0 * 1024.0);
        j["disk_used_gb"] = static_cast<double>(total - free) / (1024.0 * 1024.0 * 1024.0);
        if (total > 0)
            j["disk_percent"] = 100.0 * static_cast<double>(total - free) / static_cast<double>(total);
    }

    std::map<std::string, NetDev> curNet;
    std::ifstream nd("/proc/net/dev");
    if (nd) {
        std::string line;
        std::getline(nd, line);
        std::getline(nd, line);
        while (std::getline(nd, line)) {
            const auto colon = line.find(':');
            if (colon == std::string::npos)
                continue;
            std::string ifname = line.substr(0, colon);
            ifname.erase(0, ifname.find_first_not_of(" \t"));
            if (ifname == "lo")
                continue;
            std::istringstream iss(line.substr(colon + 1));
            unsigned long long rx = 0, rxErr = 0, rxDrop = 0, rxFifo = 0, rxFrame = 0, rxComp = 0,
                               rxMulti = 0;
            unsigned long long tx = 0, txErr = 0, txDrop = 0, txFifo = 0, txColl = 0, txCarrier = 0,
                               txComp = 0;
            iss >> rx >> rxErr >> rxDrop >> rxFifo >> rxFrame >> rxComp >> rxMulti >> tx >> txErr >> txDrop
                >> txFifo >> txColl >> txCarrier >> txComp;
            curNet[ifname] = NetDev{rx, tx};
        }
    }

    double rxMbps = 0.0, txMbps = 0.0;
    if (netPrimed_ && prevTsMs_ > 0) {
        const double dtSec = static_cast<double>(nowMs - prevTsMs_) / 1000.0;
        if (dtSec > 1e-6) {
            unsigned long long dRx = 0, dTx = 0;
            for (const auto &kv : curNet) {
                auto it = prevNet_.find(kv.first);
                if (it != prevNet_.end()) {
                    if (kv.second.rx >= it->second.rx)
                        dRx += kv.second.rx - it->second.rx;
                    if (kv.second.tx >= it->second.tx)
                        dTx += kv.second.tx - it->second.tx;
                }
            }
            rxMbps = static_cast<double>(dRx) * 8.0 / (dtSec * 1.0e6);
            txMbps = static_cast<double>(dTx) * 8.0 / (dtSec * 1.0e6);
        }
    }
    prevNet_ = std::move(curNet);
    netPrimed_ = true;
    prevTsMs_ = nowMs;
    j["net_rx_mbps"] = rxMbps;
    j["net_tx_mbps"] = txMbps;
#else
    j["cpu_percent"] = 0.0;
    j["memory_percent"] = 0.0;
    j["disk_percent"] = 0.0;
    j["net_rx_mbps"] = 0.0;
    j["net_tx_mbps"] = 0.0;
#endif
    return j;
}

} // namespace sysmon
