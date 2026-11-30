# cep-ssp-l3-wiring Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 让「用户自定义 SSP 声明」在**生产装配路径**上被真实消费 —— 消除「参数被静默忽略而配置仍为绿」的假绿面，并把运行期出口做成四类可分。

**Architecture:** `SspDrivenProtocolEngine` 自身接受 `params.ssp_id` / `params.event_map_ref`（与既有 6 引擎同型 · 零新模块类型）⇒ 装配方（`src/core/module_factory.cc` 的 Step 7.5 桥绑定步）在桥实例的 `protocol_version` 为 `user:<ssp-id>` 形态时，解析合并后的 SSP 声明面 + 事件映射文件并调用 `set_ssp_tables()` 注入；注入失败 fail-closed 判红；作用域外的引擎不注入、不红但可观测。事件映射落**新免授权区** `configs/cep_event_maps/user/`（`include/tlm/cep/ssp_event_maps.json` 零改动 ⇒ `ADR-CEP-07A` 例外集口径不破）。

**Tech Stack:** C++17 · header-only CEP 实现层（`include/tlm/cep/*.hh`）· nlohmann/json · Catch2 v3 · OpenSpec（`openspec/changes/cep-ssp-l3-wiring/`）· Bash（`scripts/`）· Python 3（生成器 `tools/ssp_gen_topology.py`）。

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `include/tlm/cep/ssp_driven_protocol_engine.hh` | 引擎：param 声明（读取即声明）· 四类出口计数 · 洞命中族（唯一）· 无据 `coherent` 修正 |
| `include/core/param_admission.hh` | 参数准入表：登记 `SspDrivenProtocolEngine` ⇒ 未知键检查生效 |
| `include/tlm/cep/channel_dependency_graph.hh` | `DeclaredInstance` 补 `protocol_version` 字段 + 解析行（schema 零变更）|
| `src/core/module_factory.cc` | 注入点：`ssps_doc` 提升函数作用域 · 桥绑定步注入 · 跨一致性 · 收尾 post-pass 归类 |
| `configs/cep_event_maps/user/mesh_cap_ssp.events.json` | user 协议的「回调 → SSP 事件」映射（`cep-ssp-event-maps/v1`）|
| `configs/cep_templates/ssp_l3_minimal.template.json` | L3 最小载体模板（3 模块：`w` + `ssp0` + `home`）|
| `configs/cep_ssp_l3_minimal.json`（+ `.provenance.json`）| 生成物（入库）|

### Tests

| File | Responsibility |
|---|---|
| `test/test_cep_ssp_driven_engine.cc`（既有 · 扩展）| 引擎层：param 声明 · 四类出口计数 · 洞命中族唯一 · 无据 `coherent` · 判别力（两份 SSP）|
| `test/test_cep_ssp_l3_wiring.cc`（新）| 装配层：注入成功 · 注入 fail-closed（固定红因签名）· 跨一致性红 · 作用域外不红 · 准入表登记 · `DeclaredInstance.protocol_version` 解析 · 零回归守护 |

### Scripts / Docs

| File | Responsibility |
|---|---|
| `scripts/cep/ssp_l3_run.sh`（新）| 一条命令：生成 → 洞检 → 仿真器 → 4 件套 → 断言（`--run` / `--verify-committed` / `--reproduce`）|
| `scripts/test/cep_ssp_runtime_check.sh`（改）| 扩 A-7：L3 生产接线判据（注入成立 · 零回归守护）|
| `include/tlm/cep/AGENTS.md` · `configs/AGENTS.md` · `scripts/README.md` · `docs/REPO-MAP.md` · `docs/guide/cep-ssp-e2e-demo.md` | 文档同步 |

---

### Task 1: 引擎 param 声明 + 准入表登记（消除「静默零效」）

**Files:**
- Modify: `include/tlm/cep/ssp_driven_protocol_engine.hh`（新增 `on_config_loaded()` + 两个 `std::string` 成员）
- Modify: `include/core/param_admission.hh`（准入表加一行）
- Test: `test/test_cep_ssp_l3_wiring.cc`

- [x] **Step 1: Write the failing test**

在 `test/test_cep_ssp_l3_wiring.cc` 新建（Catch2 v3 头为 `<catch2/catch_test_macros.hpp>`）：

```cpp
#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "core/param_admission.hh"
#include "tlm/cep/ssp_driven_protocol_engine.hh"

using nlohmann::json;

TEST_CASE("[cep][ssp][l3] 引擎 param 声明：读取即声明（ssp_id / event_map_ref）", "[cep][ssp][l3]") {
    tlm::cep::SspDrivenProtocolEngine eng("ssp0", nullptr);
    eng.set_config(json{{"ssp_id", "mesh_cap_ssp"},
                         {"event_map_ref", "configs/cep_event_maps/user/mesh_cap_ssp.events.json"}});
    REQUIRE(eng.ssp_id() == "mesh_cap_ssp");
    REQUIRE(eng.event_map_ref() == "configs/cep_event_maps/user/mesh_cap_ssp.events.json");
}

TEST_CASE("[cep][ssp][l3] 准入表登记 ⇒ 未知键装配期失败", "[cep][ssp][l3]") {
    REQUIRE(cpptlm::is_param_admitted("SspDrivenProtocolEngine"));
}
```

- [x] **Step 2: Run test to verify it fails**

Run: `./build.sh && ./build/bin/cpptlm_tests "[cep][ssp][l3]" -s`
Expected: **编译失败**（`ssp_id()` / `event_map_ref()` 不存在）或断言失败（`is_param_admitted` 返回 false）。

- [x] **Step 3: Write minimal implementation**

`include/tlm/cep/ssp_driven_protocol_engine.hh` —— 在 `public:` 区加：

```cpp
        // ── 参数声明（读取即声明 · ADR-X.17 D-1）─────────────────────────
        //   ⛔ 两个键**必填**（无默认值）⇒ 缺键 ⇒ 装配期 ParamValidationError
        //   ⇒ 消除「参数被静默忽略而配置仍为绿」。
        void on_config_loaded() override {
            load_param("ssp_id", ssp_id_);
            load_param("event_map_ref", event_map_ref_);
        }

        const std::string& ssp_id() const { return ssp_id_; }
        const std::string& event_map_ref() const { return event_map_ref_; }
```

并在 `private:` 区加成员 `std::string ssp_id_;` 与 `std::string event_map_ref_;`。

⚠️ 既有成员 `std::string ssp_id_;`（`:264`）已存在 ⇒ **复用它**，只新增 `event_map_ref_`；`on_config_loaded()` 里 `load_param("ssp_id", ssp_id_)` 会覆盖 `set_ssp_tables()` 之前由调用方设的值 ⇒ **注入顺序要求**：装配方**先** `set_config`（读参）**后** `set_ssp_tables`（注入），二者不可颠倒。

`include/core/param_admission.hh` —— 在准入表字面量内加一行：

```cpp
        // ── change `cep-ssp-l3-wiring`（SYN-4 S1）────────────────────────
        //   `SspDrivenProtocolEngine`：`ssp_id` / `event_map_ref` 两个必填键
        //   ⇒ 未知键检查生效 ⇒ 消除「参数被静默忽略」的假绿面。
        "SspDrivenProtocolEngine",
```

- [x] **Step 4: Run test to verify it passes**

Run: `./build.sh && ./build/bin/cpptlm_tests "[cep][ssp][l3]" -s`
Expected: **PASS**（2 cases）。

⚠️ 准入后该类型**无 `params` 也必须加载一次**（`src/core/module_factory.cc:455-462`）⇒ `ssp_id` 变必填 ⇒ 若有 config 未写该键 ⇒ 装配期红 ⇒ 由 Task 6 的「零回归守护」用例覆盖。

- [x] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

---

### Task 2: `DeclaredInstance` 补 `protocol_version`（schema 零变更）

**Files:**
- Modify: `include/tlm/cep/channel_dependency_graph.hh:229-245`（结构体）+ `:278-285`（解析函数）
- Test: `test/test_cep_ssp_l3_wiring.cc`

- [x] **Step 1: Write the failing test**

```cpp
#include "tlm/cep/channel_dependency_graph.hh"

TEST_CASE("[cep][ssp][l3] DeclaredInstance 解析 protocol_version", "[cep][ssp][l3]") {
    const json j{{"instances", json::array({{
        {"id", "mesh_cap"},
        {"family", "user-defined"},
        {"protocol_version", "user:mesh_cap_ssp"},
    }})}};
    const auto d = tlm::cep::parse_channel_declaration(j);
    REQUIRE(d.instances.size() == 1);
    REQUIRE(d.instances[0].protocol_version == "user:mesh_cap_ssp");
}
```

- [x] **Step 2: Run test to verify it fails**

Run: `./build.sh && ./build/bin/cpptlm_tests "[cep][ssp][l3]" -s`
Expected: **编译失败**（`DeclaredInstance` 无 `protocol_version` 成员）。

- [x] **Step 3: Write minimal implementation**

`include/tlm/cep/channel_dependency_graph.hh` —— 结构体 `DeclaredInstance` 内加一行（放在 `family` 之后）：

```cpp
    /// 规范版本（per `ADR-CEP-11` §3 锁定表；user-defined 形态为 `user:<ssp-id>`）
    /// ⇒ 装配期据此判定「本实例是否绑定用户自定义 SSP」。
    /// ⚠️ schema 侧**零变更**（`include/tlm/cep/protocol_instance.schema.json` 已 `required` 该键）。
    std::string protocol_version;
```

解析函数 `parse_declared_instance` 内（`d.family = ...` 之后）加一行：

```cpp
    d.protocol_version = detail::json_string_or(j, "protocol_version");
```

- [x] **Step 4: Run test to verify it passes**

Run: `./build.sh && ./build/bin/cpptlm_tests "[cep][ssp][l3]" -s`
Expected: **PASS**（3 cases）。

- [x] **Step 5: Defer commit**

---

### Task 3: 引擎四类出口计数 + 洞命中族唯一 + 无据 `coherent` 修正

**Files:**
- Modify: `include/tlm/cep/ssp_driven_protocol_engine.hh`（`dispatch()` · `on_address_resolve()` · 成员与访问器）
- Test: `test/test_cep_ssp_driven_engine.cc`（既有 · 追加用例）

- [x] **Step 1: Write the failing test**

在 `test/test_cep_ssp_driven_engine.cc` 追加（复用文件内既有的 `synth_ssp()` / `synth_map()` 辅助函数）：

```cpp
TEST_CASE("[cep][ssp][engine] 四类出口逐类可分（计数两两不重合）", "[cep][ssp][engine]") {
    // ① 未注入
    {
        tlm::cep::SspDrivenProtocolEngine eng("e0", nullptr);
        eng.mark_not_injected();
        REQUIRE(eng.not_injected() == 1);
        REQUIRE(eng.out_of_scope() == 0);
        REQUIRE(eng.flow_undeclared() == 0);
        REQUIRE(eng.empty_sequence() == 0);
    }
    // ④ 不在 L3 作用域
    {
        tlm::cep::SspDrivenProtocolEngine eng("e0", nullptr);
        eng.mark_out_of_scope();
        REQUIRE(eng.out_of_scope() == 1);
        REQUIRE(eng.not_injected() == 0);
    }
    // ② flow 未声明 + ③ 空事件序列（注入后驱动）
    {
        auto doc = synth_ssp();
        auto map = synth_map();          // ⛔ 不含 "snoop" flow ⇒ flow 未声明
        map["maps"]["synth_engine_ssp"]["snoop"]["invalidate"] = json::array();  // 空序列
        tlm::cep::SspDrivenProtocolEngine eng("e0", nullptr);
        REQUIRE(eng.set_ssp_tables(doc, map, "synth_engine_ssp"));
        eng.on_snoop(0x1000, tlm::cep::SnoopType::INVALIDATE, 1);   // 未声明 flow ⇒ ②
        REQUIRE(eng.flow_undeclared() == 1);
        REQUIRE(eng.empty_sequence() == 0);
        REQUIRE(eng.violations() == 0);
    }
}

TEST_CASE("[cep][ssp][engine] 无据一致性断言 ⇒ coherent 不得无条件为 true", "[cep][ssp][engine]") {
    tlm::cep::SspDrivenProtocolEngine eng("e0", nullptr);
    tlm::cep::AddressResolveResult out{};
    eng.on_address_resolve(0x1000, 3, out);
    REQUIRE(out.coherent == false);     // ⛔ 无声明依据 ⇒ 不得为 true
}
```

⚠️ `AddressResolveResult` 与 `SnoopType` 的实际命名空间/枚举名以 `include/tlm/cep/protocol_engine_base.hh` 与 `include/tlm/cep/stub_cache_core.hh` 为准（实现时先读该两处对齐）。

- [x] **Step 2: Run test to verify it fails**

Run: `./build.sh && ./build/bin/cpptlm_tests "[cep][ssp][engine]" -s`
Expected: **编译失败**（`mark_not_injected` / `not_injected` / `out_of_scope` / `flow_undeclared` / `empty_sequence` 不存在）。

- [x] **Step 3: Write minimal implementation**

`include/tlm/cep/ssp_driven_protocol_engine.hh`：

① `public:` 区加访问器与标记入口：

```cpp
        /// 出口计数（V-24-18 引擎侧 · 四类两两不重合）
        std::uint64_t not_injected() const { return not_injected_; }
        std::uint64_t flow_undeclared() const { return flow_undeclared_; }
        std::uint64_t empty_sequence() const { return empty_sequence_; }
        std::uint64_t out_of_scope() const { return out_of_scope_; }

        /// 由**装配方**调用的显式标记（⛔ 引擎不自行判定作用域 —— 它不知道
        /// 桥实例的 `protocol_version` 形态）。
        void mark_not_injected() { ++not_injected_; }
        void mark_out_of_scope() { ++out_of_scope_; }
```

② `private:` 区加成员：`std::uint64_t not_injected_{0};` `flow_undeclared_{0};` `empty_sequence_{0};` `out_of_scope_{0};`

③ `dispatch()` 内两处静默 `return` 改为计数后 return：

```cpp
            const auto& flows = event_map_doc_["maps"][ssp_id_];
            if (!flows.contains(flow)) {
                ++flow_undeclared_;   // 整条 flow 未声明 = 声明面事实（⛔ 不判红）
                return;
            }
```

```cpp
            if (seq.empty()) {
                ++empty_sequence_;     // 空事件序列 = 合法 no-op（⛔ 不判红）
                return;
            }
```

④ `on_address_resolve()` 的 `out.coherent = true;` 改为：

```cpp
            out.home_node = node_id;
            out.coherent = false;   // ⛔ 无声明依据 ⇒ 不得无条件为 true（ADR-CEP-24 SU#9 AC-1 ④）
```

- [x] **Step 4: Run test to verify it passes**

Run: `./build.sh && ./build/bin/cpptlm_tests "[cep][ssp][engine]" -s`
Expected: **PASS**（含既有 5 个用例 ⇒ 零回归）。

- [x] **Step 5: Defer commit**

---

### Task 4: 装配方注入点（生产接线）

**Files:**
- Modify: `src/core/module_factory.cc`（Step 0.26 `:218-246` · Step 7.5 `:979-980` / `:1047-1142`）
- Test: `test/test_cep_ssp_l3_wiring.cc`

- [x] **Step 1: Write the failing test**

新增装配级用例（**不**依赖仿真器，直接调 `ModuleFactory::instantiateAll`）：

```cpp
#include "core/module_factory.hh"

TEST_CASE("[cep][ssp][l3] 注入 fail-closed：event_map 缺该 ssp_id ⇒ 装配期红（签名 SSPENG-01）",
          "[cep][ssp][l3]") {
    // 最小装配：引擎 + user-defined 桥实例；event_map_ref 指向不含该 ssp_id 的文件
    const json cfg{{"modules", json::array({{
                        {"name", "ssp0"},
                        {"type", "SspDrivenProtocolEngine"},
                        {"params", {{"ssp_id", "mesh_cap_ssp"},
                                    {"event_map_ref", "configs/cep_event_maps/user/mesh_cap_ssp.events.json"}}},
    }})}};
    // ⇒ 该映射件**不含** mesh_cap_ssp ⇒ 注入必失败 ⇒ 装配返回 false
    cpptlm::ModuleFactory factory;
    REQUIRE(factory.instantiateAll(cfg) == false);
}
```

⚠️ 「按固定红因签名」断言：装配失败信息走 stderr ⇒ 用 `REQUIRE_FALSE` + 后续人工/脚本按签名 grep（⛔ 不断言 rc≠0）。若 `ModuleFactory` 无静默入口可直接断言 stderr，则改用捕获 stderr 的断言。

- [x] **Step 2: Run test to verify it fails**

Run: `./build.sh && ./build/bin/cpptlm_tests "[cep][ssp][l3]" -s`
Expected: **FAIL**（当前 `instantiateAll` 返回 **true** —— 参数被静默忽略 ⇒ 假绿面，正是本 case 要暴露的）。

- [x] **Step 3: Write minimal implementation**

`src/core/module_factory.cc`：

① **提升 `ssps_doc` 作用域**：在 `instantiateAll` 的 `if (final_config.is_object() && final_config.contains("cep")) {` **之前**声明

```cpp
    // ⛔ IAG 执行臂的 `iag_inputs` 是块内局部变量 ⇒ 到 Step 7.5 已失效
    //    ⇒ 这里提升为函数作用域，供桥绑定步的 SSP 注入使用（零二次读盘）。
    nlohmann::json cep_ssps_doc;
```

并在 Step 0.26 块内（`run_instance_assembly_gate(...)` 调用**之后**）赋值 `cep_ssps_doc = iag_inputs.ssps_doc;`。

② **桥绑定步注入**：在 `for (const auto& m : b["modules"])` 循环内（拿到 `ch_mod` 之后、`attach_protocol_bridge` 之前或之后均可）加：

```cpp
                        // ── SSP 生产接线（L3 · per ADR-CEP-24 SU#9）──────────
                        //   ⛔ 触发条件 = **桥实例的 `protocol_version` 形态**，
                        //      ⛔ 不是「`params.ssp_id` 非空」⇒ 否则 repo-derived
                        //      SSP（`mesif_ssp` 等）会被注入并因映射缺失而由绿转红。
                        if (auto* ssp_eng = dynamic_cast<tlm::cep::SspDrivenProtocolEngine*>(ch_mod)) {
                            if (!ssp_id.empty()) {
                                if (ssp_eng->ssp_id() != ssp_id) {
                                    std::fprintf(stderr,
                                                 "[ModuleFactory] [SSP-L3] ssp_id mismatch: engine=%s bridge=%s\n",
                                                 ssp_eng->ssp_id().c_str(), ssp_id.c_str());
                                    bridge_failed = true;
                                    break;
                                }
                                std::string ev_err;
                                nlohmann::json ev_doc;
                                if (!tlm::cep::detail::read_json_file(ssp_eng->event_map_ref(), ev_doc, ev_err)) {
                                    std::fprintf(stderr,
                                                 "[ModuleFactory] [SSP-L3] event_map 不可读: %s\n", ev_err.c_str());
                                    bridge_failed = true;
                                    break;
                                }
                                std::string inj_err;
                                if (!ssp_eng->set_ssp_tables(cep_ssps_doc, ev_doc, ssp_id, &inj_err)) {
                                    std::fprintf(stderr, "[ModuleFactory] [SSP-L3] 注入失败: %s (%s)\n",
                                                 ssp_eng->error_code().c_str(), inj_err.c_str());
                                    bridge_failed = true;
                                    break;
                                }
                                injected_ssp_engines.insert(ssp_eng);
                            }
                        }
```

其中 `ssp_id` 在**桥的实例解析处**（`:1047-1079`）取出：

```cpp
                        const std::string ssp_id =
                            tlm::cep::ssp::user_protocol_version_target(inst->protocol_version);
```

⛔ **复用** `tlm::cep::ssp::user_protocol_version_target`（`include/tlm/cep/ssp_loader.hh:315`）⇒ 禁复制 `"user:"` 前缀判定（`test_cep_schema.cc` 有「生产层至多一处 `user:` 判定」判据）。
⚠️ `read_json_file` 是 `include/tlm/cep/instance_assembly_loader.hh` 的 `tlm::cep::detail::read_json_file` ⇒ 需 include 该头。

③ **收尾 post-pass（出口归类）**：在桥遍历结束后（`consumed_bridges_` 之后）对全部引擎实例归类：

```cpp
    // ── SSP 出口归类（V-24-18 ①/④）────────────────────────────────────
    //   U = 本 config 内 user-defined 桥声明的 ssp_id 集合
    //   · 引擎的 `params.ssp_id` ∈ U 但**未注入** ⇒ 接线错误 ⇒ 判红
    //   · 否则 ⇒ 不在 L3 作用域 ⇒ 不红、但可观测
    for (const auto& [name, obj] : object_instances) {
        auto* eng = dynamic_cast<tlm::cep::SspDrivenProtocolEngine*>(obj.get());
        if (eng == nullptr) continue;
        if (injected_ssp_engines.count(eng) != 0) continue;
        if (cep_user_ssp_ids.count(eng->ssp_id()) != 0) {
            eng->mark_not_injected();
            std::fprintf(stderr,
                         "[ModuleFactory] [SSP-L3] 引擎 %s 声明了 user-defined SSP %s 但未被注入\n",
                         name.c_str(), eng->ssp_id().c_str());
            bridge_failed = true;
        } else {
            eng->mark_out_of_scope();
        }
    }
```

其中 `cep_user_ssp_ids` 在桥遍历时由各 user-defined 桥的 `ssp_id` 汇集。

- [x] **Step 4: Run test to verify it passes**

Run: `./build.sh && ./build/bin/cpptlm_tests "[cep][ssp][l3]" -s`
Expected: **PASS**（注入 fail-closed 用例由红转绿）。

⚠️ `bridge_failed` 触发 ⇒ `instantiateAll` 返回 false ⇒ **零副作用**（与既有 IAG 早退路径同性质）。

- [x] **Step 5: Defer commit**

---

### Task 5: user 事件映射件 + L3 载体模板/生成物

**Files:**
- Create: `configs/cep_event_maps/user/mesh_cap_ssp.events.json`
- Create: `configs/cep_templates/ssp_l3_minimal.template.json`
- Create: `configs/cep_ssp_l3_minimal.json` + `configs/cep_ssp_l3_minimal.json.provenance.json`（生成物）
- Test: `test/test_cep_ssp_gen_topology.sh`（既有 · 扩 G 判据）

- [x] **Step 1: Write the failing test**

在 `test/test_cep_ssp_gen_topology.sh` 追加一条 G 判据：

```bash
# G18: L3 载体生成物 —— 引擎带 ssp_id / event_map_ref，且桥实例为 user-defined
G18_OUT="configs/cep_ssp_l3_minimal.json"
[ -f "$G18_OUT" ] || { echo "✗ G18 缺生成物 $G18_OUT"; exit 1; }
grep -q '"type": "SspDrivenProtocolEngine"' "$G18_OUT" || { echo "✗ G18 缺引擎模块"; exit 1; }
grep -q '"ssp_id": "mesh_cap_ssp"' "$G18_OUT" || { echo "✗ G18 缺 params.ssp_id"; exit 1; }
grep -q '"protocol_version": "user:mesh_cap_ssp"' "configs/cep_instances/e2e.json" || { echo "✗ G18 实例非 user-defined"; exit 1; }
```

- [x] **Step 2: Run test to verify it fails**

Run: `bash test/test_cep_ssp_gen_topology.sh`
Expected: **FAIL**（G18：缺生成物）。

- [x] **Step 3: Write minimal implementation**

① `configs/cep_event_maps/user/mesh_cap_ssp.events.json`：

```json
{
  "schema": "cep-ssp-event-maps/v1",
  "_note": "user-defined 协议 `mesh_cap_ssp` 的「回调 → SSP 事件」映射（免授权区 · per ADR-CEP-07A SU 2026-11-26 的协议名允许面 ③ 的同族新件）。⛔ 本件是**用户声明**（⛔ 非手写引擎 dispatch 的转写 —— user 协议无手写孪生件）。⛔ 未声明的 flow ⇒ 运行期计 `flow_undeclared`（⛔ 不判红）。",
  "maps": {
    "mesh_cap_ssp": {
      "request": {
        "none": [],
        "read": ["Cap"],
        "unique": ["Grow"],
        "writeback": []
      },
      "writeback": {
        "dirty0": [],
        "dirty1": ["Prune"]
      }
    }
  }
}
```

⚠️ **键集必须恰为载荷域全组合**（`request` = 4 键 · `writeback` = 2 键）⇒ 少键即 `SSPENG-01`。
⚠️ `completion` / `snoop` / `snoop_resp` **未声明**（缺席合法）⇒ 运行期命中即计 `flow_undeclared`。

② `configs/cep_templates/ssp_l3_minimal.template.json`（照 `configs/cep_chi_rnf_e2e_b.json` 的三模块形态）：

```json
{
  "_note": "L3 最小载体（change `cep-ssp-l3-wiring` · SYN-4 S1）。三模块 = `w`(StubCacheEndpointTLM) + `ssp0`(SspDrivenProtocolEngine) + `home`(CohIfResponderTLM) ⇒ 满足 `cep_e2e` sink 谓词（`include/tlm/cep/e2e_metrics.hh:138`）。形态照 `configs/cep_chi_rnf_e2e_b.json`（引擎进桥 `modules` + 一条观测腿）。",
  "name": "ssp_l3_minimal",
  "ssp_id": "mesh_cap_ssp",
  "ssp_capable_modules": ["ssp0"],
  "skeleton": {
    "description": "SSP 运行期消费（L3）的最小载体",
    "modules": [
      { "name": "w", "type": "StubCacheEndpointTLM" },
      { "name": "ssp0", "type": "SspDrivenProtocolEngine", "params": {} },
      { "name": "home", "type": "CohIfResponderTLM", "params": { "emit_completions": true } }
    ],
    "connections": [
      { "src": "w.1", "dst": "home.0", "latency": 3, "bandwidth": 100 },
      { "src": "home.0", "dst": "w.1", "latency": 3, "bandwidth": 100 },
      { "src": "ssp0.0", "dst": "home.1", "latency": 0, "bandwidth": 100 }
    ]
  },
  "protocol_slots": [
    { "bridge": "cohif_noc", "instance": "mesh_cap", "modules": ["w", "ssp0", "home"] }
  ],
  "fillable": {
    "modules[*].params.ssp_id": "ssp",
    "modules[*].params.event_map_ref": "ssp",
    "protocol_slots[*].bridge_id": "template",
    "cep.protocol_instances": "instance"
  }
}
```

⚠️ `"params": {}` 是**生成器填充位**（⛔ 模板不得预填 `ssp_id`/`event_map_ref`，per `[GEN-04]`）。
⚠️ `event_map_ref` 由生成器按 `fillable` 写入 ⇒ 其值须指向 `configs/cep_event_maps/user/mesh_cap_ssp.events.json` ⇒ **生成器的 `event_map_ref` 来源**需确认（现生成器把 `event_map_ref` 指向 `include/tlm/cep/ssp_event_maps.json`）⇒ **本任务须同步改 `tools/ssp_gen_topology.py` 的 `event_map_ref` 取值**（改为从 `configs/cep_event_maps/user/<ssp-id>.events.json` 派生，或由模板 `fillable` 指定常量）。⚠️ **生成器的 `event_map_ref` 必须改为「按 SSP 派生 + 回退」**（`tools/ssp_gen_topology.py:62` 的 `EVENT_MAP_REF` 是**全局常量** ⇒ 直接改它会让 SYN-2 的入库产物 `configs/cep_ssp_soc_minimal.json` 漂移 ⇒ 违反「不改既有交付物」边界）：

```python
# 出厂声明源（相对仓根 · ⛔ 绝对路径 ⇒ 保幂等）
EVENT_MAP_REF = "include/tlm/cep/ssp_event_maps.json"
# user-defined SSP 的事件映射件目录（免授权区 · per ADR-CEP-07A SU 2026-11-26 同族新件）
USER_EVENT_MAP_DIR = "configs/cep_event_maps/user"

def event_map_ref_for(ssp_id: str, repo_root: Path) -> str:
    """按 SSP 派生事件映射引用。

    ⛔ **CWD 无关**：`repo_root` 由 `Path(__file__).resolve().parents[1]` 导出
       （生成器按仓根相对路径工作，但**存在性判定**不得依赖 CWD ⇒ 否则
       `--check` 的字节幂等在非仓根目录下会漂移）。
    ⛔ **回退保持零漂移**：无 user 映射件 ⇒ 落出厂常量 ⇒
       `configs/cep_ssp_soc_minimal.json`（ssp_id = `mesif_ssp`）**字节不变**。
    """
    user_ref = f"{USER_EVENT_MAP_DIR}/{ssp_id}.events.json"
    if (repo_root / user_ref).is_file():
        return user_ref
    return EVENT_MAP_REF
```

调用点（`:212`）改为 `params["event_map_ref"] = event_map_ref_for(ssp_id, repo_root)`。

⚠️ **零漂移守护**：改完后跑 `python3 tools/ssp_gen_topology.py --check`（既有 G 判据）⇒ `configs/cep_ssp_soc_minimal.json` 与 `configs/cep_ssp_e2e.json` **字节不变**（后者 `ssp_capable_modules` 为空 ⇒ 本就不写 `event_map_ref`）。

③ **生成生成物**（CLI 参数以 `python3 tools/ssp_gen_topology.py --help` 为准）：

```bash
python3 tools/ssp_gen_topology.py \
  --ssp-file configs/cep/user/mesh_cap_ssp.json \
  --template configs/cep_templates/ssp_l3_minimal.template.json \
  --instance-file configs/cep_instances/e2e.json \
  --out configs/cep_ssp_l3_minimal.json
```

⇒ 产物含 `modules[*].params.ssp_id = "mesh_cap_ssp"` · `params.event_map_ref = "configs/cep_event_maps/user/mesh_cap_ssp.events.json"` · `cep.protocol_instances = "configs/cep_instances/e2e.json"` · `cep.bridges[0].modules = ["w","ssp0","home"]`。

- [x] **Step 4: Run test to verify it passes**

Run: `bash test/test_cep_ssp_gen_topology.sh`
Expected: **PASS**（G1~G18 全绿）。

⚠️ 生成器**幂等**：同输入两次 ⇒ 字节相同 ⇒ 由既有 G 判据覆盖。

- [x] **Step 5: Defer commit**

---

### Task 6: 端到端判别力 + 零回归守护

**Files:**
- Test: `test/test_cep_ssp_l3_wiring.cc`（追加）
- Test: `test/test_cep_ssp_driven_engine.cc`（追加判别力用例）

- [x] **Step 1: Write the failing test**

判别力（单元级，落 `test/test_cep_ssp_driven_engine.cc`）：

```cpp
TEST_CASE("[cep][ssp][engine] 判别力：两份 SSP 仅 transition 目标态不同 ⇒ state_of 必变", "[cep][ssp][engine]") {
    auto doc_a = synth_ssp();
    auto doc_b = synth_ssp();
    doc_b["ssps"][0]["transition"][0][0] = "S2";      // ⛔ 与 A 不同的一格
    auto map = synth_map();
    tlm::cep::SspDrivenProtocolEngine ea("ea", nullptr), eb("eb", nullptr);
    REQUIRE(ea.set_ssp_tables(doc_a, map, "synth_engine_ssp"));
    REQUIRE(eb.set_ssp_tables(doc_b, map, "synth_engine_ssp"));
    ea.on_request(0x1000, tlm::cep::Perm::READ, 1);
    eb.on_request(0x1000, tlm::cep::Perm::READ, 1);
    REQUIRE(ea.state_of(0x1000) != eb.state_of(0x1000));
}
```

零回归守护（落 `test/test_cep_ssp_l3_wiring.cc`）：

```cpp
TEST_CASE("[cep][ssp][l3] 零回归：repo-derived SSP 引擎不被注入（不红）", "[cep][ssp][l3]") {
    // configs/cep_ssp_soc_minimal.json 的实例是 mesif（"mesif-1.0" ⇒ 非 user: 形态）
    // ⇒ 注入作用域外 ⇒ 装配**成功**（⛔ 不因缺 mesif_ssp 映射而 SSPENG-01 判红）
    const json cfg = json::parse(std::ifstream("configs/cep_ssp_soc_minimal.json"));
    cpptlm::ModuleFactory factory;
    REQUIRE(factory.instantiateAll(cfg) == true);
}
```

- [x] **Step 2: Run test to verify it fails**

Run: `./build.sh && ./build/bin/cpptlm_tests "[cep][ssp][l3]" -s`
Expected: 判别力用例 **FAIL**（若 `transition` 的索引/语义与 `synth_ssp()` 不符 ⇒ 先读 `test/test_cep_ssp_driven_engine.cc` 的 `synth_ssp()` 实际结构再对齐索引）；零回归守护用例在 Task 4 未生效前 **PASS**（尚未注入）⇒ Task 4 生效后仍须 **PASS**（守护有效）。

- [x] **Step 3: Write minimal implementation**

本任务**不新增实现** —— 判据已在 Task 3/4 落地；本任务只补齐测试与（若失败）修正索引/语义对齐。

⚠️ 若 `synth_ssp()` 的 `transition` 是 `[state][event]` 二维数组 ⇒ 改一格即 `doc_b["ssps"][0]["transition"][0][0]`；若形态不同 ⇒ 按 `include/tlm/cep/ssp_interpreter.hh:135`（`transition[cur][ei]`）对齐。

- [x] **Step 4: Run test to verify it passes**

Run: `./build.sh && ./build/bin/cpptlm_tests "[cep][ssp]" -s`
Expected: **PASS**（`[cep][ssp]` 全绿 ⇒ 含既有 `[cep][ssp][engine]` / `[cep][ssp][interp]` / `[cep][ssp][emit]` 等）。

- [x] **Step 5: Defer commit**

---

### Task 7: 一条命令脚本 + 契约闸扩 A-7

**Files:**
- Create: `scripts/cep/ssp_l3_run.sh`
- Modify: `scripts/test/cep_ssp_runtime_check.sh`（新增 A-7）

- [x] **Step 1: Write the failing test**

在 `scripts/test/cep_ssp_runtime_check.sh` 新增 A-7（形态照既有 A-1~A-6）：

```bash
# A-7  L3 生产接线：注入成立 + 作用域外不红（零回归守护）
A7_TOPO="configs/cep_ssp_l3_minimal.json"
if [ -f "$A7_TOPO" ]; then
  if "$BIN" "[cep][ssp][l3]" >/dev/null 2>&1; then
    ok "A-7 L3 生产接线用例全绿"
  else
    bad "A-7 L3 生产接线用例有红"
  fi
  # 零回归：repo-derived SSP 引擎不被注入 ⇒ 装配绿
  if ./build/bin/cpptlm_sim configs/cep_ssp_soc_minimal.json --cycles 5 >/dev/null 2>&1; then
    ok "A-7b 零回归：cep_ssp_soc_minimal.json 仍绿"
  else
    bad "A-7b 零回归：cep_ssp_soc_minimal.json 变红"
  fi
else
  bad "A-7 缺 L3 载体 $A7_TOPO"
fi
```

- [x] **Step 2: Run test to verify it fails**

Run: `bash scripts/test/cep_ssp_runtime_check.sh`
Expected: **FAIL**（A-7 缺载体 / 用例未编译进来）。

- [x] **Step 3: Write minimal implementation**

`scripts/cep/ssp_l3_run.sh` —— 三模式（照 `scripts/cep/ssp_e2e_run.sh` 的形态）：

```bash
#!/usr/bin/env bash
# scripts/cep/ssp_l3_run.sh
#   —— **SSP 运行期消费（L3）** 的一条命令入口（change `cep-ssp-l3-wiring` · SYN-4 S1）
#
# 三个模式（照 scripts/cep/ssp_e2e_run.sh · ⛔ 禁止「先生成、再 --check 自己刚写的文件」的自证路径）:
#   --run                  生成到 scratch → 仿真器 → 4 件套 → 断言（注入成立 + 状态推进）
#   --verify-committed     对**入库**产物重跑断言（⛔ 零写盘）
#   --reproduce            在 scratch 重跑，断言产物**字节相同**
#
# ⚠️ 档 0 边界（⛔ 不得读成「协议语义已验证」）：本脚本只证「SSP 声明被运行期真实消费
#    + 出口逐类可分」；⛔ 不证协议语义 / 时序 / 兼容性。
#
# 作者：CppTLM Team / 日期：2026-11-30
set -euo pipefail
```

（其余部分照 `scripts/cep/ssp_e2e_run.sh` 的 `preflight` / `MODE` 解析 / 4 件套装配 / 断言结构改写；断言项 = ① 注入成立（引擎 `ready()`）② `protocol_path_msgs > 0` ③ 档位字段 ④ `[IAG] PASS` ⑤ **零回归守护**（`cep_ssp_soc_minimal.json` 仍绿）。）

⚠️ 实现时**先读** `scripts/cep/ssp_e2e_run.sh` 全文再改（⛔ 不凭记忆写脚本）。

- [x] **Step 4: Run test to verify it passes**

Run: `bash scripts/test/cep_ssp_runtime_check.sh && bash scripts/cep/ssp_l3_run.sh --run`
Expected: **PASS**（A-7 绿 + 一条命令跑完全链）。

- [x] **Step 5: Defer commit**

---

### Task 8: 文档同步 + 零冻结面自证

**Files:**
- Modify: `include/tlm/cep/AGENTS.md`（文件索引 + `ssp_event_maps.json` 的 `_note` 说明）
- Modify: `configs/AGENTS.md`（子目录表 + `configs/cep_event_maps/` 登记）
- Modify: `scripts/README.md`（脚本表 + `scripts/cep/ssp_l3_run.sh`）
- Modify: `docs/REPO-MAP.md`（逐文件清单）
- Modify: `docs/guide/cep-ssp-e2e-demo.md`（扩一节「L3 生产接线」）
- Test: `scripts/test/docs_sync_check.sh` · `scripts/test/agents_md_lint.py` · `scripts/test/cep_freeze_check.sh`

- [x] **Step 1: Write the failing test**

Run: `bash scripts/test/docs_sync_check.sh --strict && python3 scripts/test/agents_md_lint.py --all && bash scripts/test/cep_freeze_check.sh`
Expected: 当前 **可能已绿**（文档尚未提及新文件）⇒ 本步的判据是**新增路径引用后仍绿** ⇒ Step 3 后重跑。

⚠️ 零冻结面自证（**必须**通过）：

```bash
git diff --name-only | grep -E '^(docs/adr/ADR-CEP-|docs/architecture/07-|docs/architecture/cep/|include/tlm/cep/(protocol_instance|fabric|ssp)\.schema\.json|include/tlm/cep/fabric\.json|include/tlm/cep/sources\.json|configs/cep/std/|experimental/(metrics\.schema|preregistration)\.json|tools/(render_report|run_sweep|ab_compare)\.py|openspec/specs/cep-)' && { echo "✗ 本 change 触碰冻结面 ⇒ 须拆到 S2"; exit 1; } || echo "✓ 零冻结面"
```

- [x] **Step 2: Run test to verify it fails**

Run: 上面的零冻结面自证脚本
Expected: **PASS**（当前零冻结面）—— 本步是**约束**，非失败驱动。

- [x] **Step 3: Write minimal implementation**

按各文档既有格式补登记（⛔ 不新建 guide 文件；⛔ 不改 `docs/architecture/07-*.md` ⇒ 冻结面）：

- `include/tlm/cep/AGENTS.md`：在「声明源（JSON + 同 schema 锁）」表增 `ssp_event_maps.json` 一行（注明「本文件只承载 **repo-derived** 条目；user-defined 映射落 `configs/cep_event_maps/user/`」）
- `configs/AGENTS.md`：子目录表增 `cep_event_maps/`（免授权 · SSP 事件映射）
- `scripts/README.md`：脚本表增 `cep/ssp_l3_run.sh`
- `docs/REPO-MAP.md`：增 4 个新文件（映射件 / 模板 / 生成物 / 脚本）
- `docs/guide/cep-ssp-e2e-demo.md`：扩一节「L3 生产接线（`cep-ssp-l3-wiring`）」——含 3 条命令 + 期望输出 + 边界声明（⛔ 禁词：协议语义已验证 / 时序已建 / 即插即用 / 引擎开箱可用 / L3 已达成）

- [x] **Step 4: Run test to verify it passes**

Run: `bash scripts/test/docs_sync_check.sh --strict && python3 scripts/test/agents_md_lint.py --all && bash scripts/test/cep_freeze_check.sh && ./build/bin/cpptlm_tests "[cep]" -s && ctest --test-dir build --output-on-failure -j4`
Expected: 全绿（docs_sync rc=0 · agents_md_lint rc=0 · freeze rc=0（105 产物不变）· `[cep]` 全绿 · ctest 全绿）。

⚠️ `ctest` 全量耗时长 ⇒ 若超时，先跑 `ctest -R cep` 子集，再补全量。

- [x] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

---

## 自检（plan 对照 spec）

| spec 需求 / AC | 覆盖 task |
|---|---|
| 消除静默零效（准入 + param 声明）| Task 1 |
| 注入触发条件 + 跨一致性 + fail-closed | Task 4 |
| 作用域限定（零回归守护）| Task 4 + Task 6 |
| 路径解析基准（相对 CWD）+ 边界 fail-closed | Task 4 |
| `event_map` 形态合规（键集 = 载荷域全组合）| Task 5 |
| 四类出口逐类可分 + 洞命中族唯一 + 不可达分支不配族计数 | Task 3 |
| 多引擎状态独立 | Task 3（`state_` 是实例成员 ⇒ 天然独立；用例在 Task 6 断言）|
| 判别力（单元级 + 端到端级 scratch 目录）| Task 6（单元级）· Task 7（端到端级）|
| 载体满足 sink 谓词（3 模块）| Task 5 |
| 一条命令 + 4 件套齐备 | Task 7 |
| 零回归（`[cep]` / `ctest` / 闸族 / lint / freeze）| Task 8 |
| 零冻结面自证 | Task 8 |
| 表述纪律零禁词 | Task 8（文档侧）|
| ⛔ 产物层 `judgeability` 三载体 | **S2**（本 plan 不含）|
