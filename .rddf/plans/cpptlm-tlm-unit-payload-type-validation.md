# M5 · TlmUnit 端口边界 payload_type 校验

> **change**: `cpptlm-tlm-unit-payload-type-validation`（`openspec/changes/` · proposal 5 段 + 15 AC · delta spec `tlm-unit-packet-plane` MODIFIED）
> **来源**: `.rddf/improvements/cpptlm-tlm-unit-payload-type-validation.md`（5 段 + 15 AC · metis 1 轮 16 条建议已处置 · 用户已裁 `type_id` = 方案 D / 空注册表 = R）
> **plan 审查轨迹**: metis 1 轮（2026-12-08）⇒ 8 条 P0 + 7 条 P1 + 3 条 P2 已处置（处置记录见文末「metis 处置记录」）
> **范围纪律**: ⛔ 不含 M4（边界校验单一入口 + ingress 恢复）· ⛔ 不含 M6 · ⛔ 不含 `json-assembly` 的 D3b · ⛔ 冻结面零 diff · ⛔ **不改既有 A-7 测试语义**

## 目标

补上 `openspec/specs/tlm-unit-packet-plane/spec.md:24` 今天的违反：边界 `send`/`recv` SHALL 校验 `TxnBlock` 与 `payload_type`，实际只校验 `TxnBlock` ⇒ `payload_type` 零实现（F2）。

## 关键设计（实施前锁死，详见 `design.md`）

1. **校验顺序固定**：`type → payload 存在 → TxnBlock handle → payload_type`。⛔ 顺序错即违 `ADR-X.18` V-18 或破坏 PPR-03。
2. **`type_id` 无哨兵**（方案 D）：`0..255` 全是普通 id，边界一律要求「已注册」；「未设置」由 `TxnBlock` 全 0 块（`handle == 0`）表达。⛔ 不改 `next_id_` 起点（否则撞 A-7 容量测试）。
3. **可搬家单元 = `payload_type_registry::contains_id`**（⛔ 不在端口类内做无复用价值的转发层）。
4. **依赖选择**：`is_transaction_type` / `type_name` 下沉到 `include/core/packet.hh`（codec **新增 ≤2 行**、删除仅为被搬走的定义）。
5. **未注册 ⇒ 拒绝**（方案 R，user 2026-12-08）：registry 为空时**同样拒绝**。

## ⚠️ 实施前必须知道的两个陷阱

### 陷阱 1 · A-7 把注册表填满 256 且不清理 ⇒ 「未注册 id」在主测试二进制内不存在

证据链：`test/test_tlm_unit_kernel.cc:657-664`（A-7）用**单例** `payload_type_registry::instance()` 把表**填满到 256**（`while (reg.size() < kCapacity && guard < 2000) { reg.register_type("__tlm_unit_cap_fill_" + ...) }`）且**不清理** ⇒ 全部 `0..255` 已注册 ⇒ **不存在未注册 id**；而 `test/CMakeLists.txt:6` 的 `file(GLOB TEST_SOURCES "test_*.cc")` 把所有测试编进**单一二进制** `cpptlm_tests`（`:24`），`add_test(NAME tlm_unit_kernel COMMAND cpptlm_tests "[tlm_unit]" -r compact)`（`:1161`）= AC-8 的**单进程**判据。

⇒ **后果**：M5 的负例（未注册 ⇒ 拒绝）在 `[tlm_unit]` 聚合跑里**不可构造** ⇒ 若把负例写进主二进制，就是「窄过滤跑绿、聚合跑红」的**绿过滤器陷阱**（且跨 TU 的 Catch2 执行顺序未定义 ⇒ flaky）。

⇒ **处置（采纳 metis 的方向，但取最小侵入路径）**：
- ⛔ **不改既有 A-7**（它是 `ADR-X.20` V-13 的验证语义，改它 = 改 ADR 级判据的验证方式）；
- ⛔ **不给 registry 加 `reset_for_testing()`**（为不存在的生产路径引入新机制）；
- ✅ **负例全部放进独立进程**：新文件 `test/isolated/tlm_unit_payload_type_probe.cc`（**裸 `main()`**；⛔ 不匹配 `test_*.cc` GLOB ⇒ 天然不进主二进制）+ `test/CMakeLists.txt` 加 `add_executable` + `add_test` ⇒ 该进程**不跑 A-7** ⇒ 表未填满 ⇒ 未注册 id 可构造（用**稠密空位** `reg.size()`）；
- ✅ **正例与 fixture 迁移留在主二进制**（用显式注册的测试类型常量）。

### 陷阱 2 · `inline const` 不保证 `main` 前初始化

`include/poc/poc_units.hh:32` 的 `inline const` 属 inline 变量，标准允许其动态初始化**推迟到首次 odr-use** ⇒ 「静态期注册 ⇒ 避开 A-7」在语义上不成立（当前能工作是实现提前初始化 + 链接顺序偶然）。⇒ M5 的测试类型注册用**内部链接**的 registrar 结构体（先例 `test/test_tlm_unit_registry_tu.cc`），且注册点必须挂在**被引用的函数**里（⛔ 裸命名空间变量可能被链接器整文件丢弃）。

---

### Task 0: 基线快照 + 独立进程探针骨架

**Files:**
- Create: `test/isolated/tlm_unit_payload_type_probe.cc`（裸 `main()` · 不匹配 `test_*.cc` GLOB）
- Modify: `test/CMakeLists.txt`（`add_executable` + `target_link_libraries(... cpptlm_core)` + `add_test`）
  - ⚠️ **只 link `cpptlm_core`，⛔ 不 link `cpptlm_poc`** —— 否则 `poc_units.hh:33` 的静态注册会让注册表非空，AC-15 的「空表」不可达

- [ ] **Step 1: Write the failing test**

```cpp
// test/isolated/tlm_unit_payload_type_probe.cc —— 裸 main；rc 0 = 全部断言通过
// ⚠️ Task 5 会在 main 最前面插入 AC-15（空注册表）断言 —— 必须早于本处 register_type
#include "core/payload_type_registry.hh"
#include <cstdio>
int main() {
    auto& reg = payload_type_registry::instance();
    const std::uint8_t hole = static_cast<std::uint8_t>(reg.size());  // 稠密空位 ⇒ 必未注册
    if (hole >= 256) { std::puts("registry full"); return 2; }
    if (reg.contains_id(hole)) { std::puts("hole unexpectedly registered"); return 3; }
    const std::uint8_t mine = reg.register_type("tlm_unit.test.payload");
    if (!reg.contains_id(mine)) { std::puts("contains_id false after register"); return 4; }
    return 0;
}
```

- [ ] **Step 2: Run test to verify it fails**

```bash
cmake --build build -j$(nproc) && ctest --test-dir build -R tlm_unit_payload_type_probe --output-on-failure
# 期望：编译失败（contains_id 尚未实现）或 rc≠0
```

- [ ] **Step 3: Write minimal implementation**（`contains_id` 的实现见 Task 1；本 Task 只搭骨架 + CMake 接线）

- [ ] **Step 4: Run test to verify it passes**（Task 1 完成后回跑）

- [ ] **Step 5: Defer commit**

**基线快照（AC-9 / AC-10 的依赖，必须在改码前落）**：

```bash
base=$(git rev-parse HEAD); echo "$base" > /tmp/opencode/m5_base_sha.txt
./build/bin/cpptlm_sim --list-types > /tmp/opencode/m5_list_types_base.txt
```

---

### Task 1: `payload_type_registry` 的 id 成员判定

**Files:**
- Modify: `include/core/payload_type_registry.hh`（新增 `contains_id` + `std::array<bool, kCapacity>` 成员 + 跨 DSO 头注记）
- Modify: `src/core/payload_type_registry.cc`（`register_type` 同步置位 + 实现 `contains_id`）
- Test: `test/isolated/tlm_unit_payload_type_probe.cc`（Task 0 建的探针）

- [ ] **Step 1: Write the failing test**（探针内的稠密不变量，见 Task 0 Step 1；**⛔ 不断言 id 0 的归属** —— 跨 TU 静态初始化顺序未定义 ⇒ 谁拿 0 不确定 ⇒ 该断言会 flaky）

- [ ] **Step 2: Run test to verify it fails**

```bash
ctest --test-dir build -R tlm_unit_payload_type_probe --output-on-failure
```

- [ ] **Step 3: Write minimal implementation**

```cpp
// include/core/payload_type_registry.hh
    /// 判定 id 是否已注册（membership；⛔ 不引入「未注册哨兵值」：合法区间含全部 0..255）
    bool contains_id(uint8_t id) const { return id < kCapacity && registered_[id]; }
    std::array<bool, kCapacity> registered_{};      // ⛔ 不维护 id → name（membership 不需要）
    // 头注记补一行：成员判定的跨 DSO 不支持（每 DSO 一份实例 ⇒ 两端 id 不一致会误拒）
// src/core/payload_type_registry.cc —— register_type 内同步：registered_[id] = true;
```

- [ ] **Step 4: Run test to verify it passes**

```bash
ctest --test-dir build -R tlm_unit_payload_type_probe --output-on-failure
./build/bin/cpptlm_tests "[tlm_unit][registry]" -r compact   # ⛔ 既有 A-7 仍绿（分配起点不变）
```

- [ ] **Step 5: Defer commit**

---

### Task 2: `is_transaction_type` / `type_name` 下沉到 `packet.hh`

**Files:**
- Modify: `include/core/packet.hh`（新增两个 inline 函数 + 完整定义）
- Modify: `include/core/tlm_unit_codec.hh`（改为委托 / 删除，⛔ **新增 ≤2 行**）
- Test: `test/test_tlm_unit_kernel.cc`（既有 codec 用例所在 TU）

- [ ] **Step 1: Write the failing test**

```cpp
// namespace 落点：PacketType / Packet 在**全局**命名空间；is_transaction_type 现于 namespace tlm_unit
// ⇒ 下沉落点 = **全局命名空间**（packet.hh 内），codec 侧直接删除旧定义
TEST_CASE("M5-AC9: type 判定下沉后语义不变", "[tlm_unit][codec][payload-type]") {
    REQUIRE(is_transaction_type(PKT_REQ));
    REQUIRE(is_transaction_type(PKT_RESP));
    REQUIRE_FALSE(is_transaction_type(PKT_CREDIT_RETURN));
    REQUIRE_FALSE(is_transaction_type(PKT_STREAM_DATA));
}
```

- [ ] **Step 2: Run test to verify it fails**（`./build/bin/cpptlm_tests "[tlm_unit][codec]" -r compact` ⇒ 期望编译失败，尚未下沉）

- [ ] **Step 3: Write minimal implementation**

```cpp
// include/core/packet.hh（PacketType 枚举之后，**全局命名空间**）
inline bool is_transaction_type(PacketType t) { return t == PKT_REQ || t == PKT_RESP; }
inline const char* type_name(PacketType t) {   // ⛔ 必须是**定义**（inline ⇒ 同头定义）
    switch (t) {
        case PKT_REQ:           return "PKT_REQ";
        case PKT_RESP:          return "PKT_RESP";
        case PKT_STREAM_DATA:   return "PKT_STREAM_DATA";
        case PKT_CREDIT_RETURN: return "PKT_CREDIT_RETURN";
    }
    return "PKT_UNKNOWN";
}
// include/core/tlm_unit_codec.hh —— 旧定义**删除**，改为调用全局版本
// ⛔ 零波及证据：全仓无 tlm_unit::is_transaction_type / tlm_unit::type_name 的外部调用者
//    （仅 codec 自身 :95 / :98 / :105 使用）⇒ 下沉不破任何既有调用
```

- [ ] **Step 4: Run test to verify it passes**

```bash
./build/bin/cpptlm_tests "[tlm_unit][codec]" -r compact
git diff --numstat -- include/core/tlm_unit_codec.hh     # ⛔ 新增列 ≤ 2；删除列 = 被搬走的定义行数
```

- [ ] **Step 5: Defer commit**

---

### Task 3: 边界校验（顺序 + 四调用点 + 两份 `validate_outbound` 合并）

**Files:**
- Modify: `include/core/tlm_unit_packet_port.hh`（**两处** `validate_outbound`：initiator `:116` / target `:197` ⇒ 合并为一个文件内 helper；4 个调用点）
- Test: `test/isolated/tlm_unit_payload_type_probe.cc`（**负例**）+ `test/test_tlm_unit_packet_plane.cc`（正例）

- [ ] **Step 1: Write the failing test**

```cpp
// 【负例 · 独立进程探针】⚠️ 探针是裸 main()，**没有 Catch2** ⇒ 用 msg_contains / expect_throw 两个小 helper
//    （helper 累加 fail 计数，main 末尾 return fail ? 1 : 0）
namespace {
int g_fail = 0;
void check(bool ok, const char* what) { if (!ok) { std::printf("FAIL: %s\n", what); ++g_fail; } }
/// 断言 f() 抛 TlmUnitBoundaryError 且 what() 含 needle
template <class F> void expect_throw_contains(F&& f, const char* needle, const char* what) {
    try { f(); check(false, what); }
    catch (const TlmUnitBoundaryError& e) {
        check(std::string(e.what()).find(needle) != std::string::npos, what);
    } catch (...) { check(false, what); }
}
} // namespace

// 稠密空位 = 当前 size()（本进程尚未把表填满 ⇒ 该 id 必未注册）
const std::uint8_t hole = static_cast<std::uint8_t>(payload_type_registry::instance().size());
check(hole < 255, "probe registry has a free id");
auto pkt = /* PacketPool::acquire() + TxnBlockExt{tb}；tb.handle = 1; tb.type_id = hole; */;
expect_throw_contains([&] { port.send(pkt); }, "payload_type", "AC-2: 未注册 ⇒ 抛 payload_type");
```

```cpp
// 【正例 · 主二进制 test/test_tlm_unit_packet_plane.cc】AC-1
// ⚠️ 端口必须**两端绑定**：未绑定的 send 必抛「send 失败」（PPR-10）⇒ 用 PPR-09 同款 PortPair（:596）
TEST_CASE("M5-AC1: 已注册 payload_type 正常收发", "[tlm_unit][packet-plane][payload-type]") {
    auto& reg = payload_type_registry::instance();
    const std::uint8_t registered = *reg.lookup("tlm_unit.test.payload");  // Task 4 的 registrar 已注册
    // … acquire pkt + TxnBlockExt{tb}，tb.handle = 1; tb.type_id = registered;
    TlmUnitPacketPortInitiator out("pkt_out", &eq, nullptr, "u1");
    TlmUnitPacketPortTarget    in ("pkt_in",  &eq, nullptr, "u1");
    PortPair pair(&out, &in);                 // 两端绑定（否则 send 抛「send 失败」）
    REQUIRE_NOTHROW(out.send(pkt));
}
```

- [ ] **Step 2: Run test to verify it fails**

```bash
ctest --test-dir build -R tlm_unit_payload_type_probe --output-on-failure   # 期望：当前不校验 ⇒ 不抛 ⇒ 失败
```

- [ ] **Step 3: Write minimal implementation**

```cpp
// include/core/tlm_unit_packet_port.hh
namespace detail {
    /// ⛔ 顺序是首要正确性义务：5 步固定序，**唯一实现点**（两份 validate_outbound 合并后只此一处）
    inline void validate_outbound_packet(const Packet* pkt, bool is_response, const std::string& unit) {
        if (!pkt) throw TlmUnitBoundaryError(unit, "…(nullptr)");
        if (!is_transaction_type(pkt->type)) throw TlmUnitBoundaryError(unit, "非事务类型包（type=…）");
        if (!pkt->payload) throw TlmUnitBoundaryError(unit, is_response ? "响应缺失 payload" : "请求缺失 payload");
        const TxnBlock tb = get_txn_block(*pkt->payload);
        if (tb.handle == 0) throw TlmUnitBoundaryError(unit, "strict 模式…缺失 TxnBlock（handle == 0）");
        if (!payload_type_registry::instance().contains_id(tb.type_id))
            throw TlmUnitBoundaryError(unit, "payload_type 未注册（type_id=" + std::to_string((unsigned)tb.type_id) + "）");
    }
}
// 两类共用该 helper；⛔ 入向（recvResp / recvReq）**不加无条件 type 判定** ——
//    既有 handle 判定是**条件式**（isResponse() / isRequest()）⇒ 入向的 payload_type 判定
//    必须包在**同方向门**内（⛔ 无条件施加会把「方向不匹配的包」按错误类别拒绝 ⇒ 改变诊断语义）
```

- [ ] **Step 4: Run test to verify it passes**

```bash
ctest --test-dir build -R tlm_unit_payload_type_probe --output-on-failure
./build/bin/cpptlm_tests "[tlm_unit][packet-plane]" -r compact
```

- [ ] **Step 5: Defer commit**

---

### Task 4: 既有 fixture 迁移（refactor · 绿→绿 · 必须先于 Task 5 的聚合判据）

**Files:**
- Modify: `test/test_tlm_unit_packet_plane.cc`（**5 处**，逐条列明）

- [ ] **Step 1: Write the failing test**（本 Task 是**迁移**（refactor），无新红 ⇒ Step 1 = 标注受影响用例的当前断言）

- [ ] **Step 2: Run test to verify it fails**（迁移前若 M5 判定已落地 ⇒ 这些 fixture 因 `type_id` 未注册而红 ⇒ 迁移需求**由红可证**）

- [ ] **Step 3: Write minimal implementation**

```cpp
// test/test_tlm_unit_packet_plane.cc —— 5 处 file:line 逐条迁移：
//   :205-207 · :227-229 · :251-253（默认 type_id = 0 的边界 fixture）· :608（PPR-09 的 type_id = 7）· :639-641
// ⛔ 不用固定 7 / 0 ⇒ 改为**显式注册的测试类型常量**
namespace {
    struct M5TestPayloadTypeRegistrar {   // ⛔ 内部链接（⛔ 非 inline const ⇒ 保证 main 前初始化）
        M5TestPayloadTypeRegistrar() { payload_type_registry::instance().register_type("tlm_unit.test.payload"); }
    } g_m5_test_payload_type_registrar;

    /// 迁移点取 id 的统一写法（⛔ 不写死数字 ⇒ 跨 TU 分配顺序不影响）
    inline std::uint8_t m5_test_payload_type_id() {
        return *payload_type_registry::instance().lookup("tlm_unit.test.payload");
    }
}
// 5 处迁移：把 `tb.type_id = 0` / `tb.type_id = 7` 改成 `tb.type_id = m5_test_payload_type_id();`
//   :205-207 · :227-229 · :251-253（默认 0）· :608（PPR-09 的 7）· :639-641
```

- [ ] **Step 4: Run test to verify it passes**

```bash
./build/bin/cpptlm_tests "[tlm_unit][packet-plane]" -r compact   # ⛔ 5 处全绿
```

- [ ] **Step 5: Defer commit**

---

### Task 5: 独立进程负例集（AC-2 / AC-3 四点 / AC-4 / AC-5 / AC-12 / AC-15）

**Files:**
- Modify: `test/isolated/tlm_unit_payload_type_probe.cc`（**全部负例**在此进程）

- [ ] **Step 1: Write the failing test**

```cpp
// ⚠️ **顺序约束**：AC-15（空注册表）的断言必须在 main 的**最前面**、在任何 register_type 之前执行
//    —— 本探针进程只有 main 开头那一刻注册表是真空（Task 0 Step 1 的 register_type 会立刻填 1 项）
int main() {
    // ⓪ AC-15：真空注册表 ⇒ 同样拒绝（变异「空表 ⇒ 放行」在此必红）
    //    本探针只 link cpptlm_core（⛔ 不 link cpptlm_poc）⇒ 无 poc_units 静态注册 ⇒ 表为空
    expect_throw_contains([&] { probe_send_with_type_id(0); }, "payload_type", "AC-15: 空表也拒绝");

    // ① AC-2 出向未注册 ⇒ 消息含「payload_type」（⛔ 不含「缺失 payload」/「缺失 TxnBlock」）
    // ② AC-3 四调用点矩阵：initiator.send / initiator.recvResp / target.recvReq / target.send
    //    每点独立断言「删该点判定 ⇒ 本断言必红」；target.send 同时覆盖「两份 validate_outbound 同步」
    //    入向两点：判定必须在 isResponse()/isRequest() 门内 ⇒ 方向不匹配的包**不抛**
    // ③ AC-4 PKT_CREDIT_RETURN（有 payload 对象、无 TxnBlockExt）投 recvReq ⇒ 不抛且入队
    //    出向 send ⇒ 消息含「非事务类型包」且不含「payload_type」/「缺失 payload」
    // ④ AC-5 事务包（有 payload、缺 TxnBlock）⇒ 消息含「缺失 TxnBlock」且不含「payload_type」
    // ⑤ AC-12 拒绝路径不泄漏：fixture 用 tb.handle = 1 + 未注册 hole；断言消息含「payload_type」
    //    （⛔ 否则改前也「抛 + 池归零」⇒ 永不变红）；入向无 try/release ⇒ 用例自带 release 后比 baseline
    ...
    return g_fail ? 1 : 0;
}
```

- [ ] **Step 2: Run test to verify it fails**（rc≠0）
- [ ] **Step 3: Write minimal implementation**（Task 3 已实现 ⇒ 本 Task 只补用例）
- [ ] **Step 4: Run test to verify it passes**

```bash
ctest --test-dir build -R tlm_unit_payload_type_probe --output-on-failure
```

- [ ] **Step 5: Defer commit**

---

### Task 6: 检查清单（零回归 / 冻结面 / 零注册 / 契约合并 / 并发语义）

**Files:**
- Verify: `openspec/changes/cpptlm-tlm-unit-payload-type-validation/specs/tlm-unit-packet-plane/spec.md`（delta 载体）
- Verify: 冻结面 4 路径 + `--list-types` 基线

- [ ] **Step 1..4: 检查清单**（⛔ 本 Task **无红可写** ⇒ 不套 TDD 5 步）

```bash
base=$(cat /tmp/opencode/m5_base_sha.txt)
# ① 聚合判据（⛔ 单进程，含 A-7 —— 这是「窄过滤绿、聚合红」的判据）
./build/bin/cpptlm_tests "[tlm_unit]" -r compact
# ② 冻结面
git diff --name-only "$base" -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h \
    include/bundles/pcie_tlp_bundle.hh include/tlm/gpu/pcie_display_device.hh      # 期望：空
# ③ 零注册（基线快照在 Task 0 落盘）
./build/bin/cpptlm_sim --list-types | diff - /tmp/opencode/m5_list_types_base.txt  # 期望：空
# ④ codec 度量（新增 ≤2 行；删除仅为被搬走的定义）
git diff --numstat -- include/core/tlm_unit_codec.hh
# ⑤ AC-14 并发语义（两条机械判据）
grep -c 'register_type(' include/core/tlm_unit_packet_port.hh            # 期望 0（端口头不得注册）
grep -c 'bool contains_id(uint8_t id) const' include/core/payload_type_registry.hh   # 期望 1（const）
# ⑥ 契约
openspec validate cpptlm-tlm-unit-payload-type-validation --strict       # = valid
```

---

## AC → Task 映射

| AC | Task | 备注 |
|---|---|---|
| AC-1 | 3（正例 · 主二进制） | ⛔ 需 `PortPair pair(&out, &in)`（未绑定端口的 `send` 必抛「send 失败」） |
| AC-2 | 5（负例 · 独立进程） | 稠密空位 `type_id` |
| AC-3 | 5（四调用点矩阵 · 独立进程） | 变异矩阵 + 两份 `validate_outbound` 同步 |
| AC-4 | 5（独立进程） | credit 包 fixture（有 payload、无 TxnBlock） |
| AC-5 | 5（独立进程） | 事务包缺 TxnBlock fixture |
| AC-6 / AC-7 | 1 | ⛔ 不断言 id 0 归属；分配起点不变 |
| AC-8 | 6 ① | **单进程** `[tlm_unit]`（含 A-7）⇒ 窄过滤绿不算通过 |
| AC-9 | 2 + 6 ④ | 依赖 Task 0 的 `base` 与基线快照 |
| AC-10 | 6 ③ | 依赖 Task 0 的 `--list-types` 基线快照 |
| AC-11 | 4（迁移 · 5 处 file:line） | refactor（绿→绿） |
| AC-12 | 5 ⑤ | 入向负例须自带 `release` |
| AC-13 | 6 ⑥ | delta 载体 |
| AC-14 | 6 ⑤ | 两条扫描判据（端口头零 `register_type` + `contains_id` 为 `const`） |
| AC-15 | 5 ⓪（main 最前） | 空注册表 ⇒ 拒绝（独立进程 + 只 link core 才可达） |

## 风险与对策

| 风险 | 对策 |
|---|---|
| **绿过滤器陷阱**（窄过滤绿 / 聚合红） | 负例一律独立进程（Task 0/5）+ AC-8 的**单进程**判据（Task 6 ①） |
| **A-7 填满 256 不清理** ⇒ 无未注册 id | ⛔ 不改 A-7；负例独立进程（该进程不跑 A-7） |
| **`inline const` 推迟初始化** | 测试类型用**内部链接** registrar（⛔ 非 inline const）+ 注册点挂在被引用函数 |
| **静态库 TU 被链接器丢弃** | 注册点挂被引用的函数（⛔ 裸命名空间变量） |
| **顺序漂移**（两份 `validate_outbound`） | 合并为**唯一** `detail::validate_outbound_packet` |
| **入向诊断语义变化** | 入向判定包在同方向门内 + 判据「credit 包投 recvReq ⇒ 不抛且入队」 |
| **误拒** | 事实修正：今天**不存在生产 TlmUnit 路径**（`cpptlm_sim` 无法实例化 TlmUnit · `configs/`+`examples/` 零 TlmUnit 配置）⇒ 风险面 = 测试 fixture（已由 Task 4 迁移覆盖）+ 未来生产路径的注册义务（§2.7 口径） |

## metis 处置记录（2026-12-08 · metis 1 轮）

**P0（8 条全处置）**：P0-1 恒真断言 → 改为稠密不变量 + **不断言 id 0 归属**；P0-2 A-7 填满 ⇒ **不改 A-7 / 不加 reset** ⇒ 负例独立进程（`test/isolated/` + CMake 接线）+ 陷阱 1 章节；P0-3 AC-1 正例补 `PortPair` 绑定；P0-4 两份 `validate_outbound` 都要改 + 入向不加无条件 type 判定 + 消息模板；P0-5 fixture 迁移**提前**为 Task 4 并逐条列 5 处 file:line；P0-6 负例 `type_id` 用稠密空位；P0-7 Task 5 并入探针 + AC-12 补 `handle=1` 与消息断言 + Task 7 改独立进程断言；P0-8 注册口径改「**生产者**负责、接收方只读全局表」+ 事实修正（今天无生产 TlmUnit 路径）+ ⛔ 不写「装配期检查」新机制。

**P1（7 条全处置）**：P1-1 namespace 落点（全局）+ `type_name` 给完整定义 + 零波及证据；P1-2 codec 口径改 `git diff --numstat`（新增 ≤2）；P1-3 可搬家单元 = `contains_id`（删端口类内转发）；P1-4 Task 8 → Task 6 检查清单 + 可复制命令 + AC-14 两条扫描；P1-5 AC→Task 映射修正；P1-6 方向门升级为可判定；P1-7 Task 3/4 的 Files 段补 Test 文件。

**P2（3 条全采纳）**：P2-1 两份 `validate_outbound` 合并为 `detail::validate_outbound_packet`（顺序不变量单一实现点）；P2-2 registry 头注记补跨 DSO 一行；P2-3 风险表「误拒」改为可核实版本。
