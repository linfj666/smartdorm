# 测试脚本

本目录包含可以重复执行的自动检查，完整的界面与回归测试记录见 `docs/测试记录.md`。

## sim_protocol_test.py

只依赖 Python 3 标准库，对独立模拟器 `device_simulator.exe` 的 TCP/JSON 协议做检查：

1. 先启动 `device_simulator.exe`（默认 `127.0.0.1:45454`）。
2. 在项目根目录执行：

```powershell
python tests\sim_protocol_test.py
```

预期输出：

```
PASS hello: 30 virtual devices
PASS unknown command -> error ack
PASS unknown device -> error ack
PASS invalid JSON ignored; simulator still answers get_status
ALL PROTOCOL CHECKS PASSED
```

脚本不会发送 `start_stream`/`stop_stream`，因此可与正在运行的主程序共存；如果主程序正在接收遥测，脚本会忽略遥测消息并只等待匹配的 ACK。
