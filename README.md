# wechatmsgdump-v2

Windows 微信聊天记录本地备份工具：定位运行中的微信，取出数据库密钥，解密并合并为一份可直接查阅的 SQLite 库。

C++20 + Qt 6，界面与核心通过 COM 接口解耦，同时支持微信 3.x 与 4.x 两套完全不同的加密体系。

## 能做什么

- **一键解密**：自动识别微信进程、安装路径、账号与数据目录，无需手工填路径。
- **双体系支持**：3.x 从 `WeChatWin.dll` 内存读密钥；4.x 短时注入 hook，抓取每库独立的 AES 密钥。
- **解密 + 合并**：逐库解密（含 `-wal` 最新页），合并为 `merged_db.db`。
- **聊天记录查阅**：会话/联系人列表、消息分页、当前会话与全库搜索、群成员、头像、气泡详情。
- **人员信息**：左栏展示本账号头像；点击任意头像弹出通用人员卡片，联系人页选中后右侧展示详情并可跳转会话。
- **聊天统计**：独立统计页展示消息量、发送/接收、活跃天数、每日趋势、时段分布、消息类型、高频词与最活跃会话，可按全部会话/选中会话统计（会话通过可反复打开的多选浮层选择），并支持全部时间、30 天、90 天、1 年与弹出式日历的自定义时间范围。
- **可自动化**：`msgui.dll` 支持 `--db`、`--open-first`、`--contacts`、`--contact-index`、`--person`、`--search`、`--screenshot`、`--self-test`、`--analytics`、`--analytics-scope`、`--analytics-talker`、`--analytics-days`、`--analytics-json`、`--analytics-view` 等参数。

## 微信版本支持

| 体系 | 支持版本 | 取密钥方式 | 解密实现 |
| --- | --- | --- | --- |
| 微信 3.x | 3.2.1.154 – 3.9.12.57（`offsetv3.json` 共 67 个版本） | 读 `WeChatWin.dll` 中 `secretkey` 偏移 | SQLCipher 3：PBKDF2-HMAC-SHA1 64000 轮 |
| 微信 4.x | 4.2.0.13、4.2.1.11（`offsetv4.json`） | 注入后 hook `AES_set_encrypt_key` | SQLCipher 4：raw key + WAL 页合并 |

- 两套判定方式：解密侧按进程文件版本匹配偏移表；查阅侧按库结构判版本（`MSG` 表为 3.x，`SessionTable` + `Msg_*` 为 4.x）。
- **新增版本只需改配置**：3.x 在 `offsetv3.json` 补 `secretkey` 等偏移；4.x 在 `offsetv4.json` 补 `aes_set_encrypt_key` 的 RVA（可选 14 字节 `prologue` 校验），不必改代码。
- 4.x 密钥只在打开库的瞬间出现、不驻留内存，且每个库各不相同；微信启动时不打开的库抓不到（见“已知限制”）。

## 目录介绍

```text
Coding/
├─ app/          # wechatmsgdump.exe：WinMain + 管理员清单，加载 msgui.dll
├─ msgui/        # msgui.dll：QML 界面、JDecryptController/JViewerController 桥接、头像 Provider、i18n
├─ msgcore/      # msgcore.dll：核心 —— decrypt（解密）与 view（查阅）两大子系统
│  ├─ decrypt/   #   环境定位、进程读取、注入、hook、密钥匹配、解密、WAL、合并
│  ├─ view/      #   库定位、Schema 探测、3.9/4.x 解析器、消息解码、数据集
│  ├─ core/      #   应用对象、事件、COM 入口
│  └─ resource/configs/  # offsetv3.json / offsetv4.json / capture.json
├─ wechathook/   # wechathook.dll：注入微信，hook AES_set_encrypt_key，按管道协议回传密钥
├─ cpp_hook_demo/ # 独立 hook/注入演示：wechat_keyhook.dll 与 wechat_inject.exe
├─ junuobase/    # 子模块：进程/注入/安全/文件/编码等基础设施
├─ junuolog/     # 进程单文件日志库
├─ cmake/        # 子模块：构建辅助函数与公共配置
├─ include/      # 跨模块公共接口（core/view/hook 协议）
├─ tests/        # 单元测试与真实库集成测试
└─ CMakeLists.txt / CMakePresets.json / vcpkg.json

docs/            # 微信 3.9/4.x 合库结构、4.2 解密结论（设计与踩坑记录）
py_tools/        # Python 研究脚本（抓 key、页解密、内存扫描的原型验证）
```

## 架构设计

### 模块框图

```mermaid
flowchart LR
    A["wechatmsgdump.exe<br/>WinMain · 管理员权限"] -->|MsgMainExec| U
    subgraph U["msgui.dll"]
        QML["QML：Main / DecryptPage / ViewerPage"]
        BR["JDecryptController / JViewerController<br/>Qt 属性与信号"]
        QM["JCoreModule<br/>QLibrary + GetCoreEntry"]
        QML --> BR
        QM -.->|注入 COM 接口| BR
    end
    subgraph C["msgcore.dll"]
        CE["JCoreEntry<br/>唯一入口 IJCoreEntry"]
        APP["JCoreApplication<br/>IJCoreApplication"]
        DM["解密管理<br/>JWeChatDBDecryptManager"]
        PL["流水线 JPipeline"]
        VM["查阅管理<br/>JWeChatDBViewManager"]
        VD["视图数据层<br/>JViewDataset + JParserV3/V4"]
        VP["视图展示器<br/>JViewPresenter"]
        CE --> APP
        APP --> DM
        APP --> VM
        APP --> VP
        DM --> PL
        VM --> VD
    end
    HK["wechathook.dll<br/>注入 Weixin.exe"]
    WX[("微信进程<br/>WeChat.exe / Weixin.exe")]
    SRC[("加密库<br/>Msg / db_storage")]
    OUT[("merged_db.db")]
    LIB[["junuobase · junuolog · Qt6 · OpenSSL · lz4 · zstd"]]

    QM -->|QLibrary 动态加载| CE
    BR -->|COM| DM
    BR -->|COM| VM
    BR -->|COM| VP
    PL -->|3.x 读密钥| WX
    PL -->|4.x 注入| HK
    HK -.->|写入密钥日志| PL
    HK -.->|运行于| WX
    PL -->|解密| SRC
    PL -->|合并| OUT
    VD -->|只读打开| OUT
    C --- LIB
    U --- LIB
```

`msgui.dll` 不链接 `msgcore`：`JCoreModule` 通过 `QLibrary` 加载 `msgcore.dll`，解析唯一入口
`GetCoreEntry` 取得 `IJCoreEntry`，再经 `IJCoreApplication` 获取解密 manager、查阅 manager 与
视图 presenter。每次调用 `GetCoreEntry` 都返回独立的入口与应用实例，不共享全局单例。

### 解密流程类图

`JPipeline` 按版本分派两条策略：3.x “读内存取单 key”，4.x “注入抓全库 key”；之后复用同一套解密 + 合并流程。

```mermaid
classDiagram
    direction LR
    class IJWeChatDBDecryptManager {
        <<interface>>
        +startDecryptDataBase()
        +cancel()
    }
    class JWeChatDBDecryptManager
    class JPipeline {
        -JRunGate gate
        +startDecrypt()
        -startDecryptV3()
        -startDecryptV4()
    }
    class IWeChatProcessReader {
        <<interface>>
        +readKey()
    }
    class JWeChatProcessReaderV3
    class JWeChatProcessReaderV4
    class JHookCapture
    class JHookSession
    class JCaptureMonitor
    class HookDll {
        <<dll>>
        JAesHook
        JHookService
    }
    class IDatabaseKeyProvider {
        <<interface>>
        +keyFor()
    }
    class IWeChatDBDecryptor {
        <<interface>>
        +decryptFile()
    }
    class JWeChatDBDecryptorV3
    class JWeChatDBDecryptorV4
    class JWeChatDBMerger

    IJWeChatDBDecryptManager <|.. JWeChatDBDecryptManager
    JWeChatDBDecryptManager o-- JPipeline
    JPipeline --> IWeChatProcessReader : 3.x
    JPipeline --> JHookCapture : 4.x
    JHookCapture --> JHookSession
    JHookSession --> HookDll : 注入并下发 hook
    JHookCapture --> JCaptureMonitor : 轮询共享内存
    JHookCapture --> IDatabaseKeyProvider : 试解 page1 命中
    JPipeline --> IDatabaseKeyProvider
    JPipeline --> IWeChatDBDecryptor
    IWeChatDBDecryptor <|.. JWeChatDBDecryptorV3
    IWeChatDBDecryptor <|.. JWeChatDBDecryptorV4
    IWeChatProcessReader <|.. JWeChatProcessReaderV3
    IWeChatProcessReader <|.. JWeChatProcessReaderV4
    JPipeline --> JWeChatDBMerger
```

### 查阅流程类图

`JViewDataset` 负责“打开一次、探测一次、选定解析器”；`JDatabaseParser` 是模板方法基类，3.9 与 4.x 只实现取数与解码差异。

```mermaid
classDiagram
    direction LR
    class IJWeChatDBViewManager {
        <<interface>>
        +openDatabase()
        +loadMessages()
        +searchMessages()
    }
    class JWeChatDBViewManager
    class JViewLocator {
        <<utility>>
        +locate()
    }
    class JViewDataset
    class JSchemaProber {
        +probe()
    }
    class JParserFactory {
        <<factory>>
        +createInstance()
    }
    class JDatabaseParser {
        <<abstract>>
        +loadConversations()
        +loadMessages()
        +searchMessages()
    }
    class JParserV3
    class JParserV4
    class JSqliteConnection
    class JPayloadDecoder

    IJWeChatDBViewManager <|.. JWeChatDBViewManager
    JWeChatDBViewManager --> JViewLocator : 候选路径依次探测
    JWeChatDBViewManager o-- JViewDataset
    JViewDataset --> JSchemaProber : 按表结构判版本
    JViewDataset --> JParserFactory
    JParserFactory ..> JDatabaseParser : 按版本创建
    JDatabaseParser <|-- JParserV3
    JDatabaseParser <|-- JParserV4
    JDatabaseParser --> JSqliteConnection
    JParserV4 --> JPayloadDecoder : zstd / XML / 分片表
```

## 核心流程

**解密**（`msgcore/decrypt`）

1. 定位：读取微信进程句柄，解析版本、安装目录、数据目录与 `wxid`。
2. 取密钥：
   - 3.x：按 `offsetv3.json` 的 `secretkey` 偏移读 32 字节 → hex。
   - 4.x：注入 `wechathook.dll` → 创建命名共享内存与管道 → hook `AES_set_encrypt_key`，把每次 `(key, bits)` 写入日志 → 外层用 `page1` 试解筛出“能开库的 key”。
3. 解密：按页解密（3.x 4096/reserve 48，4.x 4096/reserve 80），校验 `page1` 特征，保留页尾保留区。
4. 合并：`-wal` 按页号覆盖回库镜像，再合并为 `merged_db.db`；密钥用后清零，不落盘。

**查阅**（`msgcore/view`）

1. 定位 `merged_db.db`：显式路径 → 解密结果目录 → 当前账号 → 最新账号 → 程序目录 → 当前目录。
2. `JSchemaProber` 通过表结构判定 3.9 / 4.x，`JParserFactory` 创建对应解析器。
3. 会话、联系人、群成员、消息分页、全库搜索全部走同一基类接口；4.x 额外处理 `Msg_<md5>` 分片表、`name2id` 发送者、zstd 解压与 `local_type` 位域。
4. 人员卡片与联系人详情共用 `JPersonInfoBuilder`：把联系人属性（备注/昵称/微信号/类型）与会话统计（消息数/最近时间）合并成一份视图数据，界面只负责渲染。

## 如何编译

**环境**：Windows 10/11 x64；Visual Studio 2022 或 2026（含 C++ 桌面工作负载）；CMake ≥ 3.22；Qt 6.12（msvc2022_64）；vcpkg；Git。

```powershell
git clone --recursive <本仓库地址>
cd wechatmsgdump-v2

$env:VCPKG_ROOT = "C:\vcpkg"                              # vcpkg 根目录
$env:QT_ROOT    = "C:\Qt\6.12.0\msvc2022_64"              # Qt 根目录

cmake -S Coding --preset debug                            # 配置到 build-debug（vcpkg 按 vcpkg.json 自动装依赖）
cmake --build --preset debug --parallel
ctest --preset debug

cmake -S Coding --preset release                          # 配置到 build-release
cmake --build --preset release --parallel
```

若用其它生成器，可手动配置：

```powershell
cmake -S Coding -B build-debug -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_BUILD_TYPE=Debug `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT\scripts\buildsystems\vcpkg.cmake" `
  -DCMAKE_PREFIX_PATH="$env:QT_ROOT" -DVCPKG_TARGET_TRIPLET=x64-windows
```

**产物**：Debug 输出到 `build-debug/output/bin`，Release 输出到 `build-release/output/bin` —— `wechatmsgdump.exe`、`msgcore.dll`、`msgui.dll`、`wechathook.dll`、`junuolog.dll`、Qt `sqldrivers/qsqlite.dll`；翻译文件在同目录的 `translation`。

主构建同时产出 `Coding/cpp_hook_demo` 的调试演示程序 `wechat_keyhook.dll` 与 `wechat_inject.exe`（仅用于学习 hook 思路，不参与产品流程），用法与设计说明见 [Coding/cpp_hook_demo/README.md](Coding/cpp_hook_demo/README.md)。

**运行**：程序清单要求管理员权限。3.x 需保持微信登录；4.x 请让微信停在登录窗口时开始解密，并在抓取过程中完成登录——密钥只在开库瞬间出现。

**输出**：`%LOCALAPPDATA%\wechatmsgdump\<wxid>\decrypted\` 下为逐库解密结果与 `merged_db.db`；日志在同级的 `logs\`，级别可用 `WECHATMSGDUMP_LOG_LEVEL` 覆盖。

## 已知限制

- 4.x 启动时不打开的 8 个库（`biz`、`fmessage_new`、`wa_contact_new`、`ilinkvoip`、`message_revoke`、`unsupportmsg`、`newtips`、`wcfinder`）抓不到密钥，需先触发对应功能后重新抓取。
- 4.x 的 `.kvdb` 尚未解析；手机号不在任何库内。
- 合并库不含媒体文件，图片/语音/视频/表情只能显示占位与引用信息。
- 密钥与微信版本强绑定；微信升级后若解密失败，先更新 `offsetv3.json` / `offsetv4.json`。

## 合规声明

本项目仅用于**本机、本人账号**的数据备份、迁移与取证研究。请勿用于未经授权的数据获取；使用产生的一切后果由使用者自行承担。
