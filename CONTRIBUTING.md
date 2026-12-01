# 贡献指南

感谢你对手办盒灯光项目的兴趣。本文说明参与方式、代码风格与提交流程。

## 参与方式

- **报告问题**：用 [Issue 模板](.github/ISSUE_TEMPLATE/bug_report.yml)，附固件版本、
  硬件版本、复现步骤与串口日志。
- **提建议**：新功能请先开 Issue 描述使用场景，避免方向不一致。
- **提交代码**：Fork → 建分支 → 提 PR。拼写、注释、文档类小修可直接提 PR。

## 开发流程

```bash
git clone https://github.com/yunye3128-creator/Figure-Box-Led.git
cd Figure-Box-Led
pio run                                   # 编译固件
```

改客户端（`mini-program/`，App 与小程序共用）时另需：

```bash
cd mini-program && npm ci && npm run build:mp-weixin
```

提交前确认：

1. `pio run` 通过，无新增编译错误；
2. 涉及硬件行为的改动，说明接线与实测现象（照片／视频更好）；
3. 不提交 `.pio/`、`compile_commands.json`、`node_modules/`、`dist/`、`*.bin`。

## 分支与提交信息

- 分支名：`feat/turntable-pwm`、`fix/sse-reconnect`、`docs/mini-program`
- 提交信息遵循 [Conventional Commits](https://www.conventionalcommits.org/zh-hans/)：

```
<type>(<scope>): <一句话说明>

<可选正文：为什么改、怎么验证>
```

`type`：`feat`、`fix`、`docs`、`refactor`、`perf`、`test`、`build`、`chore`；
`scope` 用模块名，如 `web`、`led`、`turntable`、`menu`、`state`、`mp`（小程序）。

## 代码风格

- C++ 以 [.clang-format](.clang-format) 为准：

  ```bash
  clang-format -i lib/BoxLedCore/src/*.cpp lib/BoxLedCore/include/*.h src/main.cpp
  ```

- 缩进 2 空格、指针左对齐、行宽 100；UTF-8 无 BOM、LF 换行（见 `.editorconfig`）。
- 标识符英文，注释中文；新增公共接口写 Doxygen 注释（`@brief`／`@param`／`@note`）。
- 硬件操作只放在 `Hal*` 类里，业务代码不要直接 `pinMode`／`digitalWrite`。
- 状态变更统一走 `StateManager` 并通过 `publish()` 通知，避免出现两份真相。

## 修改接口时

- 同步更新 [docs/api.md](docs/api.md)；
- 同步更新客户端 `mini-program/src/pages/index/index.vue` 的请求；
- 破坏性变更写入 [CHANGELOG.md](CHANGELOG.md) 的 `Changed` / `Removed` 段。

## 发版（维护者）

1. 更新 `CHANGELOG.md`，把 `Unreleased` 内容移到新版本号下；
2. 同步 `lib/BoxLedCore/library.json` 的 `version`；
3. 提交后打标签：`git tag -a v2.0.1 -m "v2.0.1" && git push --follow-tags`；
4. 标签会触发 Release 工作流，自动构建并把 `firmware.bin` 附到 Release。

## 行为准则

参与本项目即表示同意遵守 [行为准则](CODE_OF_CONDUCT.md)。
