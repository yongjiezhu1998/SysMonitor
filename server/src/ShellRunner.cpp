#include "ShellRunner.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <memory>

namespace sysmon {

std::string ShellRunner::run(const std::string &command, int maxBytes)
{
    std::string cmd = command + " 2>&1";
    std::unique_ptr<FILE, decltype(&pclose)> pipe(popen(cmd.c_str(), "r"), pclose);
    if (!pipe)
        return "(sysmon) popen failed";

    std::string out;
    std::array<char, 4096> buf{};
    while (out.size() < static_cast<size_t>(maxBytes)) {
        const size_t room = static_cast<size_t>(maxBytes) - out.size();
        const size_t n = std::min(room, buf.size());
        const size_t r = fread(buf.data(), 1, n, pipe.get());
        if (r == 0)
            break;
        out.append(buf.data(), r);
    }
    return out;
}

} // namespace sysmon
