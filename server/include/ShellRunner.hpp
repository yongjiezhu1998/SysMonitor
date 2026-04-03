#pragma once

#include <string>

namespace sysmon {

class ShellRunner {
public:
    /** 同步执行，截断过长输出 */
    static std::string run(const std::string &command, int maxBytes = 65536);
};

} // namespace sysmon
