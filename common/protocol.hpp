#pragma once

/**
 * SysMon 应用层协议约定（JSON 字段名与 cmd/type 字面值）。
 * 帧格式：4 字节大端无符号长度 + UTF-8 JSON 对象。
 */

namespace sysmon::protocol {

inline constexpr int kDefaultPort = 9753;

// 客户端 -> 服务端
inline constexpr auto kCmdHandshake = "handshake";
inline constexpr auto kCmdGetMetrics = "get_metrics";
inline constexpr auto kCmdSubscribeMetrics = "subscribe_metrics";
inline constexpr auto kCmdUnsubscribeMetrics = "unsubscribe_metrics";
inline constexpr auto kCmdListProcesses = "list_processes";
inline constexpr auto kCmdKillProcess = "kill_process";
inline constexpr auto kCmdTailLogs = "tail_logs";
inline constexpr auto kCmdStopTailLogs = "stop_tail_logs";
inline constexpr auto kCmdExecShell = "exec_shell";

// 服务端 -> 客户端
inline constexpr auto kTypeHandshake = "handshake";
inline constexpr auto kTypeMetrics = "metrics";
inline constexpr auto kTypeProcesses = "processes";
inline constexpr auto kTypeLogLine = "log_line";
inline constexpr auto kTypeOk = "ok";
inline constexpr auto kTypeError = "error";
inline constexpr auto kTypeShellOutput = "shell_output";

// JSON 键
inline constexpr auto kKeyCmd = "cmd";
inline constexpr auto kKeyType = "type";
inline constexpr auto kKeyVersion = "version";
inline constexpr auto kKeyIntervalMs = "interval_ms";
inline constexpr auto kKeyPid = "pid";
inline constexpr auto kKeySignal = "signal";
inline constexpr auto kKeySource = "source";       // "journal" | "file"
inline constexpr auto kKeyPath = "path";
inline constexpr auto kKeyShellCommand = "command";
inline constexpr auto kKeyMessage = "message";
inline constexpr auto kKeyShellEnabled = "shell_enabled";

} // namespace sysmon::protocol
