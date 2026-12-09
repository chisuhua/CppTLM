# B-9 · Step 6 端口双绑守卫

> **change**: `cpptlm-step6-portpair-double-bind-guard`（`openspec/changes/` · proposal 11 AC · delta = `port-type-system` ADDED）
> **来源**: `.rddf/improvements/cpptlm-step6-portpair-double-bind-guard.md`（5 段 + 11 AC · metis 1 轮已回填 · 用户 2026-12-09 批准）
> **设计**: `openspec/changes/cpptlm-step6-portpair-double-bind-guard/design.md`（本文只排执行顺序，取舍在 design）
> **执行纪律**: 每个 Step 4 前先 `cmake --build build -j2`（避免旧 binary 假绿）

## 目标

`PortPair` 构造无条件 `bind` + Step 6 不查 `isBound()` ⇒ 1→N 裸 src 与带标签端复用会**静默覆盖**既有 pair。本 change 在 Step 6 建 pair 前对**两端**做 `isBound()` 硬校验，并把唯一触发它的 `configs/wildcard_patterns.json` 改写成合法形态。

## 关键设计（实施前锁死，详见 design）

1. **落点**：`if (src_port && dst_port)` 分支内、`processed_connections.count(...)` 判否分支、`make_unique<PortPair>` **之前**；失败 `continue` 且不 `insert` / 不 `setDelay`。
2. **两端都判**（dst 端为**防御性**：带标签 dst 路径实测走 Step 7b 不可达）；消息 `端口已被绑定，拒绝静默覆盖既有 PortPair（src 已绑定|未绑定 / dst 已绑定|未绑定）: <src> -> <dst>`（**两端侧别都进消息**，AC-5 三要素），经既有 `fail_hard`（stderr + `connection_failed` + `instantiateAll` false）。
3. **配置**：`configs/wildcard_patterns.json` 改 `group:cpus → shared_l1`（4→1，裸 dst），删 `shared_l1 → group:mems`；`mem0/mem1` 保留为未连接模块。
4. **实测面**：全量 `B9_DIAG` 诊断确认 Step 6 双绑**仅** `wildcard_patterns` 一处；`example_emitter_soc` / `cep_mesh_e2e` / `cep_ssp_e2e` / `library_cpu_demo` 走 Step 7b / exposed，**不触发** ⇒ 不处置（不移 `configs/invalid/`、不改生成器）。
5. **不修** Step 7b 缺口（只登记）；⛔ 不改 `simmodule-nested:91` / PortPair 语义。

---

### Task 0: 基线与落点核实

**Files:**
- Verify: `src/core/module_factory.cc`（Step 6 文本锚）· `configs/wildcard_patterns.json` · `include/core/simple_port.hh:38`

- [x] **Step 1: 记录基线**（当前应全绿 —— 双绑是**静默**的，现状装配返回 true）

```bash
cmake --build build -j2
./build/bin/cpptlm_tests "[e2e][config][new-configs][wildcard]" -r compact   # 期望：绿（证明静默覆盖当前不报错）
./build/bin/cpptlm_tests "[simmodule][exposed]" -r compact                   # AC-7 基线
```

- [x] **Step 2: 核实落点顺序**（anchor 文本，⛔ 不用行号）

```bash
grep -n 'if (src_port && dst_port)' -A 12 src/core/module_factory.cc
grep -n 'bool isBound() const' include/core/simple_port.hh
```

- [x] **Step 3: 无实现**（本 Task 只取证）

- [x] **Step 4: 确认基线数**（记录 `[e2e][config][new-configs]` 与 `[simmodule]` 的 assertions 数，供后续对比「不减少」）

- [x] **Step 5: Defer commit**

---

### Task 1: 负例/正控先行（AC-1 / AC-2 / AC-5）

**Files:**
- Modify: `test/test_load_new_configs.cc`

- [x] **Step 1: Write the failing tests**

```cpp
// 复用 test_tlm_unit_directional_cycle.cc:151 的 capture_stderr（dup/dup2）—— 判据 AC-5
namespace {
json inline_cfg(std::initializer_list<std::pair<const char*, const char*>> mods,
                const json& connections) { /* 组装 modules/connections 的最小配置 */ }
}

TEST_CASE("B-9: 1 裸 src -> N dst ⇒ 双绑硬错误（src 端）", "[e2e][config][new-configs][b9]") {
    // 负例 A：{"src":"shared_l1","dst":"group:mems"}（mems = [mem0, mem1]）
    // 期望：instantiateAll == false；captured stderr 同时含「端口已被绑定」「src」「shared_l1」
}
TEST_CASE("B-9 AC-2 现状锁定: 带标签 dst 走 Step 7b ⇒ 不触发（无自动 dst 负例）", "[e2e][config][new-configs][b9]") {
    // 现状锁定：两条连接都指向 x.0（带标签 dst 复用）⇒ 装配**成功**（走 Step 7b）
    // 若该路径将来改走 Step 6 ⇒ 本用例转红 ⇒ 须补 dst 端负例
}
TEST_CASE("B-9 正控：同模块不同端口 / 裸名 N→1 ⇒ 不误报", "[e2e][config][new-configs][b9]") {
    // 正控 C：a.0 -> x.0 与 a.1 -> x.1（CPUTLM/CrossbarTLM）
    // 正控 D：group:cpus -> shared_l1（4→1 裸 dst）
    // 期望：instantiateAll == true
}
```

- [x] **Step 2: Run test to verify it fails**

```bash
cmake --build build -j2 && ./build/bin/cpptlm_tests "[e2e][config][new-configs][b9]" -r compact
# 期望：负例 A 红（当前 instantiateAll 仍 true）；现状锁定 + 正控 C/D 绿
```

- [x] **Step 3: Write minimal implementation**（本 Task 只写测试；实现见 Task 2）

- [x] **Step 4..5: 略**（红状态保留到 Task 2）

---

### Task 2: Step 6 两端守卫（AC-1 / AC-2 / AC-6）

**Files:**
- Modify: `src/core/module_factory.cc`（Step 6 唯一落点）

- [x] **Step 1: 复用 Task 1 的负例**（无新增测试）

- [x] **Step 2: 确认仍红**（`./build/bin/cpptlm_tests "[e2e][config][new-configs][b9]" -r compact`）

- [x] **Step 3: Write minimal implementation**

```cpp
                    } else {
                        // ── B-9：两端 isBound() 守卫（ADR-X.15 决策 2b；⛔ 不得降级为 warning）──
                        const bool src_bound = src_port->isBound();
                        const bool dst_bound = dst_port->isBound();
                        if (src_bound || dst_bound) {
                            fail_hard(std::string("端口已被绑定，拒绝静默覆盖既有 PortPair（") +
                                      (src_bound ? "src" : "dst") + "）: " + src_full +
                                      " -> " + dst_full);
                            continue;   // 不建 pair / 不 setDelay / 不 insert processed
                        }
                        processed_connections.insert(conn_key);
                        port_pairs_.push_back(std::make_unique<PortPair>(src_port, dst_port));
                        src_port->setDelay(latency);
```

- [x] **Step 4: Run test to verify it passes**

```bash
cmake --build build -j2 && ./build/bin/cpptlm_tests "[e2e][config][new-configs][b9]" -r compact   # 负例转绿、正控仍绿
```

- [x] **Step 5: Defer commit**

---

### Task 3: `wildcard_patterns.json` 改写 + 断言同步（AC-4）

**Files:**
- Modify: `configs/wildcard_patterns.json` · `test/test_load_new_configs.cc`

- [x] **Step 1: Write the failing test**（先改断言，再改配置 ⇒ 中间态必红）

```cpp
// (1) has_group_ref：src 或 dst 含 "group:"
// (2) REQUIRE(shared_l1->getPortManager().getUpstreamPorts().size() == 4);
//     for (auto* p : ...) REQUIRE(p->isBound());
// (3) 4 个 cpus_N：getDownstreamPorts().size() == 1 且 isBound()
```

- [x] **Step 2: Run test to verify it fails**（旧配置：4 显式连接 ⇒ upstream=4 但 `shared_l1→mems` 的双绑使其下游被劫持；断言 `upstreamPorts.size()==4` 可能已真 ⇒ 以 `group:` 在 src 的断言先红）

- [x] **Step 3: Write minimal implementation**

```json
"connections": [
  { "src": "group:cpus", "dst": "shared_l1", "latency": 1, "bandwidth": 50 }
]
```

- [x] **Step 4: Run test to verify it passes**

```bash
cmake --build build -j2
./build/bin/cpptlm_tests "[e2e][config][new-configs]" -r compact    # 含 bulk：7 配置全绿
```

- [x] **Step 5: Defer commit**

---

### Task 4: 破坏面取证（AC-11；不处置 example_emitter_soc）

**Files:**
- 无代码改动（诊断探针临时加、用完即删；不提交）

- [x] **Step 1: B9_DIAG 全量诊断（已完成 2026-12-09）**：在 Step 6 `if (src_port && dst_port)` 判否分支、`make_unique<PortPair>` 前，`getenv("B9_DIAG")` 开启且 `src_port->isBound() || dst_port->isBound()` 时打 stderr（探针用完已删，`module_factory.cc` 零 diff）。跑 `B9_DIAG=1 ./build/bin/cpptlm_tests`（全量 2656 cases）⇒ 唯一冲突 `shared_l1 -> mem1`；`nic_a.1` / `xbar.2` / `xbar.3` / `cpu0_l2cache.l1_0` 零触发（走 Step 7b）。

- [x] **Step 2: 结论**：Step 6 双绑仅 `wildcard_patterns` 一处；`example_emitter_soc` / `cep_mesh_e2e` / `cep_ssp_e2e` / `library_cpu_demo` 不触发 ⇒ **不处置**（不移 `configs/invalid/`、不改 `examples/generate_via_emitter.py`）。

- [x] **Step 3: 证据载体**：design §5 + 本 Task 记录（verifier 按此验 AC-11；⛔ 不得仅凭静态 grep 断言破坏面）。

- [x] **Step 4: 清理确认**：`grep -rn 'B9_DIAG' src/ test/ configs/` 命中 0（探针无残留；⛔ `module_factory.cc` 的 diff 含本 change 的**守卫**改动，非探针残留）。

- [x] **Step 5: Defer commit**

---

### Task 5: 登记（AC-8 / AC-9）

**Files:**
- Modify: `.rddf/roadmap/objectives/obj-tlm-unit-assembly.md`（§5 row 7 + B-9 行备注）

- [x] **Step 1..3: 写登记**：Step 7b 缺口行含 `Step 7b` / `req_out` 文本锚（⛔ 行号）；B-9 行备注「json-assembly D3b 先落地 ⇒ 关闭」

- [x] **Step 4: 验证**：`grep -c 'Step 7b' obj-...md` ≥ 1 且无新增行号引用

- [x] **Step 5: Defer commit**

---

### Task 6: 检查清单（AC-3 / AC-7 / 契约 / 冻结面）

- [x] **检查清单**（⛔ 无红可写，不套 TDD 5 步）

```bash
cmake --build build -j2
# ① AC-3：全量 OFF 路径
./test.sh --mode off
cmake --build build --target validate_topology
# ② AC-7：不误伤既有守卫（文本 grep 应各命中 1 次）
grep -c 'TlmUnit Packet 端口已被绑定' src/core/module_factory.cc
grep -c 'internal_port->isBound() || peer_stream_port->isBound()' src/core/module_factory.cc
./build/bin/cpptlm_tests "[simmodule][exposed]" -r compact
# ③ 契约
openspec validate cpptlm-step6-portpair-double-bind-guard --strict      # valid
# ④ 冻结面
git diff --name-only -- include/core/simple_port.hh openspec/specs/simmodule-nested/spec.md   # 期望空
```

## AC → Task 映射

| AC | Task |
|---|---|
| AC-1 | 1（负例 A + 正控 C/D）、2（实现） |
| AC-2 | 1（现状锁定；dst 端为防御性）、2（实现两端判） |
| AC-3 | 6 ① |
| AC-4 | 3（①②③④） |
| AC-5 | 1（capture_stderr 三要素断言）、2 |
| AC-6 | 2（落点/顺序）、6 ④ |
| AC-7 | 6 ② |
| AC-8 | 5 |
| AC-9 | 5 |
| AC-10 | delta spec（已落）+ 6 ③ |
| AC-11 | 4（B9_DIAG 全量取证） |
