#include "FrameCodec.hpp"

#include <arpa/inet.h>
#include <cstring>

namespace sysmon {

bool appendAndExtractFrames(std::vector<char> &buffer,
                            std::vector<std::string> &outFrames)
{
    while (buffer.size() >= 4) {
        uint32_t len = 0;
        std::memcpy(&len, buffer.data(), 4);
        len = ntohl(len);
        if (len > 64 * 1024 * 1024) {
            buffer.clear();
            return false;
        }
        if (buffer.size() < 4 + len)
            break;
        outFrames.emplace_back(buffer.begin() + 4, buffer.begin() + 4 + len);
        buffer.erase(buffer.begin(), buffer.begin() + 4 + len);
    }
    return true;
}

std::vector<char> encodeFrame(const std::string &jsonUtf8)
{
    uint32_t len = static_cast<uint32_t>(jsonUtf8.size());
    uint32_t nlen = htonl(len);
    std::vector<char> out(4 + jsonUtf8.size());
    std::memcpy(out.data(), &nlen, 4);
    std::memcpy(out.data() + 4, jsonUtf8.data(), jsonUtf8.size());
    return out;
}

} // namespace sysmon
