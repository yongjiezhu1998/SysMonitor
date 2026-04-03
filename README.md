# SysMon

跨平台远程系统监控工具：在 Linux 目标机运行采集服务（`sysmon-server`），使用 Qt 图形客户端（`sysmon-client`）实时查看性能、进程、日志，并可选启用远程 Shell。

## 架构概览

```
┌─────────────────────┐         TCP + JSON          ┌──────────────────────┐
│   sysmon-client     │ ◄──────────────────────────► │   sysmon-server      │
│   (Qt6, 跨平台)      │   长度前缀帧 / 可选 TLS      │   (Linux, 仅服务端)   │
└─────────────────────┘                             └──────────────────────┘
        │                                                        │
        │  本地趋势缓存、图表                                       │  /proc, sysfs,
        │  进程/日志 UI                                           │  journalctl, kill 等
        └────────────────────────────────────────────────────────┘
```

详细设计见 [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)。

## 构建

### 依赖

- CMake 3.20+
- Qt6（Core, Widgets, Network）
- C++17 编译器
- Linux 上构建服务端：无额外运行时依赖（可选：`nlohmann_json` 由 CMake 自动拉取）

### 命令

```bash
cd /path/to/SysMon
cmake -B build -DCMAKE_PREFIX_PATH=/path/to/Qt/6.x/gcc_64
cmake --build build
```

产物：`build/server/sysmon-server`，`build/client/sysmon-client`。

### 运行

```bash
# 目标 Linux 主机
./build/server/sysmon-server --listen 0.0.0.0 --port 9753

# 客户端（可在本机或其它机器）
./build/client/sysmon-client
```

首次连接在客户端填写主机与端口。可选：`--enable-shell` 仅在受控环境开启远程命令执行。

## 安全说明

- 默认**无加密、无认证**，仅适用于内网或 VPN；生产环境应前置 **TLS + 令牌/证书** 或 SSH 隧道。
- `exec_shell` 类能力默认关闭，启用前请评估审计与最小权限（专用用户、cgroup、命令白名单）。

## 许可证

项目骨架可按需补充许可证文件。