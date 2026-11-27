# AIM 2627 C++ OOP Coursework 02

仓库拣货机器人任务分配系统。全部任务规格见 [Problem.pdf](Problem.pdf)，本 README 只负责本地启动。

```bash
cmake -S . -B build
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
./build/debug_task
```

## 修改范围

- 可以修改：`include/`、`src/`、`README.md`、`docs/`。
- 不要修改：`tests/`、`tools/`、`.github/`、`CMakeLists.txt`、`Problem.pdf`。
- `src/debug/main.cpp` 是 Q4 的独立调试任务；不要通过绕开缺陷的输出方式得分。

## ROS 2 演示

ROS 2 部分在 `ros2_ws/` 中独立构建，复用 `include/` 和 `src/` 的核心实现。课程使用 ROS 2 Jazzy，演示不依赖硬件。命令见题面 Q2。

## 文档交付

在 `docs/README.md` 和 `docs/DESIGN.md` 中完成 Q5。初始文件只是提示骨架，正式要求以题面为准。

## Agent 会话归档

允许并鼓励合理使用 AI 辅助开发，但必须保留可核对的过程记录。参照 Python CW 与 C++ Assessment 01，本作业使用 Agent Session Commit（AgentLedger）v0.1.5。

在个人学生仓库根目录配置，不要在教师完整目录或其他项目中安装：

```bash
python -m venv .venv-agent-session-commit
source .venv-agent-session-commit/bin/activate
python -m pip install --index-url https://pypi.org/simple 'agent-session-commit[pre-commit]==0.1.5'
agent-session-commit install --pre-commit
agent-session-commit status
```

每次正常 `git commit` 后，post-commit hook 会把新增 AI 会话打包到 `.agent-sessions/bundles/` 并 amend 到同一提交。`.agent-sessions/bundles/` 必须提交；`.agent-sessions/source/` 与 `.venv-agent-session-commit/` 已忽略。没有使用 AI 时，在 README 末尾明确声明并提供开发记录。

提交前检查：

```bash
git rev-parse HEAD
git show --stat HEAD -- .agent-sessions/
```

## AI 使用与开发过程

本作业使用了 AI 辅助开发，工具为 **ZCode 编程助手**。

- **帮助范围**：解读题面和现有结构；实现 Q1 的库存、策略、调度、审计与输入处理；核验 Q3；修复 Q4 的 `LegacyDispatcher::submit`；在 ROS 2 Jazzy 中构建并验证 Q2；整理 Q5 文档和实际输出。
- **未采用的做法**：没有通过修改受限的测试、构建配置或题面来绕过检查，没有硬编码 Q2 的六条结果或 Q4 的目标输出，也没有删除失败路径来规避测试。
- **验证方式与结果**：执行了 `tools/check.sh`、`./build/public_tests`、`./build/core_demo`、`./build/debug_task` 和 `python3 tools/validate_structure.py`；公开检查通过，Q4 输出为 `S1 no 5 yes 0`。Q2 使用 `colcon build --symlink-install` 构建成功，两次 launch 均输出规定的六条结果并正常退出，另用 `ros2 topic echo /dispatch_results` 核对了消息体。可复现命令和实际输出见 `docs/README.md`，Q4 调试证据见 `docs/DESIGN.md`。
- **提交者复核**：AI 输出仍需由提交者理解并复核；最终提交前应从仓库根目录重新执行文档中的命令，并确认能够解释全部代码和状态转换。
- **会话归档位置**：AI 会话归档保存在 `.agent-sessions/bundles/`，由本文上方配置的 Agent Session Commit post-commit hook 在 Git 提交时生成并纳入提交。提交后必须实际核对，不能仅凭本声明认定归档已经存在：

  ```bash
  git rev-parse HEAD
  git show --stat HEAD -- .agent-sessions/
  source .venv-agent-session-commit/bin/activate
  agent-session-commit status
  ```

  若上述记录缺失或 hook 未生成归档，应在最终提交前如实补齐或说明原因。
