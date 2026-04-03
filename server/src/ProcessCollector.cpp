#include "ProcessCollector.hpp"

#include <cstdlib>
#include <fstream>
#include <sstream>

#if defined(SYSMON_LINUX)
#include <csignal>
#include <dirent.h>
#include <sys/types.h>
#include <signal.h>
#include <unistd.h>
#endif

namespace sysmon {

namespace {

#if defined(SYSMON_LINUX)
bool readFile(const std::string &path, std::string &out)
{
    std::ifstream f(path);
    if (!f)
        return false;
    std::getline(f, out, '\0');
    if (out.empty() && f.good())
        std::getline(f, out);
    return true;
}

std::string parseCommFromStat(const std::string &stat)
{
    const auto rparen = stat.rfind(')');
    if (rparen == std::string::npos || rparen + 2 >= stat.size())
        return {};
    std::istringstream iss(stat.substr(rparen + 2));
    char state = 0;
    int ppid = 0;
    iss >> state >> ppid;
    // comm is first field in parentheses in first line
    const auto lp = stat.find('(');
    if (lp != std::string::npos && rparen > lp + 1)
        return stat.substr(lp + 1, rparen - lp - 1);
    return {};
}
#endif

} // namespace

nlohmann::json ProcessCollector::listProcesses()
{
    nlohmann::json arr = nlohmann::json::array();
#if defined(SYSMON_LINUX)
    DIR *dir = opendir("/proc");
    if (!dir)
        return arr;
    while (dirent *ent = readdir(dir)) {
        if (ent->d_type != DT_DIR)
            continue;
        std::string name(ent->d_name);
        if (name.empty() || name[0] < '0' || name[0] > '9')
            continue;
        int pid = std::atoi(name.c_str());
        if (pid <= 0)
            continue;

        std::string statLine;
        {
            std::ifstream f("/proc/" + name + "/stat");
            if (!f)
                continue;
            std::getline(f, statLine);
        }
        std::string cmdline;
        readFile("/proc/" + name + "/cmdline", cmdline);
        std::string comm;
        readFile("/proc/" + name + "/comm", comm);
        if (!comm.empty() && comm.back() == '\n')
            comm.pop_back();
        if (cmdline.empty())
            cmdline = comm.empty() ? parseCommFromStat(statLine) : comm;

        std::string rss;
        {
            std::ifstream f("/proc/" + name + "/status");
            std::string line;
            while (std::getline(f, line)) {
                if (line.rfind("VmRSS:", 0) == 0) {
                    rss = line;
                    break;
                }
            }
        }
        long rssKb = 0;
        if (!rss.empty()) {
            std::istringstream iss(rss);
            std::string key, unit;
            iss >> key >> rssKb >> unit;
        }

        nlohmann::json row;
        row["pid"] = pid;
        row["name"] = comm.empty() ? parseCommFromStat(statLine) : comm;
        row["cmdline"] = cmdline;
        row["rss_kb"] = rssKb;
        arr.push_back(row);
    }
    closedir(dir);
#endif
    return arr;
}

bool ProcessCollector::killProcess(int pid, int signal)
{
#if defined(SYSMON_LINUX)
    if (pid <= 0)
        return false;
    std::string path = "/proc/" + std::to_string(pid);
    if (access(path.c_str(), F_OK) != 0)
        return false;
    return ::kill(static_cast<pid_t>(pid), signal) == 0;
#else
    (void)pid;
    (void)signal;
    return false;
#endif
}

} // namespace sysmon
