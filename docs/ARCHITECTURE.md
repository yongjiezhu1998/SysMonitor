# SysMon 架构设计

## 1. 目标与范围

| 模块 | 职责 |
|------|------|
| **sysmon-server** | 仅在 Linux 运行；采集 CPU/内存/磁盘/网络；进程列表与信号；日志流；可选 Shell |
| **sysmon-client** | Windows / Linux / macOS；连接服务端；展示实时与短期历史曲线；操作进程与日志 |

## 2. 通信模型

- **传输**：TCP 长连接，应用层 **4 字节大端长度 + UTF-8 JSON** 一帧一消息，便于调试与扩展。
- **方向**：客户端发起请求；服务端对 `subscribe_metrics` 等可 **异步推送**（同连接上多帧响应）。
- **演进**：字段向后兼容；新增 `cmd` 与 `type` 不影响旧客户端。

### 2.1 消息类型（摘要）

| cmd / type | 说明 |
|------------|------|
| `handshake` | 版本与能力协商（含 `shell_enabled`） |
| `get_metrics` / `metrics` | 单次快照 |
| `subscribe_metrics` / `metrics`（周期） | 服务端按间隔推送 |
| `list_processes` / `processes` | 进程列表 |
| `kill_process` / `ok` / `error` | 发信号终止 |
| `tail_logs` / `log_line` | 日志行流（可多条） |
| `exec_shell` / `shell_output` | 可选，需服务端启用 |

JSON 字段定义见 `common/protocol.hpp` 注释与实现中的序列化。

## 3. 服务端设计

### 3.1 采集

- **CPU**：两次读取 `/proc/stat` 计算 idle 与 total 差分得到使用率。
- **内存**：`/proc/meminfo`（MemTotal、MemAvailable 等）。
- **磁盘**：`statvfs` 针对挂载点（默认可配置根分区）。
- **网络**：`/proc/net/dev` 两次采样差分得到速率。

### 3.2 进程

- 扫描 `/proc/[pid]/` 读取 `stat`、`status`、`cmdline`；`kill` 使用 `kill()`。

### 3.3 日志

- 优先 `journalctl -f -n` 子进程读 stdout；不可用时回退 `tail -F` 指定文件。

### 3.4 远程 Shell（可选）

- 默认关闭；`--enable-shell` 开启。
- 建议后续增强：`fork` + `exec` + `pty`，或仅允许白名单命令；与审计日志绑定。

## 4. 客户端设计

- **连接**：`QTcpSocket`；解析长度前缀帧；`QJsonDocument` 解析。
- **实时指标**：定时请求或订阅后由 `QTimer` 驱动 UI 更新。
- **历史趋势**：内存中环形缓冲（如最近 120 个点），自绘 `TrendWidget` 折线（可选后续换为 Qt Charts）。
- **进程表**：`QTableWidget` 或 `QTableView` + 模型；终止前确认对话框。
- **日志**：`QPlainTextEdit` 追加文本，限制最大行数防止内存膨胀。

## 5. 安全与部署

| 层级 | 建议 |
|------|------|
| 网络 | 内网、防火墙仅开放监控端口；或仅 localhost + SSH 端口转发 |
| 传输 | 生产使用 TLS（可在外层用 stunnel/nginx stream 或后续内置 OpenSSL） |
| 认证 | 共享密钥、客户端证书或 OAuth 设备流（后续迭代） |
| 服务端进程 | 非 root；capabilities 按需；日志目录只读挂载 |

## 6. 目录结构

```
SysMon/
├── CMakeLists.txt
├── common/
│   └── protocol.hpp          # 命令字与 JSON 键约定
├── server/
│   ├── CMakeLists.txt
│   └── src/                  # main、会话、采集、日志、可选 shell
├── client/
│   ├── CMakeLists.txt
│   └── src/                  # 主窗口、连接、各 Tab、图表
└── docs/
    └── ARCHITECTURE.md
```

## 7. 后续迭代

- TLS + 令牌认证；服务端配置热加载。
- 持久化历史（SQLite / 时序库）与告警规则。
- 多主机仪表盘与 Agent 自动发现。
