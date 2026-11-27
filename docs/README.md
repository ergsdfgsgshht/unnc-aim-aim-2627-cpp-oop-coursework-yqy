# Operation and verification

本文记录仓库拣货机器人任务分配系统的实际构建、运行与验证方法。除特别说明外，所有命令均从仓库根目录执行。

## Build

### 环境

- C++17 编译器、CMake 3.16 或更高版本。
- Q1、Q3、Q4 只依赖 C++ 标准库。
- Q2 使用 Ubuntu 24.04 与 ROS 2 Jazzy，并需要 `colcon`；不依赖真实硬件、图形界面、数据库或外部网络服务。

### 一键检查

```bash
tools/check.sh
```

该脚本依次完成 CMake 配置、并行构建和 CTest。实际验证结果为：

```text
100% tests passed, 0 tests failed out of 2
```

两个测试目标分别为 `public_tests` 和 `debug_task`。

### 分步构建与本地验证

```bash
cmake -S . -B build
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
./build/public_tests
./build/core_demo
./build/debug_task
python3 tools/validate_structure.py
```

各命令的关键输出如下：

| 命令 | 实际输出或结果 |
|---|---|
| `ctest --test-dir build --output-on-failure` | `public_tests`、`debug_task` 均通过，2/2 |
| `./build/public_tests` | `PUBLIC 2/2`，退出码为 0 |
| `./build/core_demo` | `AIM OOP CW2 1.0`，退出码为 0 |
| `./build/debug_task` | `S1 no 5 yes 0`，退出码为 0 |
| `python3 tools/validate_structure.py` | `Structure OK` |

需要强制全量重编译时，可在仓库根目录执行：

```bash
cmake --build build --clean-first --parallel 4
ctest --test-dir build --output-on-failure
```

## Debug output

`debug_task` 对应 Q4 的独立旧控制器，不依赖 Q1 核心库。直接运行：

```bash
./build/debug_task
```

修复前的实际错误输出为：

```text
S1 no -1 yes 0
```

修复后的实际输出为：

```text
S1 no 5 yes 0
```

五个字段依次表示：首单分配站点 `S1`、第二单被拒绝、拒绝后 `S2` 库存保持 5、完成首单后的第三单被接受、`S1` 最终库存为 0。

缺陷根因、修复前后逻辑差异和边界验证记录见 [DESIGN.md](DESIGN.md#debugging-evidence)。

## ROS 2 demo

### 构建与启动

在 Ubuntu 24.04 + ROS 2 Jazzy 环境中，从仓库根目录依次执行：

```bash
source /opt/ros/jazzy/setup.bash
cd ros2_ws
colcon build --symlink-install
source install/setup.bash
ros2 launch warehouse_dispatch warehouse_demo.launch.py
cd ..
```

正常构建结果包含：

```text
Summary: 1 package finished
```

`ros2 launch` 会启动 `warehouse_simulator` 和 `warehouse_dispatcher`。模拟器每 300 ms 发布一条固定事件，调度节点复用核心源码处理事件并发布结果；收到 `WAIT 1` 并输出结果后，两个节点自动退出，launch 进程返回命令行。

### 输入与预期输出对照

下表同时列出了 `/warehouse_events` 输入、实际在 `/dispatch_results` 收到的输出，以及对应的状态变化。终端日志额外带有 ROS 时间戳和节点前缀，核心结果顺序与下表一致。

| 输入事件 | `/dispatch_results` 实际输出 | 状态变化 |
|---|---|---|
| `ORDER O1 SKU-A 1` | `ACCEPT O1 S1` | S1 库存 3→2，进入 busy，持有 O1 |
| `ORDER O2 SKU-A 1` | `ACCEPT O2 S2` | S2 库存 2→1，进入 busy，持有 O2 |
| `ORDER O3 SKU-A 2` | `REJECT O3` | 两站均 busy，无候选站；状态不变 |
| `COMPLETE O1` | `COMPLETE O1` | S1 回到 idle 并清空订单，库存保持 2 |
| `ORDER O4 SKU-A 3` | `REJECT O4` | S1 库存不足，S2 busy；状态不变 |
| `WAIT 1` | `WAITED 1` | 不修改仓库状态，随后自动退出 |

实际两次运行 launch 均按上述顺序输出六条核心结果，第二次另用 `ros2 topic echo /dispatch_results` 核对了话题消息体；launch 退出码为 0，未遗留 `warehouse_simulator` 或 `warehouse_dispatcher` 进程。拒绝行没有尾随空格。

## Failure notes

1. **终端提示 `ros2: command not found` 或 `colcon: command not found`。**
   确认已安装 Ubuntu 24.04 对应的 ROS 2 Jazzy 和 colcon，并在当前终端重新加载环境：

   ```bash
   source /opt/ros/jazzy/setup.bash
   echo "$ROS_DISTRO"
   command -v ros2
   command -v colcon
   ```

   `ROS_DISTRO` 应为 `jazzy`，两个 `command -v` 都应输出可执行文件路径。新开的终端不会继承以前的 `source`，需要重新执行。

2. **启动时提示找不到 `warehouse_dispatch` 包。**
   先确认是在 `ros2_ws` 中成功构建，并在同一终端加载工作区环境：

   ```bash
   cd ros2_ws
   colcon build --symlink-install
   source install/setup.bash
   ros2 pkg prefix warehouse_dispatch
   ```

   最后一条命令应输出工作区的 `install/warehouse_dispatch` 路径。修改 C++ 核心源码后也应重新构建，而不是只启动旧的 install 产物。

3. **构建时找不到 `rclcpp`、`std_msgs` 或 `ament_cmake`。**
   在构建命令之前执行 `source /opt/ros/jazzy/setup.bash`，并确认所用环境确实是 Jazzy。若刚切换 ROS 发行版，应重新打开终端，避免不同工作区的 setup 文件混用。

4. **launch 已输出六条结果，但命令没有返回或仍有节点进程。**
   确认最后一条输入为 `WAIT 1`、输出为 `WAITED 1`，并检查是否有旧进程残留：

   ```bash
   ps -eo pid,args | grep -E '[w]arehouse_(dispatcher|simulator)'
   ```

   对本次启动后遗留的节点，可根据 PID 使用 `kill <PID>` 结束后重新运行。若连 `WAITED 1` 都没有出现，先用 `ros2 node list` 和 `ros2 topic list` 检查两个节点及两个话题是否存在，再检查两个终端是否加载了同一 ROS 2 环境。

5. **公开测试失败或修改源码后仍运行旧结果。**
   在仓库根目录执行：

   ```bash
   cmake --build build --clean-first --parallel 4
   ctest --test-dir build --output-on-failure
   python3 tools/validate_structure.py
   ```

   不要通过修改测试、构建配置或硬编码输出来绕过失败。

6. **Q4 仍输出 `S1 no -1 yes 0`。**
   确认修改的是 `src/debug/main.cpp` 中的 `LegacyDispatcher::submit`，并重新构建、直接运行 `./build/debug_task`。正确顺序必须是先检查数量和库存，再扣减库存；不能只修改最终打印字符串。
