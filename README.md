# AI 情感智能聊天助手（Qt 6 + TCP + LLM）

一个基于 Qt 6 的桌面端 AI 智能聊天助手：既支持人与人之间的 TCP 双端聊天，
也支持与 LLM 大模型的多轮 AI 对话，并集成情感分析、实时翻译、智能回复建议等增强功能。

## 功能特性

- **双端聊天**：QTcpServer / QTcpSocket，JSON 帧协议（4 字节长度前缀 + UTF-8 JSON）
- **AI 多轮对话**：服务器代理大模型（DeepSeek / 通义千问等 OpenAI 兼容 API，或本地
  Ollama），支持 SSE 流式输出（打字机效果）与"重新生成"
- **消息持久化**：SQLite 存储历史消息（sessions / messages 两张表），异步写入不阻塞界面
- **Markdown 渲染**：标题、列表、代码块等；AI 消息与人类消息样式区分
- **情感分析 / 实时翻译 / 智能回复建议**：收到消息后一次 LLM 调用同时返回三样结果
- **头像系统**：6 个内置卡通头像 + 支持上传自定义头像；气泡尖角指向发言人
- **端到端加密**：人与人消息基于 Diffie-Hellman 密钥交换 + SHA-256 流加密，
  服务器只转发密文、无法解密（AI 对话经服务器代理保持明文）
- **无需 API Key 也能演示**：内置 demo 模式模拟流式输出

## 项目结构

```
chat-assistant/
├── CMakeLists.txt            # 两个目标：ChatServer / ChatClient
├── config.example.ini        # 配置模板（复制为 config.ini 后填写，密钥不入库）
├── resources.qrc             # 内置头像资源
├── src/
│   ├── common/               # 协议编解码、配置加载、控制台输出
│   ├── server/               # 聊天服务器 + AI 代理（SSE 流式）
│   ├── client/               # 客户端网络封装、多轮对话上下文
│   ├── database/             # SQLite 持久化（异步写入）
│   └── ui/                   # 聊天界面（气泡/头像/翻译侧边栏/回复建议）
├── docs/                     # 设计文档与使用说明
└── tools/                    # 端到端集成测试脚本
```

## 环境准备

- Qt 6.x（本项目使用 Qt 6.11.1 MinGW 64 位）
- CMake 3.21+ 与 Ninja
- （可选）DeepSeek API Key，或本地 Ollama

## 编译

方式一：用 Qt Creator 打开 `CMakeLists.txt`，选择 `Desktop Qt 6.11.1 MinGW 64-bit`
套件构建。

方式二：命令行

```bat
set PATH=C:\Qt\6.11.1\mingw_64\bin;C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\Ninja;%PATH%
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

## 运行

1. 启动服务器：双击 `build\ChatServer.exe`（或命令行运行），窗口显示
   "服务器已启动，监听端口 8899" 即就绪，**保持窗口开启**
2. 启动一个或多个客户端：双击 `build\ChatClient.exe`，填写服务器地址、
   端口（默认 8899）、昵称，并选择一个头像（或上传自定义头像）
3. 与在线用户聊天；点击左侧"AI 助手"开始多轮对话（逐字流式输出）

两台电脑联机时，客户端服务器地址填运行 ChatServer 那台机器的局域网 IP，
并放行防火墙 8899 端口。

## AI 配置

复制 `config.example.ini` 为 `config.ini`，按需修改 `[ai]` 段：

```ini
[ai]
provider=deepseek        ; deepseek | ollama | demo
base_url=https://api.deepseek.com/v1
model=deepseek-chat
api_key=sk-你的密钥       ; 从 platform.deepseek.com 申请
```

- `deepseek`：OpenAI 兼容云端 API（DeepSeek / 通义千问 compatible-mode 均可）
- `ollama`：本地模型，`base_url=http://localhost:11434`，需先安装 Ollama 并拉取模型
- `pollinations`：免 key 免费服务，零配置；免费层流式偶发不稳定
- `demo`：离线演示模式，无需任何配置

`config.ini` 已被 `.gitignore` 忽略，真实密钥不会提交到仓库。

### 免费 API 方案（实测 2026-08）

| 方案 | 费用 | 实测结果 | 说明 |
| --- | --- | --- | --- |
| 智谱 GLM-Flash | 永久免费 | 端点在线可直连 | 推荐：手机注册+实名即可，OpenAI 兼容，国内直连 |
| 通义千问 qwen-turbo | 新用户免费额度 | 端点在线可直连 | 阿里云百炼开通 |
| Pollinations | 免费免 key | 非流式可用，流式偶发 502 | 零配置，适合体验 |

## 端到端加密

登录时每个客户端生成一对 Diffie-Hellman 密钥：私钥保存在本地，公钥随登录
消息经服务器转发给对方。双方各自用"自己的私钥 + 对方的公钥"算出同一个
共享密钥，聊天消息用 SHA-256 流加密后发出——服务器只看到密文，拿不到
私钥，因此无法解密。AI 对话需要服务器读懂内容才能代理，保持明文传输。

说明：当前为演示级实现（64 位 DH），生产环境应升级为 X25519 + AES-256-GCM。

## 测试

```bat
build\ChatServer.exe --selftest     REM 协议编解码自检（6 项）
build\ChatClient.exe --selftest     REM 协议 / Markdown / SQLite 自检（3 项）
```

端到端集成测试（自动启动服务器，模拟两个客户端完成登录、消息路由、
AI 流式输出与情感分析，共 7 项）：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\integration_test.ps1
```

## 截图

运行截图见 `docs/screenshots/`。

## 致谢

- 内置头像图片来自 [DiceBear](https://www.dicebear.com/)（自由许可）
- AI 能力通过 OpenAI 兼容的 REST API 或本地 Ollama 提供
