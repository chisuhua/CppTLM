# cpptlm-tlm-unit-kernel Implementation Plan

> **For agentic workers:** Implement task-by-task with the TDD 5-step structure (`Red → Green → Refactor → Verify → Record`). Each task has a checkbox list; tick as you go. 判据编号 = `openspec/changes/archive/2026-12-03-cpptlm-tlm-unit-kernel/proposal.md` 的 `## Acceptance`（A-1~A-31）。

**Goal:** 把事务身份收敛成**唯一真源（全局 `TransactionTracker`）+ 唯一线上投影（POD `TxnBlock`）**，并落地 `TlmUnit` 事务边界（容器/节点统一、外部只暴露 Packet、缺身份 fail-loud）。

**Architecture:** 决策源 = `docs/adr/ADR-X.20-tlm-unit-transaction-kernel.md`（Accepted，2026-12-02 修订版，D1~D9）；实施形态 = `openspec/changes/archive/2026-12-03-cpptlm-tlm-unit-kernel/design.md`；逐族/逐项裁决 = `docs/architecture/15-tlm-unit-architecture.md` §4。三个薄载体共用同一 `TxnBlock`：payload extension（外部 Packet 跳）· Bundle 扁平字段（壳内 ChStream 跳）· 账本条目。

**Tech Stack:** C++17 · Catch2 v3.7.0 · TLM 2.0 stub（`tlm_extension<T>`）· CMake 显式源列举（`src/` 禁 GLOB，`test/` 例外）

**范围边界（严格）:** 只覆盖 ADR Phase 1（P1 判据子集 A-1~A-31）。聚合（P2）· `TxnBoundary`（P3）· 时间层（P4）· 流水化叶子包壳（P5 前置）· 容器迁移（P6）· RTL 拍字段改名 **不在本 plan 内**。实施中若发现必须动这些语义 ⇒ **停下**，按 `plan_drift` 反馈，不得自行扩范围。

**基线 commit（A-12/A-13 的判据依赖）:**
```bash
- 基线（base）: origin/main → 3735f9fdb684d03a2c0720f8eb3f8f36aeed6b1f
```
（写入本行后不再改；测试通过 `TLM_UNIT_BASELINE_COMMIT` 读取，缺省 `git merge-base origin/main HEAD`；若 merge-base == HEAD 则退回上述钉死基线。）

---

## File Structure

| File | 动作 | Responsibility |
|---|---|---|
| `include/core/txn_block.hh` | 新建 | POD `TxnBlock`（8 字段）+ `to_block()`/`from_block()` 唯一转换对 + `validate_block()`（**不依赖 `tlm/`**） |
| `include/ext/txn_block_ext.hh` | 新建 | `TxnBlockExt : tlm_extension<TxnBlockExt>`（唯一 extension）+ `get_txn_block()`/`replace_txn_block()`（**依赖 `tlm/` ⇒ 落 `ext/`**） |
| `include/framework/transaction_tracker.hh` | 重写 | 唯一真源：`TxnRecord` · 内部 mutex · `allocate_handle` / `upsert` / `with_record` / `remove` / `contains` / `next_issued_` · **删 `payload_`** |
| `include/bundles/cache_bundles_tlm.hh` | 改版 | `CacheReqBundle`/`CacheRespBundle` 身份字段（删 1 / 改名 3 / 新增 5）+ 谓词迁移 |
| `include/ext/transaction_context_ext.hh` | 退役身份 | 移除 `transaction_id`/`parent_id`/`fragment_id`/`fragment_total`；`trace_log` 归账本 |
| `include/core/sim_object.hh` | 同批 | `TransactionInfo` 身份字段移除 |
| `include/core/packet.hh` | 改向 | 6 个 helper 指向 `TxnBlock`；**删两处静默回退**；`clone_for_split()`；`payload_resize` 注释 |
| `include/rtl/fragment_mapper.hh` | 改向 | `TxnBlock → beat_*`（RTL 字段不改名） |
| `include/core/tlm_unit.hh` | 新建 | `TlmUnit : SimModule`（`tick()` 非 final + `on_tick()`）+ 叶子形态 A/B/C + `InboundMode` |
| `include/core/tlm_unit_codec.hh` | 新建 | 双模式 codec + 回声覆写 + 三态水位 + 单 outstanding + 发送失败检查 |
| `include/core/tlm_unit_error.hh` | 新建 | `TlmUnitBoundaryError`（模板 `"[TlmUnit:<name>] <what>"`） |
| `include/core/payload_type_registry.hh` + `src/core/payload_type_registry.cc` | 新建 | 单一定义单元的 `type_id` 注册表（`0..255`，第 257 个抛） |
| `src/CMakeLists.txt` | 修改 | `CORE_SOURCES` 显式列举 `core/payload_type_registry.cc` |
| `test/CMakeLists.txt` | 修改 | ctest 表显式注册 `[tlm_unit]` |
| `test/test_tlm_unit_kernel.cc` | 新建 | A-1~A-31 的判据用例（含守卫与共享断言函数） |

---

## Task 1: `TxnBlock`（唯一投影）+ `TransactionTracker` 升级（唯一真源）

**Files:** `include/core/txn_block.hh` + `include/ext/txn_block_ext.hh`（新建）· `include/framework/transaction_tracker.hh`（重写）· `test/test_tlm_unit_kernel.cc`（新建，`[tlm_unit][txn_block]` / `[tlm_unit][tracker]`）

**判据:** A-6③ · A-21 · A-24 · A-25 · A-27 · A-31

- [ ] **Step 1 (Red) — 写用例**

```cpp
// test/test_tlm_unit_kernel.cc（本 task 片段）
#include "core/txn_block.hh"
#include "framework/transaction_tracker.hh"
#include <type_traits>

TEST_CASE("TxnBlock 是 POD 且全 0", "[tlm_unit][txn_block]") {
    static_assert(std::is_trivially_copyable_v<TxnBlock>);
    static_assert(std::is_standard_layout_v<TxnBlock>);
    TxnBlock b{};
    REQUIRE(b.handle == 0); REQUIRE(b.parent == 0);
    REQUIRE(b.sibling_index == 0); REQUIRE(b.sibling_total == 0);  // 全 0 哨兵（ADR V-21）
    REQUIRE(b.completion == 0); REQUIRE(b.type_id == 0);
    REQUIRE(b.len == 0); REQUIRE(b.flags == 0);
    REQUIRE(sizeof(TxnBlock) <= 32);   // 8+8+1*5+2 (+padding)
}

TEST_CASE("Tracker: handle 严格单调且不复用", "[tlm_unit][tracker]") {
    auto& t = TransactionTracker::instance();
    t.reset_for_testing_or_fail();                 // 账本非空 ⇒ 抛（见 Step 2）
    uint64_t a = t.allocate_handle();
    uint64_t b = t.allocate_handle();
    REQUIRE(a != 0); REQUIRE(b > a);
    REQUIRE_FALSE(t.contains(a));                  // allocate 与 upsert 分离
}

TEST_CASE("Tracker: 跨 release 无裸 payload 指针（A-25）", "[tlm_unit][tracker]") { /* 见 Step 2 */ }

TEST_CASE("Tracker: 上界与单写者（A-24④/A-31）", "[tlm_unit][tracker]") {
    auto& t = TransactionTracker::instance();
    t.set_next_handle_for_testing((1ULL << 62) - 1);
    REQUIRE_THROWS(t.allocate_handle());           // 触顶 ⇒ 抛，不回绕
    t.set_next_handle_for_testing(1);
    t.set_owner_tag_for_testing(reinterpret_cast<const void*>(0xdead));  // 伪造「别的 DSO」
    REQUIRE_THROWS(t.allocate_handle());
    t.set_owner_tag_for_testing(nullptr);          // 恢复本 DSO
}
```

- [ ] **Step 2 (Green) — 实现**

`include/core/txn_block.hh`（POD + 转换对；注释按仓内体例写中文 + 作者/日期）：

```cpp
struct TxnBlock {                       // POD：仅数据，无虚函数
    uint64_t handle        = 0;
    uint64_t parent        = 0;
    uint8_t  sibling_index = 0;
    uint8_t  sibling_total = 0;   // 全 0 哨兵；真实事务由 ingress/父置 >= 1
    uint8_t  completion    = 0;         // 0 NONE / 1 REASSEMBLE / 2 AGGREGATE
    uint8_t  type_id       = 0;
    uint16_t len           = 0;
    uint8_t  flags         = 0;
};

```

`include/ext/txn_block_ext.hh`（**唯一** extension；依赖 `tlm/` ⇒ 必须落 `ext/`）：

```cpp
class TxnBlockExt : public tlm::tlm_extension<TxnBlockExt> {
public:
    TxnBlock block{};
    tlm_extension_base* clone() const override { return new TxnBlockExt(*this); }
    void copy_from(const tlm_extension_base& ext) override {
        block = static_cast<const TxnBlockExt&>(ext).block;
    }
};
TxnBlock get_txn_block(const tlm::tlm_generic_payload& p);          // 缺 ⇒ 全 0
void replace_txn_block(tlm::tlm_generic_payload& p, const TxnBlock& b);  // delete 旧指针（B-13）
```

`to_block()`/`from_block()` 的 Bundle 侧重载放在 **Task 2 之后**（Task 2 才有 Bundle 字段）；本 task 只做 extension 侧 `get_txn_block(payload)` / `replace_txn_block(payload, block)`（后者负责 delete 旧指针，B-13）。

`validate_block(const TxnBlock&, const char* unit_name)`：A-21 的九条非法值全部抛 `TlmUnitBoundaryError`。

`TransactionTracker` 改造要点：

```cpp
struct TxnRecord { TxnBlock id; uint64_t arrived_mask = 0; uint64_t deadline = 0;
                   bool cancelled = false; bool is_complete = false;
                   std::vector<std::pair<std::string,uint64_t>> hop_log; };   // 无 payload_
class TransactionTracker {
    mutable std::mutex mu_;
    std::map<uint64_t, TxnRecord> transactions_;
    std::map<uint64_t, std::vector<uint64_t>> parent_child_map_;
    uint64_t next_handle_ = 1;      // 0 = invalid；上界 < 2^62
    uint64_t next_issued_ = 1;      // 单调水位（A-20 判据）
    const void* owner_tag_ = &owner_tag_sentinel_;   // 单写者判据（A-31）
public:
    uint64_t allocate_handle();                      // 锁内 + 上界 + owner 检查
    void upsert(const TxnBlock& b);                  // 不改 handle；推进 next_issued_
    bool contains(uint64_t h) const;
    bool with_record(uint64_t h, const std::function<void(const TxnRecord&)>& fn) const;
    void remove(uint64_t h);
    void reset_for_testing_or_fail();                // 账本非空 ⇒ 抛（A-24③ (a)）
    void set_next_handle_for_testing(uint64_t v);
    void set_owner_tag_for_testing(const void* t);   // nullptr ⇒ 恢复本 DSO
};
```

⚠️ **删** `TransactionRecord::payload_` 与 `create_transaction(payload, ...)`（后者改为 `allocate_handle` + `upsert`；既有调用点见 `test/test_phase5_modules.cc` / `test_phase6_regression.cc` / `test_phase7_transaction_lifecycle.cc` / `test_phase8_performance_stress.cc` / `include/framework/debug_tracker.hh` ⇒ 同 task 内改完）。

⚠️ `with_record` 的回调**不得**回调 tracker（自死锁）—— 注释写明。

- [ ] **Step 3 (Refactor)** 提取 `validate_block()` 到 `txn_block.hh`（codec 复用）；把 owner 判定收成一个 `bool is_owner_dso() const`。

- [ ] **Step 4 (Verify)**
```bash
./build.sh && ./build/bin/cpptlm_tests "[tlm_unit][txn_block]" && ./build/bin/cpptlm_tests "[tlm_unit][tracker]"
./build/bin/cpptlm_tests "[phase5],[phase6],[phase7],[phase8]"   # tracker 既有使用者不回归
grep -n "tlm_generic_payload\*" include/framework/transaction_tracker.hh   # 期望 0 命中
```
**A-27（并发）**：`-fsanitize=thread` 构建跑 `[tlm_unit][tracker]`（若 CI 无 TSAN ⇒ 退化为「N 线程并发 `allocate_handle` 无重复」，并在 `design.md` 声明）。

- [ ] **Step 5 (Record)** 勾 `tasks.md` Task 1；`design.md` §2.2 若与实现有偏差 ⇒ 同步（**只改实施形态，不改决策**）。

---

## Task 2: `Cache*Bundle` 身份字段改版 + 全仓使用者迁移

**Files:** `include/bundles/cache_bundles_tlm.hh`（改版）· 51 个 `Cache*Bundle` 使用者 · `include/rtl/fragment_mapper.hh` · `include/core/txn_block.hh`（补 Bundle 侧 `to_block`/`from_block`）

**判据:** A-23 · A-29

- [ ] **Step 1 (Red) — 先写映射/禁词/往返用例**

```cpp
TEST_CASE("Bundle 身份字段与 TxnBlock 逐项对应（A-23）", "[tlm_unit][bundle]") {
    bundles::CacheReqBundle r{};
    r.txn_handle = 7; r.parent_handle = 3; r.sibling_index = 1; r.sibling_total = 4;
    r.completion = 1; r.type_id = 9; r.payload_len = 0x1234; r.flags = 0;
    TxnBlock b = to_block(r);
    REQUIRE(b.handle == 7); REQUIRE(b.parent == 3); REQUIRE(b.sibling_index == 1);
    REQUIRE(b.sibling_total == 4); REQUIRE(b.completion == 1);
    REQUIRE(b.type_id == 9); REQUIRE(b.len == 0x1234); REQUIRE(b.flags == 0);

    bundles::CacheReqBundle r2{};
    from_block(b, r2);
    REQUIRE(r2.txn_handle.read() == 7); REQUIRE(r2.sibling_total.read() == 4);
}
TEST_CASE("Bundle 无事务级 fragment 字段且拍语义保留（A-23②③）", "[tlm_unit][bundle]") {
    // ① 源码级：见 Step 4 的 grep（注释除外）
    bundles::CacheRespBundle resp{};
    resp.first = ch_bool(true); resp.last = ch_bool(false);
    REQUIRE(resp.first.read()); REQUIRE_FALSE(resp.last.read());
}
```

- [ ] **Step 2 (Green) — 改头 + 按编译错误逐点迁移**

`CacheReqBundle` / `CacheRespBundle` 字段（顺序即内存顺序，便于对账）：

```cpp
ch_uint<64> txn_handle;      // 原 transaction_id
ch_uint<64> parent_handle;   // 原 parent_id
ch_uint<8>  sibling_index;   // 原 fragment_id（语义改为「同父序号」）
ch_uint<8>  sibling_total;   // 原 fragment_total（语义改为「同父总数」）
ch_uint<8>  completion;      // 新增
ch_uint<8>  type_id;         // 新增
ch_uint<16> payload_len;     // 新增
ch_uint<8>  flags;           // 新增
// 业务字段保持不变：address/size/is_write/data；响应侧 data/is_hit/error_code/first/last
```

谓词迁移：`is_root()` ⇒ `parent_handle.read() == 0`；`is_first_fragment()` / `is_last_fragment()` ⇒ 响应侧用 `first`/`last`，请求侧用 `sibling_index`/`sibling_total`（并**改名**为 `is_first_sibling()` / `is_last_sibling()` —— 旧名带「fragment」字样，与 A-23② 的禁词口径冲突）。

⚠️ **迁移纪律**：改头后**一次编译**拿到全部错误点，逐点改；⛔ 不得先加新字段、留旧字段过渡（那会产生两套并存的中间态，A-23② 会红）。

⚠️ **`payload_len` 与 `size` 不是双重真值**：`payload_len` = `payload->data` 有效字节（传输语义，壳的）；`size` = 请求大小（协议语义，叶子的）。迁移时**不得**把一个赋给另一个。

- [ ] **Step 3 (Refactor)** `FragmentMapper` 改向 `TxnBlock → beat_*`：删除 `resp_pkt->set_transaction_id(beat.tid)`；RTL 侧拍字段**不改名**。

- [ ] **Step 4 (Verify)**
```bash
./build.sh -j4
grep -nE "\b(parent_id|fragment_id|fragment_total)\b" include/bundles/cache_bundles_tlm.hh   # 期望 0（注释除外）
grep -rn "txn_handle\|parent_handle" include/bundles/{cr,dma,pcie_dllp,dgpu}_bundles_tlm.hh  # 期望 0（A-29 其余族不承载）
./build/bin/cpptlm_tests "[cep]" && ./build/bin/cpptlm_tests "[pcie]"
```
**A-29** 逐族核：`Cr*`(8-bit) / `Dma*`(32-bit tag) / `PcieTlpBundle`(32-bit trans_id) / `PcieDllp*` / `Dgpu*` ⇒ 不得出现 `txn_handle`。

- [ ] **Step 5 (Record)** 勾 `tasks.md` Task 2；把实际迁移文件数写进 commit message（影响面登记）。

---

## Task 3: 旧载体退役（唯一真源判据）

**Files:** `include/ext/transaction_context_ext.hh` · `include/core/sim_object.hh` · `include/core/packet.hh` · `include/rtl/fragment_mapper.hh` · 15 个 `TransactionContextExt` 使用者

**判据:** A-22 · A-13（正向面：这些文件**必须**有 diff）

- [ ] **Step 1 (Red) — 先写「不再存在」的行为用例**

```cpp
TEST_CASE("Packet 身份 helper 不再静默回退 stream_id（A-22③）", "[tlm_unit][packet]") {
    Packet p;                                    // 无 TxnBlockExt
    p.stream_id = 42;
    REQUIRE(p.get_transaction_id() == 0);        // 回退已取消 ⇒ 0（不是 42）
    REQUIRE(p.get_group_key() == 0);
}
TEST_CASE("set_transaction_id 不再自动建 TransactionContextExt（A-22④）", "[tlm_unit][packet]") {
    Packet p;
    p.set_transaction_id(7);
    TransactionContextExt* ext = nullptr;
    REQUIRE_FALSE(p.payload && p.payload->get_extension(ext));
}
```

- [ ] **Step 2 (Green) — 逐个退役**

| 载体 | 动作 |
|---|---|
| `TransactionContextExt::transaction_id/parent_id/fragment_id/fragment_total` | 删除（`trace_log`/`source_module`/`type`/`priority` 保留但不跨边界） |
| `TransactionInfo`（`sim_object.hh:39-48`） | 身份四字段删除 |
| `Packet::get_transaction_id/set_transaction_id/get_parent_id/set_fragment_info/is_fragmented/get_group_key` | 改指向 `TxnBlockExt`（读不到 ⇒ 0，**不**回退 `stream_id`） |
| `Packet::add_trace` | 改指向账本 `hop_log`（直连 `TransactionTracker::record_hop`） |
| `Packet::stream_id` | 保留为**链路序号**语义（可写可读，但不再被身份路径读取） |

`fragment_mapper.hh` 的 `TransactionContextExt` 依赖改为 `TxnBlock`（`beat_*.txn_handle` 从 `block.handle` 派生）。

- [ ] **Step 3 (Refactor)** 删掉 `transaction_context_ext.hh` 内的 `is_fragmented()/get_group_key()` 等身份谓词（若已无调用者）；保留 `TraceEntry` 类型供账本使用。

- [ ] **Step 4 (Verify)**
```bash
./build.sh -j4
grep -nE "\b(transaction_id|parent_id|fragment_id|fragment_total)\b" include/ext/transaction_context_ext.hh   # 期望 0（注释除外）
grep -n "return stream_id" include/core/packet.hh                                                            # 期望 0
grep -n "create_transaction_context" include/core/packet.hh                                                  # 期望 0
./build/bin/cpptlm_tests "[cep]" && ./build/bin/cpptlm_tests "[pcie]" && ./build/bin/cpptlm_tests "[dgpu_soc_timing]"
```
**A-22①** 逐项处置表（真源 §4.6）12 行逐行取证；`ingress` 白名单（`design.md` §8）落表。

- [ ] **Step 5 (Record)** 勾 `tasks.md` Task 3；补 `design.md` §8 的白名单表格（条目数 + 理由）。

---

## Task 4: `TlmUnit` 基类（容器/节点统一）

**Files:** `include/core/tlm_unit.hh`（新建）· `include/core/tlm_unit_error.hh`（新建）

**判据:** A-1 · A-18

- [ ] **Step 1 (Red)**
```cpp
TEST_CASE("TlmUnit 派生关系与 tick 可覆写（A-1）", "[tlm_unit]") {
    static_assert(std::is_base_of_v<SimModule, TlmUnit>);
    static_assert(!std::is_base_of_v<ChStreamModuleBase, TlmUnit>);
    // TickOverrideProbe 定义在文件作用域 ⇒ 本文件编译通过即证 tick() 非 final
    TickOverrideProbe probe;
    REQUIRE(probe.tickCalls == 0);               // on_tick() 默认空实现，不计数
}
TEST_CASE("零子单元 ⇒ on_tick 恰好一次（A-18①）", "[tlm_unit]") {
    CountingUnit u("u0");
    for (int i = 0; i < 3; ++i) u.tick();
    REQUIRE(u.onTickCalls == 3);                 // ⛔ 不因空集合早退
}
```

- [ ] **Step 2 (Green)**
```cpp
class TlmUnit : public SimModule {
public:
    void tick() override {                       // 非 final：给子类留逃生门
        for (auto& [name, child] : children()) if (child) child->tick();
        on_tick();
    }
protected:
    virtual void on_tick() {}                    // 叶子/容器自身行为
};
```
`SimModule` 既有的子模块遍历 API 以 `sim_module.hh` 实际签名为准（`internal_factory` / `getAllInstances()`）；**若发现必须改 `SimModule`** ⇒ 停下走 `plan_drift`（超出本 change）。

`TlmUnitBoundaryError` 消息模板 `"[TlmUnit:<name>] <what>"`；`<name>` 取**装配路径**（`internal_path`，A-18③）。

- [ ] **Step 3 (Refactor)** 把叶子形态 A/B/C 收成三个小的 attach 函数（`attachChStreamLeaf` / `attachPacketLeaf` / 纯壳），`CPPTLM_TESTING` 门沿用 `addInstanceForTesting`。

- [ ] **Step 4 (Verify)**
```bash
./build.sh && ./build/bin/cpptlm_tests "[tlm_unit]"
./build/bin/cpptlm_tests "[pcie]"      # PcieEndpointIP 的 INV-3 定序不受影响
```

- [ ] **Step 5 (Record)** 勾 `tasks.md` Task 4。

---

## Task 5: 边界 codec（4 条分水岭 + 三态水位 + 单 outstanding）

**Files:** `include/core/tlm_unit_codec.hh`（新建）· `include/core/tlm_unit.hh`（接入口）· `test/test_tlm_unit_kernel.cc`

**判据:** A-2 · A-3 · A-4 · A-5 · A-19 · A-20 · A-26 · A-30

- [ ] **Step 1 (Red) — 先写共享断言函数 + 两条分水岭 + 三态**
```cpp
static void run_external_boundary_semantics(TlmUnit& unit, const char* unit_name) {
    // A-2：两种叶子**同一个**断言组
    REQUIRE(unit.sendRequest(make_req(/*handle=*/0)) == 1);      // ingress 分配
    REQUIRE(unit.onTickCalls == 1);
    const Packet* resp = unit.lastResponse();
    REQUIRE(resp != nullptr);
    TxnBlock b = get_txn_block(*resp);
    REQUIRE(b.handle == unit.lastIssuedHandle());                 // I3 回声
    REQUIRE(b.type_id == /*req.type_id*/); REQUIRE(b.len == /*req.len*/);
}
TEST_CASE("Packet 直连叶子边界语义（A-2）", "[tlm_unit][codec]") { auto u = make_packet_leaf("pkt0"); run_external_boundary_semantics(u, "pkt0"); }
TEST_CASE("壳包 ChStream 叶子边界语义（A-2）", "[tlm_unit][codec]") { auto u = make_shell_leaf("sh0");  run_external_boundary_semantics(u, "sh0"); }

TEST_CASE("strict 缺 TxnBlock ⇒ fail-loud（A-3）", "[tlm_unit][codec]") {
    Unit u("u");
    REQUIRE_THROWS_WITH(u.decodeResponse(make_resp_without_block()),
                        Catch::Matchers::ContainsSubstring("u"));
}
TEST_CASE("壳内哨兵 txn_handle==0 ⇒ fail-loud（A-4）", "[tlm_unit][codec]");
TEST_CASE("回声不匹配 ⇒ fail-loud；叶子漏写由壳覆写兜底（A-19）", "[tlm_unit][codec]");
TEST_CASE("迟到响应不 fail-loud；凭空大 handle ⇒ fail-loud（A-20）", "[tlm_unit][codec]");
TEST_CASE("单 outstanding：第二笔在途 ⇒ fail-loud（A-30）", "[tlm_unit][codec]");
TEST_CASE("send() 返回 false ⇒ fail-loud；正常发送不抛（A-26）", "[tlm_unit][codec]");
```

- [ ] **Step 2 (Green) — 内核 4 段**

```cpp
// ① 外部入（strict / ingress）
TxnBlock ingress(const Packet& pkt, const char* name) {
    TxnBlock b = get_txn_block(pkt);                     // 缺 ⇒ 全 0
    if (b.handle == 0) {
        if (mode_ == InboundMode::strict) throw TlmUnitBoundaryError(name, "missing TxnBlock");
        b.handle = tracker().allocate_handle();          // ingress 豁免（白名单见 design §8）
    }
    validate_block(b, name);                             // A-21
    tracker().upsert(b);                                 // 推进 next_issued_
    return b;
}
// ② 壳内出
void emitToLeaf(const TxnBlock& b, CacheReqBundle& out) { from_block(b, out); }
// ③ 叶子出（壳收到响应）
TxnBlock receiveFromLeaf(const CacheRespBundle& in, const char* name) {
    TxnBlock got = to_block(in);
    if (got.handle == 0) throw TlmUnitBoundaryError(name, "missing txn_handle in shell response");
    if (outstanding_ && got.handle != outstanding_->handle)
        throw TlmUnitBoundaryError(name, "echo mismatch");      // A-19②
    if (!tracker().contains(got.handle) && got.handle >= tracker().next_issued())
        throw TlmUnitBoundaryError(name, "unknown handle (orphan)");   // A-20②
    TxnBlock out = *outstanding_;                                 // ★ 壳强制覆写
    from_block(out, response_bundle_);                            // 叶子漏写无害
    return out;
}
// ④ 外部出
void emitToExternal(Packet& pkt, const TxnBlock& b) { replace_txn_block(pkt, b); /* handle 不变 */ }
```

**单 outstanding**：`std::optional<TxnBlock> outstanding_`；发出前 `if (outstanding_) throw ...`，响应落地后 `reset()`。

**发送失败**：`OutputStreamAdapter::send()` 返回值必须检查；`false` ⇒ `TlmUnitBoundaryError(name, "send failed")`（A-26）。

- [ ] **Step 3 (Refactor)** 把「三态判别」收成 `enum class HandleState { InLedger, Late, Unknown };` + `classify(h)`，让 A-20 的三个用例直接断言分类结果（比断言异常更可读）。

- [ ] **Step 4 (Verify)**
```bash
./build.sh && ./build/bin/cpptlm_tests "[tlm_unit][codec]"
./build/bin/cpptlm_tests "[tlm_unit]" -r compact
```
**A-30 的证伪性自检**：临时把 A-19②（echo mismatch）改成「一律覆写不校验」⇒ A-19② 用例**必须变红**；改回。

- [ ] **Step 5 (Record)** 勾 `tasks.md` Task 5；`design.md` §3 与实现同步。

---

## Task 6: 载荷注册表 + 构建接线

**Files:** `include/core/payload_type_registry.hh` + `src/core/payload_type_registry.cc`（新建）· `src/CMakeLists.txt` · `test/CMakeLists.txt`

**判据:** A-7 · A-8 · A-14

- [ ] **Step 1 (Red)**
```cpp
TEST_CASE("注册表：幂等 / 异名 / 第 257 个抛（A-7）", "[tlm_unit][registry]") {
    auto& r = PayloadTypeRegistry::instance();
    uint8_t a = r.register_type("read");
    REQUIRE(r.register_type("read") == a);          // 幂等
    REQUIRE(r.register_type("write") != a);         // 异名不同 id（排除恒返回 0）
    for (int i = r.size(); i < 256; ++i) r.register_type("t" + std::to_string(i));
    REQUIRE_THROWS(r.register_type("overflow"));    // 第 257 个
}
```
A-8：两个 TU 的全局注册在 `main` 前可见（用一个 `test_tlm_unit_kernel.cc` + 一个 header-only 的注册 TU 断言）。

- [ ] **Step 2 (Green)** `PayloadTypeRegistry`（Meyers singleton，`static std::map<std::string,uint8_t>` + `next = 0`），`register_type` 在 `next > 255` 时抛 `std::runtime_error`（**不设未注册哨兵**，见 `design.md` §6）。

- [ ] **Step 3 (Refactor)** 把 `--list-types` 相关注释补一句「本表是模块类型，不是 payload 类型」（B-16），避免后人误接。

- [ ] **Step 4 (Verify)**
```bash
grep -n "core/payload_type_registry.cc" src/CMakeLists.txt     # 命中（禁 GLOB）
grep -n "tlm_unit" test/CMakeLists.txt                          # 命中（ctest 显式注册）
./build/bin/cpptlm_tests "[tlm_unit][registry]"
./build/bin/cpptlm_sim --list-types | wc -l                     # 与基线一致（A-15）
```

- [ ] **Step 5 (Record)** 勾 `tasks.md` Task 6。

---

## Task 7: `clone_for_split()` + `payload_resize` 注释 + extension 生命周期

**Files:** `include/core/packet.hh` · `test/test_tlm_unit_kernel.cc`

**判据:** A-9 · A-10 · A-11 · A-25

- [ ] **Step 1 (Red)**
```cpp
TEST_CASE("clone_for_split 深拷贝且 TxnBlock 逐位相等（A-11）", "[tlm_unit][packet]");
TEST_CASE("extension 不跨 release 存活；同 Packet 存活期可读（A-10）", "[tlm_unit][packet]");
TEST_CASE("payload_resize 必须先于写数据（A-9）", "[tlm_unit][packet]");
```

- [ ] **Step 2 (Green)**
  - `clone_for_split()`：逐字段拷贝 + `payload` 深拷贝 + `TxnBlockExt` 克隆（`handle` 不变 ⇒ I2）。
  - `payload_resize`：**只加注释**（「必须先于写数据：`set_data_length` 是 delete+new+memset」），行为不动。
  - extension 生命周期：`acquire → attach → release → acquire ⇒ nullptr`；替换点统一走 `replace_txn_block()`（旧指针 delete，B-13）。

- [ ] **Step 3 (Refactor)** 把「attach/替换/读取」三个操作收成三个自由函数，禁止零散 `set_extension` 调用。

- [ ] **Step 4 (Verify)**
```bash
./build.sh && ./build/bin/cpptlm_tests "[tlm_unit][packet]"
./build.sh --debug && ./build/bin/cpptlm_tests "[tlm_unit][packet]"   # ASan（USE_ASAN=ON）干净
```

- [ ] **Step 5 (Record)** 勾 `tasks.md` Task 7。

---

## Task 8: 范围/冻结守卫 + 文档同步 + 全量回归

**Files:** `test/test_tlm_unit_kernel.cc`（守卫用例）· `docs/architecture/15-tlm-unit-architecture.md` · `docs/architecture/02-transaction-architecture.md`

**判据:** A-12 · A-13 · A-15 · A-16 · A-17

- [ ] **Step 1 (Red) — 守卫用例（钉基线，禁 `git diff HEAD`）**
```cpp
static std::string run_git(const std::string& args) {
    std::string cmd = "git " + args; FILE* f = popen(cmd.c_str(), "r");
    if (!f) throw std::runtime_error("git failed: " + cmd);      // ⛔ 不得判成「未改动」
    std::string out; char buf[512]; while (fgets(buf, sizeof buf, f)) out += buf;
    if (pclose(f) != 0) throw std::runtime_error("git rc!=0: " + cmd);
    return out;
}
static std::string baseline() {
    const char* e = std::getenv("TLM_UNIT_BASELINE_COMMIT");
    return e ? std::string(e) : run_git("merge-base origin/main HEAD");
}
TEST_CASE("4 个冻结头零 diff（A-12）", "[tlm_unit][guard]") { /* git diff --name-only <base> -- ... */ }
TEST_CASE("范围纪律正反两面（A-13）", "[tlm_unit][guard]") {
    // 零 diff：event_queue.hh / pcie_endpoint_ip.hh / 4 冻结头
    // 必须有 diff：transaction_context_ext.hh / cache_bundles_tlm.hh / packet.hh
}
```

- [ ] **Step 2 (Green)** 文档两处：
  - `15-tlm-unit-architecture.md` 的 **P1 行**加固定文本（含 change 名 + 日期）；
  - `02-transaction-architecture.md` §10 交叉引用改成新载体。

- [ ] **Step 3 (Refactor)** 把守卫的路径清单收成 `static const char* const kFrozen[]` / `kMustChange[]` 两个数组（可读 + 单一真源）。

- [ ] **Step 4 (Verify)**
```bash
./build.sh && ./test.sh --mode off
./build/bin/cpptlm_tests "[tlm_unit]"
./build/bin/cpptlm_tests "[cep]","[pcie]","[dgpu_soc_timing]"
grep -n "P1 .*cpptlm-tlm-unit-kernel" docs/architecture/15-tlm-unit-architecture.md
bash scripts/test/docs_sync_check.sh --strict
python3 scripts/test/agents_md_lint.py --all --strict
openspec validate cpptlm-tlm-unit-kernel --strict
```

- [ ] **Step 5 (Record)** 勾 `tasks.md` Task 8；`design.md` §9 的技术债与 backlog 复核（不得有未登记的 TODO）。

---

## 自检（Self-Review）

- [ ] 31 条 AC 每条都有**工具证据**（不是读代码推断）——存在性类（A-1/A-6/A-14）只作辅助。
- [ ] 凡「fail-loud」判据都有**正向配套**（A-2/A-10/A-19/A-20/A-26）。
- [ ] 无恒真判据（A-7 的「两个 TU 同名」已弃用；A-31 用注入钩子而非 dlopen）。
- [ ] `git diff` 类判据全部钉基线，无 `git diff HEAD`。
- [ ] Bundle 改版与使用者迁移**同一 commit**（A-17），无两套字段并存的中间态。
- [ ] 遗留清扫：无 TODO / 注释掉的代码 / 临时日志 / 被 skip 的测试 / 未替换的 mock；`ingress` 白名单条目数为显式值。

## 变更历史

- 2026-12-02 v1：初版（基于退役的 `TxnIdExt`/`ProtoMetaExt`）—— 已作废，勿引用。
- 2026-12-02 v2：按 `ADR-X.20` 修订版重排 —— 身份层整体重做（T1~T3），边界层改用 `TxnBlock`（T4~T5），新增守卫正反两面（T8）。
