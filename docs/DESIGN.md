# Design and debugging record

## Class responsibilities

系统以一张订单只能分配给一个拣货站为基本约束，将状态保存、候选筛选、策略选择、流程协调和审计记录分开。核心库不依赖 ROS 或第三方库。

| 类型 | 职责与关键行为 |
|---|---|
| `warehouse::Order` | 保存订单 ID、SKU 和数量；一张订单只包含一种 SKU，不拆分到多个站点 |
| `warehouse::PickStation` | 保存站点 ID、非负库存、机器人 `idle/busy` 状态和当前订单 ID |
| `warehouse::Inventory` | 私有保存站点集合；提供注册、查询、候选筛选、原子预留和完成操作，是实际修改仓库状态的唯一核心类 |
| `dispatch::DispatchPolicy` | 抽象策略接口；只接收已筛选候选站并返回站点 ID，不持有库存、不修改状态 |
| `dispatch::Scheduler` | 协调“校验订单 → 筛选 → 选择 → 预留 → 审计”和“精确匹配完成 → 审计”，不绕过 `Inventory` 修改站点 |
| `audit::Trace` | 用 `vector` 按插入顺序保存事件副本；不校验订单，也不调用调度器 |
| `app` 输入函数 | `normalize_sku` 去首尾空白并转大写；两个 ID 校验函数拒绝空串及首尾空白 |

`Inventory` 的查询和候选筛选返回站点副本，避免调用者绕过封装修改内部字段。注册站点时先检查 ID、库存和重复 ID，再写入容器；重复或非法注册抛出 `std::invalid_argument`，不覆盖已有站点。

`reserve` 在数量、站点存在性、空闲状态和库存全部满足后才同时执行库存扣减、置 busy 和记录订单 ID。`finish` 要求站点、busy 状态和当前订单 ID 全部精确匹配，成功后只释放机器人并清空订单，不恢复库存。

`Scheduler` 通过外部 `Inventory&` 和 `Trace&` 使用调用者的对象，通过 `unique_ptr<DispatchPolicy>` 持有策略。`inventory()` 和 `trace()` 仅提供只读访问。`submit_all` 按输入顺序逐单调用 `submit`，不撤销此前已成功的订单。

## Strategy choice

两种具体策略均继承 `DispatchPolicy`，`Scheduler` 无需随策略切换而修改。候选列表由 `Inventory::available_for` 产生，只包含 idle 且库存足够的站点，并按站点 ID 字典序升序排列。

| 策略 | 决策规则 | 平局处理 |
|---|---|---|
| `priority` | 选择候选列表第一项，即站点 ID 字典序最小的合格站 | 不比较库存 |
| `stock` | 选择库存最多的候选站 | 库存相同时选择站点 ID 字典序较小者 |

能够区分两种策略的输入示例：两站初始均为 idle，S1 库存为 2，S2 库存为 5，提交 `O1 SKU-A 1`。

- 两站都满足候选条件。
- `priority` 选择 **S1**，因为 S1 的 ID 较小。
- `stock` 选择 **S2**，因为其库存 5 大于 S1 的库存 2。

若 S1、S2 库存都为 5，则两种策略都选择 S1：`priority` 取首项，`stock` 在库存并列时按 ID 平局。

空候选列表由 `Scheduler` 在调用策略前直接拒绝；策略自身对空列表也返回 `std::nullopt`。未知策略名称由 `make_policy` 抛出 `std::invalid_argument`，空策略指针由 `Scheduler` 构造函数拒绝。

## Namespace boundaries

核心实现分为四个命名空间，依赖方向保持单向：

```text
warehouse  → C++ 标准库
audit      → C++ 标准库
dispatch   → warehouse + audit + C++ 标准库
app 输入层 → C++ 标准库
ROS 节点   → 核心公开接口 + ROS 2
```

| 命名空间 | 文件 | 边界约束 |
|---|---|---|
| `warehouse` | `domain.hpp`、`domain.cpp` | 不包含任何 `dispatch/` 或 ROS 头文件，不知道具体策略名称 |
| `dispatch` | `policy.hpp`、`scheduler.hpp` 及对应 `.cpp` | 不暴露站点内部容器，不直接复制库存存储 |
| `audit` | `trace.hpp`、`trace.cpp` | 只保存和返回事件，不承担订单合法性或状态转换 |
| `app` | `cli.hpp`、`application.hpp`、`contracts.hpp` 及对应 `.cpp` | 输入清洗、入口和输出，不实现库存扣减或状态机 |

公开类和函数声明位于 `include/`，非内联实现位于 `src/`。具体 `PriorityPolicy` 和 `StockPolicy` 是 `.cpp` 内部实现细节。所有头文件使用 include guard，未使用头文件级 `using namespace`。

本地 `core_demo`、`dispatch_cli` 和 `public_tests` 链接根工程的 `aim_oop_core`。ROS 包使用 `CORE_SOURCE_DIR` 将同一批五个核心源码编译为 `warehouse_core`，`warehouse_dispatcher` 链接该目标并只调用核心公开接口。两个 CMake 目标名称不同，但没有第二套库存、候选筛选或状态转换实现。

Q4 的 `debug::LegacyDispatcher` 是独立调试题，不被 Q1 核心库或 Q2 ROS 节点复用。

## State transitions

以下不变量在每次操作前后均成立：站点库存不小于 0；一台机器人最多持有一张订单；只有成功转换才追加 Trace。

| 操作情形 | 库存变化 | 机器人状态 | 当前订单 ID | Trace 变化 |
|---|---|---|---|---|
| 派单成功 | 选中站点库存减少订单数量，结果不小于 0 | 选中站点 idle→busy | 记录该订单 ID | 追加 `DISPATCH O S` |
| 完成成功 | 不恢复、不改变库存 | 目标站点 busy→idle | 清空 | 追加 `COMPLETE O S` |
| 派单失败 | 所有站点不变 | 所有站点不变 | 所有站点不变 | 不追加 |
| 重复完成 | 所有站点不变 | 所有站点不变 | 所有站点不变 | 不追加 |

失败派单包括非法数量、非法 ID/SKU、无候选站、策略未选择和预留失败。完成时站点不存在、站点空闲或订单 ID 不匹配也按失败处理，并设置失败原因。任何失败都不得留下部分状态更新。

例如，在 `priority` 策略下，S1=3、S2=2：O1 数量 1 使 S1 库存变为 2 并置 busy；O2 数量 1 选择 S2；O3 因两站均 busy 而失败；完成 O1 后 S1 库存仍为 2；随后数量为 3 的 O4 因库存不足而失败。Q2 的固定事件流正是这一状态序列的真实运行结果。

## Debugging evidence

### Q4 复现输入与输出

`src/debug/main.cpp` 的固定场景使用 S1=3、S2=5，两站初始均为空闲：

1. 提交 O1，数量 2，分配到 S1。
2. 提交 O2，数量 6；S1 忙碌，首个空闲站 S2 库存不足，应拒绝且不修改状态。
3. 完成 O1，S1 库存保持 1。
4. 提交 O3，数量 1，分配到 S1，最终库存为 0。

在仓库根目录执行：

```bash
cmake -S . -B build
cmake --build build --parallel 4
./build/debug_task
```

修复前实际输出：

```text
S1 no -1 yes 0
```

修复后实际输出：

```text
S1 no 5 yes 0
```

### 根因分析

旧实现在找到第一个空闲站后，先执行 `stock -= quantity`，再检查库存是否为负。库存不足时虽然返回拒绝，但扣减已经发生，因此 O2 被拒绝后 S2 库存从 5 错误变成 -1。这违反了失败派单无副作用的约束。

修复前的逻辑顺序：

```text
找到首个空闲站 → 扣减库存 → 检查库存 → 失败或占用站点
```

修复后的逻辑顺序：

```text
拒绝非正数量 → 按站点 ID 顺序遍历 → 跳过忙碌站
→ 检查首个空闲站库存 → 不足则立即拒绝，否则再扣减并占用站点
```

修复仅调整了校验与修改的先后顺序，并增加非正数量检查；保留原类结构、公开方法、输出格式以及“首个空闲站库存不足时不继续扫描”的控制流。

### Q4 边界验证

以下实际结果均在修复后运行获得：

| 场景与输入 | 预期结果 | 实际结果 |
|---|---|---|
| 库存不足：S1=5，提交 O2 数量 6 | 拒绝；S1 仍为库存 5、空闲 | `rejected=1 stock=5 busy=0` |
| 库存恰好相等：S1=3，提交 O1 数量 3，再完成 O1 | 接受后库存 0、忙碌；完成后库存仍为 0、空闲 | `accepted=1 stock=0 busy=1 after_complete_stock=0` |
| 忙碌站被跳过：S1=2、S2=5，依次提交 O1=1、O2=2 | O1 到 S1，O2 到 S2；库存分别为 1、3 | `first=S1 second=S2 stocks=1,3` |
| 非正数量：S1=5，分别提交数量 0 和 -1 | 均拒绝，库存和状态不变 | `rejected=2 stock=5 busy=0` |
| 首个空闲站不足：S1=1、S2=10，提交数量 2 | 立即拒绝，不扫描 S2，两站均不变 | `rejected=1 stocks=1,10 no_scan=1` |
| 失败后继续派单：S1=2，O1=1、O2=1，完成 O1 后再提交 O3=1 | O2 因无空闲站被拒绝；完成后的 O3 被接受，最终库存 0 | `rejected=1 then_accepted=1 final_stock=0` |
