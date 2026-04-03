#include "ClientSession.hpp"

#include "FrameCodec.hpp"
#include "ProcessCollector.hpp"
#include "ShellRunner.hpp"
#include "protocol.hpp"

#include <nlohmann/json.hpp>

#include <cstring>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>

namespace sysmon {

namespace {

bool sendAll(int fd, const void *buf, size_t len)
{
    const char *p = static_cast<const char *>(buf);
    size_t left = len;
    while (left > 0) {
        const ssize_t n = ::send(fd, p, left, MSG_NOSIGNAL);
        if (n <= 0)
            return false;
        p += static_cast<size_t>(n);
        left -= static_cast<size_t>(n);
    }
    return true;
}

ssize_t recvSome(int fd, void *buf, size_t len)
{
    return ::recv(fd, buf, len, 0);
}

} // namespace

ClientSession::ClientSession(int fd, bool shellEnabled, std::shared_ptr<MetricsCollector> metrics)
    : fd_(fd)
    , shellEnabled_(shellEnabled)
    , metrics_(std::move(metrics))
{
}

void ClientSession::sendJson_(const nlohmann::json &j)
{
    const std::string s = j.dump();
    auto frame = encodeFrame(s);
    std::lock_guard<std::mutex> lock(sendMutex_);
    sendAll(fd_, frame.data(), frame.size());
}

void ClientSession::run()
{
    std::vector<char> buf;
    buf.reserve(65536);
    std::vector<char> readChunk(8192);

    while (true) {
        const ssize_t n = recvSome(fd_, readChunk.data(), readChunk.size());
        if (n <= 0)
            break;
        buf.insert(buf.end(), readChunk.begin(), readChunk.begin() + n);

        std::vector<std::string> frames;
        if (!appendAndExtractFrames(buf, frames)) {
            break;
        }
        for (const auto &f : frames) {
            nlohmann::json msg;
            try {
                msg = nlohmann::json::parse(f);
            } catch (...) {
                nlohmann::json err;
                err[sysmon::protocol::kKeyType] = sysmon::protocol::kTypeError;
                err[sysmon::protocol::kKeyMessage] = "invalid json";
                sendJson_(err);
                continue;
            }

            const std::string cmd = msg.value(sysmon::protocol::kKeyCmd, "");
            if (cmd == sysmon::protocol::kCmdHandshake) {
                nlohmann::json out;
                out[sysmon::protocol::kKeyType] = sysmon::protocol::kTypeHandshake;
                out[sysmon::protocol::kKeyVersion] = 1;
                out[sysmon::protocol::kKeyShellEnabled] = shellEnabled_;
                sendJson_(out);
            } else if (cmd == sysmon::protocol::kCmdGetMetrics) {
                nlohmann::json out;
                out[sysmon::protocol::kKeyType] = sysmon::protocol::kTypeMetrics;
                out["data"] = metrics_->snapshot();
                sendJson_(out);
            } else if (cmd == sysmon::protocol::kCmdSubscribeMetrics) {
                metricsStop_ = true;
                if (metricsThread_.joinable())
                    metricsThread_.join();
                metricsStop_ = false;
                metricsIntervalMs_ = msg.value(sysmon::protocol::kKeyIntervalMs, 1000);
                if (metricsIntervalMs_ < 200)
                    metricsIntervalMs_ = 200;
                metricsThread_ = std::thread([this] {
                    while (!metricsStop_) {
                        nlohmann::json out;
                        out[sysmon::protocol::kKeyType] = sysmon::protocol::kTypeMetrics;
                        out["data"] = metrics_->snapshot();
                        sendJson_(out);
                        for (int i = 0; i < metricsIntervalMs_ && !metricsStop_; i += 50)
                            usleep(50 * 1000);
                    }
                });
            } else if (cmd == sysmon::protocol::kCmdUnsubscribeMetrics) {
                metricsStop_ = true;
                if (metricsThread_.joinable())
                    metricsThread_.join();
            } else if (cmd == sysmon::protocol::kCmdListProcesses) {
                nlohmann::json out;
                out[sysmon::protocol::kKeyType] = sysmon::protocol::kTypeProcesses;
                out["data"] = ProcessCollector::listProcesses();
                sendJson_(out);
            } else if (cmd == sysmon::protocol::kCmdKillProcess) {
                const int pid = msg.value(sysmon::protocol::kKeyPid, 0);
                const int sig = msg.value(sysmon::protocol::kKeySignal, 15);
                nlohmann::json out;
                if (ProcessCollector::killProcess(pid, sig)) {
                    out[sysmon::protocol::kKeyType] = sysmon::protocol::kTypeOk;
                } else {
                    out[sysmon::protocol::kKeyType] = sysmon::protocol::kTypeError;
                    out[sysmon::protocol::kKeyMessage] = "kill failed";
                }
                sendJson_(out);
            } else if (cmd == sysmon::protocol::kCmdTailLogs) {
                tailer_.stop();
                const std::string source = msg.value(sysmon::protocol::kKeySource, "journal");
                const std::string path = msg.value(sysmon::protocol::kKeyPath, "");
                tailer_.start(source, path, [this](const std::string &line) {
                    nlohmann::json out;
                    out[sysmon::protocol::kKeyType] = sysmon::protocol::kTypeLogLine;
                    out["line"] = line;
                    sendJson_(out);
                });
            } else if (cmd == sysmon::protocol::kCmdStopTailLogs) {
                tailer_.stop();
            } else if (cmd == sysmon::protocol::kCmdExecShell) {
                if (!shellEnabled_) {
                    nlohmann::json out;
                    out[sysmon::protocol::kKeyType] = sysmon::protocol::kTypeError;
                    out[sysmon::protocol::kKeyMessage] = "shell disabled on server";
                    sendJson_(out);
                } else {
                    const std::string command = msg.value(sysmon::protocol::kKeyShellCommand, "");
                    const std::string output = ShellRunner::run(command);
                    nlohmann::json out;
                    out[sysmon::protocol::kKeyType] = sysmon::protocol::kTypeShellOutput;
                    out["output"] = output;
                    sendJson_(out);
                }
            } else {
                nlohmann::json err;
                err[sysmon::protocol::kKeyType] = sysmon::protocol::kTypeError;
                err[sysmon::protocol::kKeyMessage] = "unknown cmd";
                sendJson_(err);
            }
        }
    }

    metricsStop_ = true;
    if (metricsThread_.joinable())
        metricsThread_.join();
    tailer_.stop();
    close(fd_);
}

} // namespace sysmon
