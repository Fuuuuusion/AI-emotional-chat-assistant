# AI 智能聊天助手（Qt 6 + TCP + LLM）

作业2：基于 Qt 6 的桌面端 AI 智能聊天助手。支持：

- TCP Socket 双端聊天（QTcpServer / QTcpSocket，JSON 帧协议）
- AI 大模型多轮对话（服务器代理 + SSE 流式输出，打字机效果）
- DeepSeek / 通义千问等 OpenAI 兼容 API，或本地 Ollama，或离线 Demo 模式
- 实时翻译、情感分析（emoji 标注）、智能回复建议（M4 阶段）
- SQLite 历史消息持久化（异步写入，多线程）

## 目录结构

```
chat-assistant/
├── CMakeLists.txt          # 两个 target：ChatServer / ChatClient
├── config.example.ini      # 配置模板（复制为 config.ini 后填写）
└── src/
    ├── common/             # 协议编解码、配置加载
    ├── server/             # 聊天服务器 + AI 代理（SSE）
    ├── client/             # 客户端网络封装、多轮对话会话
    ├── database/           # SQLite 持久化（异步写）
    └── ui/                 # 聊天界面
```

## 编译

```bat
set PATH=C:\Qt\6.11.1\mingw_64\bin;C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\Ninja;%PATH%
cd chat-assistant
C:\Qt\Tools\CMake_64\bin\cmake.exe -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
C:\Qt\Tools\CMake_64\bin\cmake.exe --build build
```

或用 Qt Creator 打开 `CMakeLists.txt`，选择 `Desktop Qt 6.11.1 MinGW 64-bit` 套件。

## 运行

1. 先启动服务器：`build\ChatServer.exe`（默认监听 8899 端口）
2. 再启动一个或多个客户端：`build\ChatClient.exe`
3. 输入昵称连接服务器，互相聊天；选择左侧"AI 助手"与 AI 多轮对话

AI 配置见 `config.example.ini`：默认 `demo` 模式无需密钥；配置 DeepSeek `api_key` 后即真实对话。

## 自检

```bat
build\ChatServer.exe --selftest
build\ChatClient.exe --selftest
```
