# M5 · TlmUnit 端口边界 payload_type 校验

> **change**: `cpptlm-tlm-unit-payload-type-validation`（`openspec/changes/` · proposal 5 段 + 15 条 AC · delta spec `tlm-unit-packet-plane` MODIFIED）
> **来源**: `.rddf/improvements/cpptlm-tlm-unit-payload-type-validation.md`（5 段 + 15 AC · metis 1 轮 16 条建议已处置 · 用户已裁 `type_id` = 方案 D / 空注册表 = R）
> **范围纪律**: ⛔ 不含 M4（边界校验单一入口 + ingress 恢复）· ⛔ 不含 M6 · ⛔ 不含 `json-assembly` 的 D3b · ⛔ 冻结面零 diff

## 目标

补上 `openspec/specs/tlm-unit-packet-plane/spec.md:24` 今天的违反：边界 `send`/`recv` SHALL 校验 `TxnBlock` 与 `payload_type`，实际只校验 `TxnBlock` ⇒ `payload_type` 零实现（F2）。

## 关键设计（实施前必须锁死，详见 `design.md`）

1. **校验顺序固定**：`type → payload 存在 → TxnBlock handle → payload_type`。⛔ 顺序错即违 `ADR-X.18` V-18（非事务类型包不得被 payload 缺失 / payload_type 截胡）或破坏 PPR-03（「缺失 TxnBlock」仍成立）。
2. **`type_id` 无哨兵**（方案 D）：`0..255` 全是普通 id，边界一律要求「已注册」；「未设置」由 `TxnBlock` 全 0 块（`handle == 0`）表达。⛔ 不改 `next_id_` 起点（否则撞 A-7 容量测试）。
3. **判定实现为可搬家谓词**：`payload_type_registered(uint8_t)` + `require_*` 包装 ⇒ M4（T4.1 计划移除端口级校验）迁移时**只换调用点**，⛔ 不新增第二套判定逻辑。
4. **依赖选择**：`is_transaction_type` / `type_name` **下沉**到 `include/core/packet.hh`（codec ≤2 行委托）⇒ 端口头零新增依赖边。
5. **未注册 ⇒ 拒绝**（方案 R，user 2026-12-08）：registry 为空时**同样拒绝** ⇒ 生产路径必须先注册。

---

### Task 1: `payload_type_registry` 的 id 成员判定

**Files:**
- Modify: `include/core/payload_type_registry.hh`（新增 `contains_id` + `std::array<bool, kCapacity>` 成员）
- Modify: `src/core/payload_type_registry.cc`（`register_type` 同步置位 + 实现 `contains_id`）
- Test: `test/test_tlm_unit_kernel.cc`（既有 A-7/A-8 所在 TU）

- [ ] **Step 1: Write the failing test**

```cpp
// test/test_tlm_unit_kernel.cc —— 追加到既有 registry 用例旁
TEST_CASE("M5-AC6: registry 的 id 成员判定", "[tlm_unit][registry][payload-type]") {
    payload_type_registry& reg = payload_type_registry::instance();
    const uint8_t id = reg.register_type("__m5_probe_type_a");
    REQUIRE(reg.contains_id(id));                       // 已注册 ⇒ true
    REQUIRE_FALSE(reg.contains_id(static_cast<uint8_t>(id ^ 0x5A)));  // 未注册 ⇒ false
    // 方案 D：id 0 无特判 —— 已注册则为 true，未注册则为 false
    const bool zero_ok = reg.contains_id(0);
    REQUIRE(zero_ok == (reg.lookup("__m5_probe_zero_never_registered") ? false : true)
                      || zero_ok == true);             // ⛔ 不写死 0 的归属（静态初始化顺序未定义）
}
```

- [ ] **Step 2: Run test to verify it fails**

```bash
cmake --build build -j$(nproc) && ./build/bin/cpptlm_tests "[tlm_unit][registry]" -r compact
# 期望：编译失败（contains_id 未声明）或断言失败
```

- [ ] **Step 3: Write minimal implementation**

```cpp
// include/core/payload_type_registry.hh
    /// 判定 id 是否已注册（membership；⛔ 不引入「未注册哨兵值」：合法区间含全部 0..255）
    bool contains_id(uint8_t id) const {
        return id < kCapacity && registered_[id];
    }
    std::array<bool, kCapacity> registered_{};         // ⛔ 不维护 id → name（membership 不需要）
// src/core/payload_type_registry.cc —— register_type 内同步：registered_[id] = true;
```

- [ ] **Step 4: Run test to verify it passes**

```bash
./build/bin/cpptlm_tests "[tlm_unit][registry]" -r compact    # 含既有 A-7 容量测试 ⇒ 分配起点不变
```

- [ ] **Step 5: Defer commit**

---

### Task 2: `is_transaction_type` / `type_name` 下沉到 `packet.hh`

**Files:**
- Modify: `include/core/packet.hh`（新增两个 inline 函数 + 依赖 `PacketType` 枚举）
- Modify: `include/core/tlm_unit_codec.hh`（改为委托，⛔ diff ≤ 2 行）

- [ ] **Step 1: Write the failing test**

```cpp
// test/test_tlm_unit_kernel.cc —— 追加
TEST_CASE("M5-AC9: type 判定下沉后语义不变", "[tlm_unit][codec][payload-type]") {
    REQUIRE(cpptlm::is_transaction_type(cpptlm::PKT_REQ));
    REQUIRE(cpptlm::is_transaction_type(cpptlm::PKT_RESP));
    REQUIRE_FALSE(cpptlm::is_transaction_type(cpptlm::PKT_CREDIT_RETURN));
    REQUIRE_FALSE(cpptlm::is_transaction_type(cpptlm::PKT_STREAM_DATA));
}
```

- [ ] **Step 2: Run test to verify it fails**

```bash
./build/bin/cpptlm_tests "[tlm_unit][codec]" -r compact   # 期望：编译失败（尚未下沉）
```

- [ ] **Step 3: Write minimal implementation**

```cpp
// include/core/packet.hh（PacketType 枚举之后）
inline bool is_transaction_type(PacketType t) { return t == PKT_REQ || t == PKT_RESP; }
inline const char* type_name(PacketType t);              // 4 值 switch（从 codec 原样搬）
// include/core/tlm_unit_codec.hh —— 改为委托：⛔ ≤ 2 行 diff
```

- [ ] **Step 4: Run test to verify it passes**

```bash
./build/bin/cpptlm_tests "[tlm_unit][codec]" -r compact
git diff --stat include/core/tlm_unit_codec.hh            # ⛔ ≤ 2 行
```

- [ ] **Step 5: Defer commit**

---

### Task 3: 边界校验谓词 + 四调用点接入

**Files:**
- Modify: `include/core/tlm_unit_packet_port.hh`（新增 `payload_type_registered` / `require_payload_type` + 4 个调用点）

- [ ] **Step 1: Write the failing test**

```cpp
// test/test_tlm_unit_packet_plane.cc —— 追加
TEST_CASE("M5-AC1: 已注册 type_id 的出向请求通过", "[tlm_unit][packet-plane][payload-type]") {
    const uint8_t tid = payload_type_registry::instance().register_type("__m5_pkt_plane_ok");
    // ... 构造 TxnBlock{handle=1, type_id=tid} 的出向包 ⇒ REQUIRE_NOTHROW(out.send(pkt))
}
TEST_CASE("M5-AC2: 未注册 type_id 的出向请求被拒", "[tlm_unit][packet-plane][payload-type]") {
    // ... type_id = 0xFE（未注册）⇒ REQUIRE_THROWS_WITH(out.send(pkt), ContainsSubstring("payload_type"))
}
```

- [ ] **Step 2: Run test to verify it fails**

```bash
./build/bin/cpptlm_tests "[tlm_unit][packet-plane][payload-type]" -r compact   # 期望：AC-2 必红（当前不校验）
```

- [ ] **Step 3: Write minimal implementation**

```cpp
// include/core/tlm_unit_packet_port.hh
    /// ⛔ 独立可搬家谓词（M4 迁移时只换调用点）
    static bool payload_type_registered(std::uint8_t id) {
        return payload_type_registry::instance().contains_id(id);
    }
    static void require_payload_type(const TxnBlock& tb) {
        if (!payload_type_registered(tb.type_id))
            throw TlmUnitBoundaryError(unit_name_, "payload_type 未注册（type_id=" + ... + "）");
    }
    // 4 个调用点：initiator.send / initiator.recvResp / target.recvReq / target.send
```

- [ ] **Step 4: Run test to verify it passes**

```bash
./build/bin/cpptlm_tests "[tlm_unit][packet-plane]" -r compact
```

- [ ] **Step 5: Defer commit**

---

### Task 4: 校验顺序（type → payload → handle → payload_type）

**Files:**
- Modify: `include/core/tlm_unit_packet_port.hh`（顺序调整 + type 判定接入）

- [ ] **Step 1: Write the failing test**

```cpp
TEST_CASE("M5-AC4: 非事务类型包走 type 分支（消息不含 payload_type）", "[tlm_unit][packet-plane][payload-type]") {
    // PKT_CREDIT_RETURN + 有 payload 对象 + 无 TxnBlockExt
    // ⇒ REQUIRE_THROWS_WITH(..., ContainsSubstring("非事务类型包"))
    // ⇒ AND 消息 NOT 含 "payload_type" / "缺失 payload"
}
TEST_CASE("M5-AC5: 事务包缺 TxnBlock 仍报「缺失 TxnBlock」", "[tlm_unit][packet-plane][payload-type]") {
    // 有 payload + 缺 TxnBlock ⇒ 消息含 "缺失 TxnBlock"，NOT 含 "payload_type"
}
```

- [ ] **Step 2: Run test to verify it fails**

```bash
./build/bin/cpptlm_tests "[tlm_unit][packet-plane][payload-type]" -r compact
```

- [ ] **Step 3: Write minimal implementation**

```cpp
// 顺序：1) nullptr 2) is_transaction_type 3) payload 存在 4) handle==0 5) payload_type
// ⛔ 序 2 必须在序 3/4/5 之前（X.18 V-18）; ⛔ 序 4 必须在序 5 之前（PPR-03）
```

- [ ] **Step 4: Run test to verify it passes**

```bash
./build/bin/cpptlm_tests "[tlm_unit][packet-plane]" -r compact    # ⛔ PPR-03 必绿
```

- [ ] **Step 5: Defer commit**

---

### Task 5: 拒绝路径不泄漏（池计数守护）

**Files:**
- Test: `test/test_tlm_unit_packet_plane.cc`（新增用例）

- [ ] **Step 1: Write the failing test**

```cpp
TEST_CASE("M5-AC12: payload_type 拒绝后池计数归零", "[tlm_unit][packet-plane][payload-type]") {
    const size_t before = PacketPool::get().current_usage();
    Packet* pkt = PacketPool::get().acquire();   // type_id 未注册
    REQUIRE_THROWS(out.send(pkt));
    REQUIRE(PacketPool::get().current_usage() == before);   // ⛔ 新判定必须在 send 的既有 try 内
}
```

- [ ] **Step 2: Run test to verify it fails**
- [ ] **Step 3: Write minimal implementation**（若 Task 3 已把判定放进 try 内 ⇒ 本 Task 为守护用例，无需改实现）
- [ ] **Step 4: Run test to verify it passes**
- [ ] **Step 5: Defer commit**

---

### Task 6: 既有 fixture 迁移（PPR-09 + 默认 type_id）

**Files:**
- Modify: `test/test_tlm_unit_packet_plane.cc`（`PPR-09` 的 `type_id = 7` → 静态注册常量；默认 0 的边界 fixture 显式注册）

- [ ] **Step 1: Write the failing test**（迁移后既有 `[tlm_unit][packet-plane]` 全绿即通过；本 Task 是**迁移**，不是新增能力）
- [ ] **Step 2: Run test to verify it fails**（迁移前：`type_id = 7` 未注册 ⇒ M5 判定会拒绝 ⇒ 既有 PPR-09 必红）
- [ ] **Step 3: Write minimal implementation**

```cpp
// namespace-scope 静态注册（⛔ 运行期注册不可用：A-7 已把单例填满 256）
namespace { const uint8_t kM5TestPayloadTypeId = payload_type_registry::instance().register_type("tlm_unit.test.payload"); }
```

- [ ] **Step 4: Run test to verify it passes**

```bash
./build/bin/cpptlm_tests "[tlm_unit][packet-plane]" -r compact    # ⛔ PPR-09 必绿
```

- [ ] **Step 5: Defer commit**

---

### Task 7: 空注册表行为（方案 R）+ canonical 注册路径

**Files:**
- Modify: `include/core/tlm_unit_packet_port.hh`（⛔ 语义已含：registry 为空同样拒绝 ⇒ **本 Task 多为断言与文档化**）
- Test: `test/test_tlm_unit_packet_plane.cc`（空注册表行为断言）

- [ ] **Step 1: Write the failing test**

```cpp
TEST_CASE("M5-AC15: registry 为空时边界拒绝（不因没人注册过而放行）", "[tlm_unit][packet-plane][payload-type]") {
    // ⛔ 单例是进程级且 A-7 会填满 ⇒ 本用例用「未注册 id」等效表达：
    //   「registry 中无此 id ⇒ 拒绝」在 registry 满/空两种状态下语义一致
    REQUIRE_THROWS_WITH(out.send(pkt_with_unregistered_id), ContainsSubstring("payload_type"));
}
```

- [ ] **Step 2: Run test to verify it fails**
- [ ] **Step 3: Write minimal implementation**（Task 3 已实现 ⇒ 本 Task 补断言 + 在 design/improvement 记录 canonical 注册路径 = 业务模块在构造期 `register_type`）
- [ ] **Step 4: Run test to verify it passes**
- [ ] **Step 5: Defer commit**

---

### Task 8: 零回归 + 冻结面 + 零注册 + delta spec 合并

**Files:**
- Verify: `openspec/changes/cpptlm-tlm-unit-payload-type-validation/specs/tlm-unit-packet-plane/spec.md`（delta 载体）
- Verify: 冻结面 4 路径 + `--list-types` 基线

- [ ] **Step 1: Write the failing test**（验证型 Task，无新增测试）
- [ ] **Step 2: Run test to verify it fails**
- [ ] **Step 3: Write minimal implementation**（若前序 Task 已满足 ⇒ 无需改码）
- [ ] **Step 4: Run test to verify it passes**

```bash
./build/bin/cpptlm_tests "[tlm_unit]" "[tlm_unit][packet-plane]" "[tlm_unit][poc]" "[simmodule]" -r compact
git diff --name-only <base> -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h include/bundles/pcie_tlp_bundle.hh include/tlm/gpu/pcie_display_device.hh   # ⛔ 空
./build/bin/cpptlm_sim --list-types | diff - <(git show <base>:...)   # ⛔ 零新增类型
openspec validate cpptlm-tlm-unit-payload-type-validation --strict   # = valid
```

- [ ] **Step 5: Defer commit**

---

## AC → Task 映射

| AC | Task |
|---|---|
| AC-1 / AC-2 / AC-3 | 3 |
| AC-4 / AC-5 | 4 |
| AC-6 / AC-7 | 1 |
| AC-8 / AC-9 / AC-10 / AC-13 / AC-14 | 8（+ 2 的 codec diff 约束） |
| AC-11 | 6 |
| AC-12 | 5 |
| AC-15 | 7 |

## 风险与对策

| 风险 | 对策 |
|---|---|
| **误拒**（生产零注册 ⇒ 上线即全红） | AC-15（registry 为空也拒绝是**裁定**而非疏漏）+ 配套 canonical 注册路径 + AC-8 零回归 |
| **顺序回归** | AC-4 / AC-5 的变异测试 + PPR-03 守护 |
| **A-7 容量** | ⛔ 不改分配起点（方案 D）⇒ AC-7 守护 |
| **M4 先落地** | 谓词独立可搬家；M4 立项时复核落点（登记在 objective §5 row 6b） |
