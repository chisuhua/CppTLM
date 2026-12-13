# 设计 — `cpptlm-module-group-unregister-delete-removal`

## 0. 一句话

把 `ModuleGroup::unregisterInstance` 的 **`delete` 副作用**去掉（与 `eraseInstance` 对齐），标注 `[[deprecated]]`，并用「运行时探针 + 编译诊断」两把尺子证明它**既不再析构、又确实被标记弃用**。

## 1. 语义变更

| | 旧语义 | 新语义 |
|---|---|---|
| `unregisterInstance(name)` | `delete` 表内对象 + 摘表 | **只摘表**（对象由调用方/工厂负责寿命） |
| `eraseInstance(name)` | 只摘表 | 不变（与新语义一致） |
| 符号 | 存在 | **保留** + `[[deprecated]]` |
| 所有权 | `ModuleGroup` **隐含拥有**（与 `unique_ptr` 冲突） | `ModuleGroup` **从不拥有**（头文件注释写明） |

**为什么保留符号而不是删除**：`include/utils/module_group.hh` 是**公开头**（`include/utils/**`）⇒ 删除符号是破坏性变更；而该函数零调用点 ⇒ 保留 + 弃用标注即可达到「引导新代码走 `eraseInstance`」的目的，且**不破坏**任何外部调用方的编译。

## 2. 判据设计（两把尺子）

### 2.1 运行时（析构探针）

`SimObject` 有纯虚 `tick()` ⇒ 测试内定义最小派生类，带**静态析构计数**：

```cpp
namespace {
struct ProbeObject : SimObject {
    static inline int destroyed = 0;
    explicit ProbeObject(EventQueue* eq) : SimObject("probe", eq) {}
    void tick() override {}
    ~ProbeObject() override { ++destroyed; }
};
}
```

判据：`registerInstance("probe", obj)` → `unregisterInstance("probe")` ⇒
- `ProbeObject::destroyed == 0`（**旧实现会 `delete` ⇒ 必红**）；
- `ModuleGroup::isInstanceRegistered("probe") == false`（摘表仍生效）；
- 对象指针仍可解引用（**未悬垂**）。

### 2.2 编译期（弃用标注真实生效）

`scripts/test/module_group_deprecated_check.sh`：
1. 写一个最小 TU，调用 `ModuleGroup::unregisterInstance("x")`；
2. 以 `-Werror=deprecated-declarations` 编译 ⇒ **必须失败**（证明 `[[deprecated]]` 生效）；
3. 不加该 flag 编译 ⇒ **必须成功**且输出含 `deprecated` 告警（证明不是语法错误导致失败）。

⇒ 该脚本注册为 ctest（`test/CMakeLists.txt`），随 `ctest` 常驻。

## 3. 边界与风险

| # | 边界 / 风险 | 处置 |
|---|---|---|
| B1 | 仓内**零**调用点 ⇒ 修正零回归 | `grep -rn "unregisterInstance" src/ include/ test/` 除定义处外 0 命中（AC-4 判据） |
| B2 | 外部/跨仓调用方依赖「被 delete」副作用 | 语义变更为**公开 API 变更** ⇒ 记入 Impact；弃用告警给出迁移指引（改用 `eraseInstance` 并自行管理寿命） |
| B3 | 测试自身调用弃用函数 ⇒ 编译告警噪声 | 测试文件内局部 `#pragma GCC diagnostic ignored "-Wdeprecated-declarations"`（**仅该文件**），并在注释说明原因 |
| B4 | 弃用标注被误当作「已删除」 | 符号保留 + 头文件注释显式写「保留仅为兼容」 |
| B5 | `[[deprecated]]` 属性位置 | 置于声明之前（`[[deprecated("...")]] static void ...`）—— C++17 属性语法，编译器接受成员函数声明 |

## 4. 回滚

单文件语义回退（`git revert`）即可；无持久化格式、无数据结构迁移、无配置变更 ⇒ 回滚零副作用。

## 5. 与上游决策的对应

- `ADR-X.24`（Proposed）**D3**：「`unregisterInstance` 去 `delete` + `[[deprecated]]`，且拆出为独立小 change 先行」——本 change 即该 D3 的实现载体。
- `ADR-X.23`（Accepted）F-12 + 「已接受债务」条：本 change 收敛该债务（⛔ 不改 `ADR-X.23` 正文）。
- improvement `cpptlm-module-group-instance-registry-fix` 的 AC-4/AC-5：域重构面**不重复**实现本 change 的内容（域重构 change 须引用本 change 作为「`delete` 语义已拆除」的既有事实）。
