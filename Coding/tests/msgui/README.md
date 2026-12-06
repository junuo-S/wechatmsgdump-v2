# msgui 冒烟测试

`smoke.cpp` 是一个极薄的启动器：加载 `msgui.dll` 并调用导出的 `MsgMainExec`，
参数由 `Coding/msgui/src/main.cpp` 解析。

```powershell
# CTest 用例（--self-test，离屏渲染）
ctest --test-dir build -R msgui_smoke --output-on-failure

# 打开真实库并截图，详细参数见 ../tools/README.md 的 ui_smoke.ps1
./Coding/tests/tools/ui_smoke.ps1 -Db $env:WECHATMSGDUMP_VIEW_DB -WaitReady -OpenFirst -Screenshot "$env:TEMP\\viewer.png"
```

真实数据库路径只用环境变量 `WECHATMSGDUMP_VIEW_DB` 传入；截图与数据库都在
`build/` 或临时目录下，不入库。
