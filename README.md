# ConsoleRead

通过 PID 读取其他 CMD/PowerShell 控制台的输出内容。

## 用法

```
consoleread.exe -pid <PID> [-head <N>] [-tail <N>] [-h]
```

| 参数 | 说明 |
|------|------|
| `-pid <PID>` | 目标进程 ID（必需） |
| `-head <N>` | 显示前 N 行 |
| `-tail <N>` | 显示最后 N 行 |
| `-h` | 显示帮助 |

## 示例

```bash
# 读取 PID 为 12345 的控制台最后 20 行
consoleread.exe -pid 12345 -tail 20

# 读取前 10 行
consoleread.exe -pid 12345 -head 10

# 读取全部内容
consoleread.exe -pid 12345
```

## 输出格式 (JSON)

```json
{
  "pid": 12345,
  "total_lines": 50,
  "displayed_lines": 20,
  "mode": "tail",
  "lines": [
    {"num": 31, "text": "hello world"},
    {"num": 32, "text": "..."}
  ]
}
```

## 错误处理

```json
{"error": "Process 12345 not found"}
```

