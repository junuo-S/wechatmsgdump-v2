# msgui 界面测试

分三层，互不依赖：

1. `smoke.cpp` —— 极薄的启动器：加载 `msgui.dll` 并调用导出的 `MsgMainExec`，
   参数由 `Coding/msgui/src/main.cpp` 解析；CTest 里以 `--self-test` 离屏渲染。
2. `qml/` —— Qt Quick Test 用例，直接 import 生产 QML（`../../../msgui/resource/qml/...`），
   验证通用人员卡片与联系人详情面板的字段拼装、按钮门控和对外信号。
3. `window/` —— Windows 平台的真实窗口测试（非离屏），覆盖最大化 → 最小化 →
   任务栏恢复的窗口状态往返，以及 `JWindowController` 的空窗口、窗口替换与销毁隔离。

```powershell
# CTest：冒烟 + QML 组件测试（离屏）+ 窗口状态测试（真实 Windows 平台）
ctest --test-dir build-debug -R msgui --output-on-failure

# 单独跑 QML 用例（可加 -functions 只列用例名）
build-debug/output/bin/msgui_qml_tests.exe -input Coding/tests/msgui/qml/test_analytics.qml

# 打开真实库并截图，详细参数见 ../tools/README.md 的 ui_smoke.ps1
./Coding/tests/tools/ui_smoke.ps1 -Db $env:WECHATMSGDUMP_VIEW_DB -WaitReady -OpenFirst -Screenshot "$env:TEMP\\viewer.png"
```

- QML 用例只喂纯数据（`view.personInfo()` 的返回结构），不连数据库；数据库行为由
  `msgcore_tests` 覆盖，避免同一逻辑重复实现两遍。
- 用例通过 `objectName` 定位控件（`openConversationButton`、`profileOpenButton` 等），
  这些 `objectName` 同时是界面的稳定标识，不是测试专用分支。
- 真实数据库路径只用环境变量 `WECHATMSGDUMP_VIEW_DB` 传入；截图与数据库都在
  `build/` 或临时目录下，不入库。
