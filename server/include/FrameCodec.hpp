#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace sysmon {

// 4 字节大端长度 + payload
bool appendAndExtractFrames(std::vector<char> &buffer,
                            std::vector<std::string> &outFrames);

std::vector<char> encodeFrame(const std::string &jsonUtf8);

} // namespace sysmon
