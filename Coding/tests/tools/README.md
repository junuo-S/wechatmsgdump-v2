# 测试辅助脚本

`Coding/tests/tools/` 放不依赖 C++ 构建的测试辅助脚本。它们最初是排查 UI 间距、
群聊正文前缀和 i18n 时写在 `build/tmp/` 下的一次性脚本，整合进仓库后统一改为
命令行参数驱动，便于长期复用。

> **隐私红线**：任何脚本都不得硬编码本机路径、wxid、联系人昵称或截图。
> 真实数据库、`build/` 下的截图（`ui-*.png`、`crop-*.png`）只在本机使用，
> 一律不入库；`.gitignore` 已忽略 `/build/`。仓库里的测试用 fixture 数据库。

## validate_ts.py

校验 Qt 翻译文件：源串必须是英文、每条消息都有译文、`%1`/`%2` 占位符一致、
报告 unfinished/obsolete。

```powershell
python Coding/tests/tools/validate_ts.py
python Coding/tests/tools/validate_ts.py Coding/msgui/i18n/msgui_zh_CN.ts --strict
```

CMake 在找到 Python 时会把它注册成 CTest 用例 `msgui_ts_validate`：

```powershell
ctest --test-dir build -R msgui_ts_validate --output-on-failure
```

新增或修改 `qsTr()` 后的流程：

```powershell
cmake --build build --config Debug --target msgui_lupdate   # 重新抽取英文源串
# 在 Coding/msgui/i18n/msgui_zh_CN.ts 里补中文译文（或复用旧的 translation）
cmake --build build --config Debug --target msgui           # lrelease 产出 bin/translation/msgui_zh_CN.qm
python Coding/tests/tools/validate_ts.py
```

## inspect_db.py

只读查看解密后的合并库，用于排查解析/展示问题。只打印账号 id 和原始正文，
不打印备注、昵称等展示信息。

```powershell
python Coding/tests/tools/inspect_db.py tables        --db $env:WECHATMSGDUMP_VIEW_DB
python Coding/tests/tools/inspect_db.py conversations --db $env:WECHATMSGDUMP_VIEW_DB --limit 12
python Coding/tests/tools/inspect_db.py row           --db $env:WECHATMSGDUMP_VIEW_DB --table Msg_xxx --local-id 113
python Coding/tests/tools/inspect_db.py body          --db $env:WECHATMSGDUMP_VIEW_DB --table Msg_xxx --local-id 113 --zstd-dll build-debug/output/bin/zstd.dll
python Coding/tests/tools/inspect_db.py prefixes      --db $env:WECHATMSGDUMP_VIEW_DB --table Msg_xxx --zstd-dll build-debug/output/bin/zstd.dll
python Coding/tests/tools/inspect_db.py senders       --db $env:WECHATMSGDUMP_VIEW_DB --table Msg_xxx
```

`conversations` 的顺序与界面会话列表一致，`--open-index` 可直接用它的下标。
压缩正文（zstd BLOB）需要 `--zstd-dll`，构建产物自带一份（Debug 在
`build-debug/output/bin`，Release 在 `build-release/output/bin`）。

## measure_ui.py

从 `msgui_smoke --screenshot` 的截图测量消息区左右留白，验证“左右间距相等”。
脚本自动找会话列表/聊天区分隔线与窗口右缘，再取消息区最左、最右内容像素。

```powershell
python Coding/tests/tools/measure_ui.py "$env:TEMP\\viewer.png" --dpr 1.75
python Coding/tests/tools/measure_ui.py shot.png --pane-left 696 --pane-right 2004
```

`--dpr` 只影响“逻辑像素”的换算与容差判定，不影响自动检测；检测失败时可用
`--pane-left/--pane-right` 指定边界。左右差超过 `--tolerance`（默认 1 逻辑像素）
时返回非零退出码，可以串进冒烟流程。

## ui_smoke.ps1

构建并运行 `msgui_smoke`（`Coding/tests/msgui/smoke.cpp`，加载 `msgui.dll` 后
转发参数给 `MsgMainExec`）。脚本会先清掉代理环境变量，避免 MSBuild 因
`HTTPS_PROXY`/`https_proxy` 同时存在而崩溃。

```powershell
# 纯自检（CI 用的就是这条）
./Coding/tests/tools/ui_smoke.ps1 -SelfTest

# 打开真实库里的第一个会话并截图
./Coding/tests/tools/ui_smoke.ps1 -Db $env:WECHATMSGDUMP_VIEW_DB -WaitReady -OpenFirst `
    -Screenshot "$env:TEMP\\viewer.png"

# 按会话下标/关键字打开
./Coding/tests/tools/ui_smoke.ps1 -Db $env:WECHATMSGDUMP_VIEW_DB -WaitReady -OpenIndex 7 -Screenshot "$env:TEMP\\viewer.png"
./Coding/tests/tools/ui_smoke.ps1 -Db $env:WECHATMSGDUMP_VIEW_DB -Search "keyword" -Screenshot "$env:TEMP\\search.png"

# 联系人页与通用人员卡片（--contact-index 用联系人列表下标，跳过分组标题）
./Coding/tests/tools/ui_smoke.ps1 -Db $env:WECHATMSGDUMP_VIEW_DB -WaitReady -Contacts -ContactIndex 1 -Screenshot "$env:TEMP\\contacts.png"
./Coding/tests/tools/ui_smoke.ps1 -Db $env:WECHATMSGDUMP_VIEW_DB -WaitReady -Person filehelper -Screenshot "$env:TEMP\\card.png"
```

真实库路径统一用环境变量 `WECHATMSGDUMP_VIEW_DB`（与
`tests/msgcore/view/view_real_integration_test.cpp` 的约定相同），不要把路径写进脚本。

截图必须写到**当前用户可写**的目录：某些以管理员身份启动的会话里 `$env:TEMP`
指向 `C:\WINDOWS\TEMP`，程序没有写权限，表现为“screenshot was not written”。
脚本默认从仓库根的 `build-debug` 找产物，可用 `-BuildDir` 指定其它构建目录。

## 未整合的内容

`build/` 下的 `*_probe/`（dll 搜索路径、入口点、hook 冻结、journal 排空、
reentrancy、restore guard 等）是针对已修复缺陷的一次性复现工程，依赖当时的
`junuobase` 内部实现与临时 decoy DLL，不属于常用测试，未迁入仓库。若将来需要
回归这些行为，应基于当前的 hook/decrypt 公共接口重写为 gtest 用例，而不是搬旧工程。
