# design · B-9 Step 6 端口双绑守卫

> **change**: `cpptlm-step6-portpair-double-bind-guard`
> **上游**: `.rddf/improvements/cpptlm-step6-portpair-double-bind-guard.md`（5 段 + 11 AC · metis 1 轮已回填）
> **本文不含新决策** —— 决策真源 = `ADR-X.15` 决策 2b（建 pair 前两侧 `isBound()` 硬校验）+ `ADR-X.23` F-19；本文只写**怎么实施**。

## 1. 问题定位

`PortPair` 构造**无条件** `bind`（`include/core/simple_port.hh:48-53`）：

```cpp
PortPair(SimplePort* a, SimplePort* b) : side_a(a), side_b(b) {
    side_a->bind(this, 0);   // ⛔ 覆盖既有 pair，零报错
    side_b->bind(this, 1);
}
```

而 Step 6 通用路径（`src/core/module_factory.cc`，文本锚 `if (src_port && dst_port)` → `processed_connections.insert` → `make_unique<PortPair>`）**不查** `isBound()` ⇒ 第二次绑定把第一次覆盖掉：flit 只走最后一个 `PortPair` 的对端。

**双绑的精确条件**（不是「任何 1↔N」）：

| 形态 | 是否双绑 | 原因 |
|---|---|---|
| **裸名 src → N dst**（`shared_l1 → group:mems`） | ✅ src 端 | src default 端口按 `src_full` 在 dst 循环**外**建一次 |
| 裸名 N src → 1 dst | ❌ | dst default 端口按 `(src,dst)` 在循环**内**建 ⇒ 每条连接一个新端口 |
| **带标签端口**（`xbar.2` / `x.0`）被 ≥2 次命中，**且该端口经 Step 6 解析** | ✅ 命中端 | 带标签走 `getDownstreamPort(label)` / `getUpstreamPort(label)` ⇒ 复用同一对象。⚠️ ChStream 模块的 dotted 端口由 **Step 7b** 处理，Step 6 里 `getXxxPort` 返回 null ⇒ **不触发**（实测见 §5） |

隐患在 `configs/wildcard_patterns.json`（1 裸 src → 2 dst）。⚠️ **实测（2026-12-09）**：`example_emitter_soc` / `cep_mesh_e2e` / `cep_ssp_e2e` / `library_cpu_demo` 的 dotted 端口（`xbar.2` / `nic_a.1` / `cpu0_l2cache.l1_0`）走 **Step 7b** 或 exposed 内部路径，**Step 6 拿不到 PortPair 端口 ⇒ 不触发本守卫**（全量诊断仅 `shared_l1 -> mem1` 一处；详见 §5）。

## 2. 守卫实现

### 2.1 落点与顺序契约（AC-6）

```cpp
if (dst_hard_fail) continue;

if (src_port && dst_port) {                                  // ⛔ isBound() 只能在此分支内
    auto conn_key = std::make_pair(src_full, dst_full);
    if (processed_connections.count(conn_key)) {
        DPRINTF(...);                                        // 既有去重：跳过
    } else {
        // ── B-9：两端 isBound() 守卫（ADR-X.15 决策 2b）──
        const bool src_bound = src_port->isBound();
        const bool dst_bound = dst_port->isBound();
        if (src_bound || dst_bound) {
            fail_hard(std::string("端口已被绑定，拒绝静默覆盖既有 PortPair（") +
                      (src_bound ? "src" : "dst") + "）: " + src_full + " -> " + dst_full);
            continue;                                        // 不建 pair / 不 setDelay / 不 insert
        }
        processed_connections.insert(conn_key);
        port_pairs_.push_back(std::make_unique<PortPair>(src_port, dst_port));
        src_port->setDelay(latency);
        ...
    }
}
```

四条不可动的约束：

1. **在 `if (src_port && dst_port)` 之内** —— 上提到分支外会在 `src_port`/`dst_port` 为 null 时解引用。
2. **在 `processed_connections.count(...)` 判否分支内** —— 重复连接（同 `(src,dst)`）走既有「跳过」语义，不算双绑。
3. **失败分支 `continue` 且不 `insert` / 不 `setDelay`** —— 否则污染去重键、给未建的 pair 设延迟。
4. **两端都判**（AC-2，**防御性**）—— 只判 src 会漏掉「带标签 dst 多次命中」；⚠️ 该形态实测**不可达**（带标签端口走 Step 7b/exposed，Step 6 里 PortManager 端口 count=0），仍两端都判以防 Resolver 行为变化。

### 2.2 消息格式（AC-1/AC-2/AC-5 可机检）

`[ModuleFactory] 端口已被绑定，拒绝静默覆盖既有 PortPair（src 已绑定|未绑定 / dst 已绑定|未绑定）: <src_full> -> <dst_full>`

- **两端侧别都进消息**（AC-5：stderr 须同时含 `src` 与 `dst` 字面）—— 各自标注「已绑定 / 未绑定」，一眼看出哪端冲突、哪端正常。
- 经既有 `fail_hard`（`module_factory.cc:748-751`）⇒ stderr 前缀 `[ModuleFactory] ` + `connection_failed = true`；`instantiateAll` 末尾按 `connection_failed` 返回 false。
- 侧别字面量与 `src` / `dst` 全文都进 stderr ⇒ 测试可断言三者同时出现（AC-5）。

### 2.3 为什么必须 fail_hard 而不是 warning（R4）

warning 之后仍会 `bind` ⇒ 覆盖照旧发生，缺陷只是从「静默」变成「有声地静默」。契约（delta ADDED）写明 SHALL NOT 降级。

## 3. 配置改写：`configs/wildcard_patterns.json`（AC-4）

### 3.1 为什么 `group:` 必须从 `dst` 挪到 `src`

- 旧形态 `shared_l1 → group:mems`：**1 src → 2 dst** ⇒ 同一 `shared_l1` default downstream 端口被 bind 两次 ⇒ 双绑源。
- 新形态 `group:cpus → shared_l1`：**4 src → 1 dst**，dst 是裸名且在连接循环内逐条新建 ⇒ 4 个独立 `shared_l1` upstream 端口、各绑一次 ⇒ 合法，且**保留 `group:` 展开形态**（该配置的存在意义就是测 wildcard/group 展开）。
- ⛔ 不可用 `shared_l1.0` / `shared_l1.1` 表达「1→N」：Step 6 早于 Step 7a mirror，`getDownstreamPort("0")` 为 null ⇒ 只 WARN 丢弃 ⇒ 配置变空壳（正是 AC-4「防空壳」要防的）。

### 3.2 新配置

```json
"connections": [
  { "src": "group:cpus", "dst": "shared_l1", "latency": 1, "bandwidth": 50 }
]
```

- `mem0` / `mem1` 模块保留但**不再连接**（improvement「可保留为未连接模块」）；`shared_l1 → group:mems` 删除。
- 展开后：`shared_l1` 有 **4** 个 upstream 端口，全部 `isBound()`；4 个 `cpus_N` 各有 1 个 downstream 端口且 `isBound()`。

## 4. 测试改动 `test/test_load_new_configs.cc`（AC-4 / AC-1 / AC-2 / AC-5）

| 改动 | 判据 |
|---|---|
| `has_group_ref` 断言从「只看 `dst`」改为「`src` 或 `dst` 含 `group:`」 | 新形态 group 在 src |
| 新增：`getUpstreamPorts().size() == 4` 且**全部** `isBound()` | AC-4 ①②（展开数 == 自建端口数，无 silent drop） |
| 新增：4 个 `cpus_N` 各 `getDownstreamPorts().size() == 1` 且 `isBound()` | AC-4 ②（每端口确被绑定） |
| **不减少**任何既有 `REQUIRE` | AC-4 ③ |
| 新增负例 A：inline JSON `{"src":"shared_l1","dst":"group:mems"}`（1 裸 src → 2 dst）⇒ `instantiateAll` **false** + stderr 含「端口已被绑定」+「src」+ `shared_l1` | AC-1(a) |
| **现状锁定**（非负例）：inline JSON 两条连接共享 `x.0`（带标签 dst 复用）⇒ **装配成功**（带标签端口走 Step 7b ⇒ Step 6 拿不到 ⇒ 不触发守卫）；若该路径将来改走 Step 6，本用例转红 ⇒ 须补 dst 端负例 | AC-2（防御性，无自动负例） |
| 新增正控 C：`a.0 -> x.0` 与 `a.1 -> x.1`（同模块不同端口）⇒ true | AC-1(b) / AC-10 场景② |
| 新增正控 D：裸名 N→1（如 `group:cpus → shared_l1` 本身）⇒ true | AC-1(b) |
| stderr 捕获复用 `test/test_tlm_unit_directional_cycle.cc:151` 的 `capture_stderr`（dup/dup2） | AC-5 |

⚠️ 负例的模块类型选择：用 **CPUTLM + CacheTLM/MemoryTLM**（与 wildcard 配置同族，走 Step 6 通用路径）；⛔ 不用 `TlmUnit`（TlmUnit 在 Step 5/6 有独立硬错误分支，会干扰归因）。

## 5. 破坏面实测（AC-11 取证；⛔ 不处置 example_emitter_soc）

**静态普查会误报**：dotted 端口（`xbar.2` / `nic_a.1` / `cpu0_l2cache.l1_0`）在 JSON 里跨 entry 复用同一标签，静态看像双绑；但实测它们**不走 Step 6** —— ChStream 模块的 dotted 端口由 **Step 7b**（`ch_req_out[src][idx]` / `ch_req_in[dst][idx]`）处理，Step 6 的 `getDownstreamPort(label)` / `getUpstreamPort(label)` 对这些端口返回 null ⇒ 不建 PortPair、不触发守卫。

**诊断探针实测（`B9_DIAG`，全量 2656 cases）**：Step 6 `PortPair` 建前 `isBound()` 冲突**仅** `shared_l1 -> mem1` 一处（`wildcard_patterns.json` 的 `shared_l1 → group:mems`）。`example_emitter_soc` / `cep_mesh_e2e` / `cep_ssp_e2e` / `library_cpu_demo` **零触发**，`[cep]` 659 cases + `test_param_alignment`（装配 56 配置）全绿 ⇒ B-9 后它们**仍合法装配**。

**成立条件与边界（为何 dst 端当前不可达）**：`SimObject::getPortManager()` 是 **lazy-create**（`include/core/sim_object.hh:244-248` —— 首次调用才 `port_manager = make_unique<PortManager>()`），而 `hasPortManager()` 只看 `port_manager != nullptr`。Step 5 的 `port_creations` 落地条件正是 `hasPortManager()`（`src/core/module_factory.cc:868-886`）⇒ ChStream 模块（`CacheTLM` / `MemoryTLM` / `CrossbarTLM` 等）在该时刻 `hasPortManager()==false` ⇒ 带标签端口**不落地** ⇒ Step 6 的 `getUpstreamPort(label)` / `getDownstreamPort(label)` 恒 null ⇒ 走 Step 7b / exposed。
⚠️ **该结论对「构造期即建 PortManager 标签端口」的类型不成立** —— 当前全仓无此类类型（`addUpstreamPort` / `addDownstreamPort` 的调用方仅 `src/core/module_factory.cc` 的 5 处），但若将来出现（某模块在构造期注册带 label 的端口），带标签端将**真经 Step 6 解析** ⇒ dst 端守卫立即变可达 ⇒ 届时须补 dst 端负例（AC-2 回归为决定性）。本 change 的**现状锁定用例**即为此设的护栏。

**结论**：
- **不处置 `example_emitter_soc`**（不移入 `configs/invalid/`、不改 `examples/generate_via_emitter.py`、不改输出路径）。
- 其 `group:compute → xbar.2` 等「多成员 → 同一 xbar 端口」是 **Step 7b 的既有行为**（可能有同样的静默覆盖缺口，但那是 objective §5 row 7 的独立议题，**不属 B-9**）。

## 6. 登记项（AC-8 / AC-9）

- **Step 7b 缺口**（`ch_req_out[src_name][src_idx]` 两处 `make_unique<PortPair>` 无守卫 + 单端口 `idx=0`）：登记进 `.rddf/roadmap/objectives/obj-tlm-unit-assembly.md` §5 同表（row 7 已具名），本 change **不修**；用文本锚（`Step 7b` / `req_out` 二次绑定），⛔ 不用行号。
- **关闭条件**：若 `cpptlm-tlm-unit-json-assembly` 的 D3b（binder tag）先落地并覆盖 Step 6 绑定语义 ⇒ B-9 关闭、不另立（写进 objective 该行备注）。

## 7. 文件面

| 路径 | 动作 |
|---|---|
| `src/core/module_factory.cc` | Modify：Step 6 两端 `isBound()` 守卫（唯一实现点） |
| `configs/wildcard_patterns.json` | Modify：`group:cpus → shared_l1`，删 `shared_l1 → group:mems` |
| `test/test_load_new_configs.cc` | Modify：断言同步 + 正负控 + stderr 断言 |
| `openspec/changes/<name>/specs/port-type-system/spec.md` | Create：ADDED requirement（2 scenarios） |
| `.rddf/roadmap/objectives/obj-tlm-unit-assembly.md` | Modify：Step 7b 登记 + B-9 关闭条件 |

**冻结面**：⛔ 不改 `simmodule-nested:91`；⛔ 不改 Step 7b / Step 7c 既有守卫；⛔ 不改 `PortPair` / `SimplePort` 绑定语义；⛔ 不新增 JSON 字段。

## 8. 风险与回滚

| 风险 | 档次 | 对策 |
|---|---|---|
| 加守卫后其它配置连带红 | 已实测排除 | 全量 `B9_DIAG` 诊断仅 `wildcard_patterns` 1 处 Step 6 双绑；dotted 端口（example_emitter/cep/library）走 Step 7b 不触发 ⇒ 加守卫后全量无新红（AC-11 取证） |
| 只判 src ⇒ dst 双绑静默 | 中 | AC-2 负例 B（带标签 dst）+ 正控 D |
| 误伤 Step 7b/7c | 中 | AC-7 文本 grep + `[simmodule][exposed]` 全绿 |
| 负例空绿（无正控） | 中 | AC-1/AC-2 各带正控（C/D） |
| 空壳配置蒙混 | 中 | AC-4 ① 断言 upstream 端口数 == 展开数 |
| 守卫位置错（nullptr 解引用） | 高 | AC-6 的顺序契约 + 代码评审锚点 |

**回滚**：守卫一处 + 一个配置（`wildcard_patterns`） + 测试断言 ⇒ 可独立 revert；revert 后双绑恢复静默（既有行为），不影响其它 change 的绿门。
