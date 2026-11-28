# cep-ssp-e2e-demo Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 把「SSP 声明 + 模板 → 拓扑 → 仿真 → 4 件套 → 断言」收敛成一条命令，并留下零写盘复查与 scratch 重放两个模式。

**Architecture:** 先修生成器写面（否则 6 模块骨架装不上），再给仿真器加通用实验 sink（main.cpp 零 CEP 依赖），CEP 侧注册 collector 产出指标，最后用一个三模式脚本串起生成/洞检/仿真/装配/断言。

**Tech Stack:** C++17 + nlohmann/json + Catch2 v3 + Python 3（生成器/h5py）+ bash。

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `tools/ssp_gen_topology.py` | 写面白名单 + `[GEN-07]/[GEN-08]` + provenance `applied/targets` |
| `include/experiment/experiment_sink.hh` | 通用 sink 接口 + 注册表 + 落盘（零 CEP 类型） |
| `include/tlm/cep/e2e_metrics.hh` | CEP collector：`protocol_path_msgs` + 13 必纳 + 档位 + 偏离声明 |
| `src/main.cpp` | `--experiment-dir` → 跑完调 sink → 落 2 件 |
| `examples/cep_ssp_hole_check.cc` | 静态逐格洞检 CLI（`SSPE2E-01..03`） |
| `scripts/cep/ssp_e2e_run.sh` | 三模式：`--run` / `--verify-committed` / `--reproduce` |
| `configs/cep/user/mesh_cap_ssp.json` | 3 态能力协议（`source: user_defined`） |
| `configs/cep_e2e_instances.json` | user-defined 实例声明源 |
| `configs/cep_templates/ssp_e2e_mesh.template.json` | 6 模块骨架 + 1 slot |
| `configs/cep_ssp_e2e.json`(+`.provenance.json`) | 入库生成物 |

### Tests

| File | Responsibility |
|---|---|
| `test/test_cep_ssp_gen_topology.sh` | G1/G11 改造 + G14~G17（新增判据） |
| `test/test_cep_experiment_sink.cc` | sink 注册表 + 落盘 + 字节稳定 |
| `test/test_cep_ssp_hole_check.sh` | 洞检正控 + 反向 fixture（`SSPE2E-01`） |
| `scripts/test/cep_ssp_e2e_check.sh` | E2E 断言的可复用片段（供 ctest 与脚本共用） |

---

### Task 1: 生成器写面收窄（`tools/ssp_gen_topology.py`）

**Files:**
- Modify: `tools/ssp_gen_topology.py`
- Test: `test/test_cep_ssp_gen_topology.sh`

- [ ] **Step 1: Write the failing test**

在 `test/test_cep_ssp_gen_topology.sh` 末尾追加：

```bash
# ── G14 未声明 ⇒ 零写入；G15 [GEN-07]；G16 [GEN-08] ──────────────────
NOCAP="$TMP/nocap.template.json"
python3 - "$TPL" "$NOCAP" <<'PY'
import json,sys
t=json.load(open(sys.argv[1],encoding="utf-8"))
t.pop("ssp_capable_modules",None)
for m in t["skeleton"]["modules"]:
    m.get("params",{}).pop("ssp_id",None)
json.dump(t,open(sys.argv[2],"w"),ensure_ascii=False,indent=2)
PY
python3 "$GEN" --template "$NOCAP" --ssp-file "$SSPS" --out "$TMP/nocap.json" >/dev/null 2>&1
n=$(grep -c '"ssp_id"' "$TMP/nocap.json" || true)
[ "$n" = "0" ] && ok "G14 未声明 ssp_capable_modules ⇒ 产物零 ssp_id" || ng "G14 仍有 $n 处 ssp_id"
python3 - "$TMP/nocap.json.provenance.json" <<'PY' && ok "G14b provenance applied=false/targets=[]" || ng "G14b provenance 不符"
import json,sys
p=json.load(open(sys.argv[1],encoding="utf-8"))
assert p["applied"] is False and p["targets"]==[], p
PY
BAD="$TMP/badcap.template.json"
python3 - "$TPL" "$BAD" <<'PY'
import json,sys
t=json.load(open(sys.argv[1],encoding="utf-8"))
t["ssp_capable_modules"]=["no_such_module"]
json.dump(t,open(sys.argv[2],"w"),ensure_ascii=False,indent=2)
PY
expect_code "GEN-07" python3 "$GEN" --template "$BAD" --ssp-file "$SSPS" --out "$TMP/bad.json" && ok "G15 [GEN-07] 骨架外模块" || ng "G15 未按 GEN-07 红"
TYPO="$TMP/typo.template.json"
python3 - "$TPL" "$TYPO" <<'PY'
import json,sys
t=json.load(open(sys.argv[1],encoding="utf-8"))
t["ssp_capable_module"]=t.pop("ssp_capable_modules")
json.dump(t,open(sys.argv[2],"w"),ensure_ascii=False,indent=2)
PY
expect_code "GEN-08" python3 "$GEN" --template "$TYPO" --ssp-file "$SSPS" --out "$TMP/typo.json" && ok "G16 [GEN-08] 未知模板键" || ng "G16 未按 GEN-08 红"
```

- [ ] **Step 2: Run test to verify it fails**

Run: `bash test/test_cep_ssp_gen_topology.sh`
Expected: FAIL（`G14 仍有 N 处 ssp_id` / `G15/G16 未按签名红`）

- [ ] **Step 3: Write minimal implementation**

改 `tools/ssp_gen_topology.py`：

```python
ALLOWED_TOP_KEYS = {"name", "description", "ssp_id", "skeleton", "protocol_slots",
                    "fillable", "ssp_capable_modules"}


def _check_template_keys(tmpl: dict):
    unknown = sorted(set(tmpl) - ALLOWED_TOP_KEYS)
    if unknown:
        _fail("GEN-08", "模板含未知顶层键: %s（拼错即静默零写 ⇒ 拒绝）" % unknown)


def _ssp_targets(tmpl: dict, module_names: list) -> list:
    raw = tmpl.get("ssp_capable_modules", [])
    if raw is None:
        return []
    if not isinstance(raw, list) or any(not isinstance(x, str) for x in raw):
        _fail("GEN-07", "`ssp_capable_modules` 须为字符串数组，实得 %r" % (raw,))
    dup = {x for x in raw if raw.count(x) > 1}
    if dup:
        _fail("GEN-07", "`ssp_capable_modules` 含重名: %s" % sorted(dup))
    missing = [x for x in raw if x not in module_names]
    if missing:
        _fail("GEN-07", "`ssp_capable_modules` 含骨架外模块: %s" % missing)
    return list(raw)


# build() 内：
#   _check_template_keys(tmpl)
#   targets = _ssp_targets(tmpl, [m["name"] for m in sk["modules"]])
#   for m in sk["modules"]: 仅当 m["name"] in targets 时写两键
#   prov 增加: "applied": bool(targets), "targets": targets
```

- [ ] **Step 4: Run test to verify it passes**

Run: `bash test/test_cep_ssp_gen_topology.sh`
Expected: PASS（G1~G16 全绿；若 G1 断 `modules[0].params.ssp_id` ⇒ 先给 `configs/cep_templates/minimal_ssp_soc.template.json` 补 `"ssp_capable_modules": ["ep0","ep1"]`）

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

---

### Task 2: 生成闸扩展（G1/G11 关系式 + G17 入库生成物未漂移）

**Files:**
- Modify: `test/test_cep_ssp_gen_topology.sh`
- Modify: `configs/cep_ssp_soc_minimal.json`（重生成）

- [ ] **Step 1: Write the failing test**

```bash
# G1 改为关系式
python3 - "$OUT" <<'PY' && ok "G1 声明模块有值 · 非声明模块无键" || ng "G1 关系不符"
import json,sys
d=json.load(open(sys.argv[1],encoding="utf-8"))
declared={"ep0","ep1"}
for m in d["modules"]:
    p=m.get("params") or {}
    if m["name"] in declared:
        assert p.get("ssp_id")=="mesif_ssp" and p.get("event_map_ref"), m
    else:
        assert "ssp_id" not in p and "event_map_ref" not in p, m
PY

# G17 入库生成物 --check（零写盘）
python3 "$GEN" --template "$TPL_E2E" --ssp-file configs/cep/user/mesh_cap_ssp.json \
    --instance configs/cep_e2e_instances.json --out configs/cep_ssp_e2e.json --check >/dev/null 2>&1 \
    && ok "G17 入库生成物未漂移（零写盘）" || ng "G17 生成物与模板/SSP 不一致"
```

- [ ] **Step 2: Run test to verify it fails**

Run: `bash test/test_cep_ssp_gen_topology.sh`
Expected: FAIL（G17 文件尚不存在；G1 尚未改关系式）

- [ ] **Step 3: Write minimal implementation**

改 G1 的断言块为上段代码；G11 改为 `applied == bool(targets) and targets == 声明集`；新增 `TPL_E2E` 变量；在 Task 6 产出生成物后 G17 自动转绿。

- [ ] **Step 4: Run test to verify it passes**

Run: `bash test/test_cep_ssp_gen_topology.sh`
Expected: PASS（G1~G17；G17 依赖 Task 6）

- [ ] **Step 5: Defer commit**

同上。

---

### Task 3: 通用 `ExperimentSink` + `src/main.cpp --experiment-dir`

**Files:**
- Create: `include/experiment/experiment_sink.hh`
- Create: `test/test_cep_experiment_sink.cc`
- Modify: `src/main.cpp`
- Modify: `include/AGENTS.md`（子域清单加 `experiment`）

- [ ] **Step 1: Write the failing test**

```cpp
TEST_CASE("experiment sink: 注册 + 落盘 2 件 + 字节稳定", "[cep][e2e][sink]") {
    static int calls = 0;
    register_experiment_sink("_t", [](const ExperimentContext& ctx, nlohmann::json& m,
                                      nlohmann::json& c) {
        ++calls;
        m["total_cycles"] = ctx.total_cycles;
        c["simulation_mode"] = "functional";
    });
    ExperimentContext ctx;
    ctx.total_cycles = 7;
    nlohmann::json m = nlohmann::json::object(), c = nlohmann::json::object();
    run_all_sinks(ctx, m, c);
    REQUIRE(calls == 1);
    REQUIRE(m["total_cycles"] == 7);

    const auto dir = std::filesystem::temp_directory_path() / "cep-sink-test";
    write_experiment_dir(dir.string(), m, c);
    REQUIRE(std::filesystem::exists(dir / "metrics.json"));
    REQUIRE(std::filesystem::exists(dir / "simulation_config.json"));
    // 二次写盘 ⇒ 字节相同（幂等 · 无时间戳）
    const auto h1 = read_all(dir / "metrics.json");
    write_experiment_dir(dir.string(), m, c);
    REQUIRE(read_all(dir / "metrics.json") == h1);
    std::filesystem::remove_all(dir);
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `./build.sh && ./build/bin/cpptlm_tests "[cep][e2e][sink]" -r compact`
Expected: 编译失败（`register_experiment_sink` 未声明）

- [ ] **Step 3: Write minimal implementation**

`include/experiment/experiment_sink.hh`：

```cpp
#pragma once
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
#include <nlohmann/json.hpp>
#include "core/sim_object.hh"

struct ExperimentContext {
    std::uint64_t total_cycles = 0;
    std::string config_path;
    const std::unordered_map<std::string, std::unique_ptr<SimObject>>* instances = nullptr;
};

using ExperimentSinkFn =
    void (*)(const ExperimentContext&, nlohmann::json&, nlohmann::json&);

inline std::vector<std::pair<std::string, ExperimentSinkFn>>& experiment_sink_registry() {
    static std::vector<std::pair<std::string, ExperimentSinkFn>> reg;
    return reg;
}

inline void register_experiment_sink(std::string_view name, ExperimentSinkFn fn) {
    auto& reg = experiment_sink_registry();
    for (auto& [n, f] : reg)
        if (n == name) { f = fn; return; }     // 幂等
    reg.emplace_back(std::string(name), fn);
}

inline void run_all_sinks(const ExperimentContext& ctx, nlohmann::json& metrics,
                          nlohmann::json& sim_config) {
    for (auto& [n, fn] : experiment_sink_registry()) fn(ctx, metrics, sim_config);
}

inline void write_experiment_dir(const std::string& dir, const nlohmann::json& metrics,
                                 const nlohmann::json& sim_config) {
    std::filesystem::create_directories(dir);
    auto dump = [](const nlohmann::json& j) { return j.dump(2) + "\n"; };  // 确定性
    for (const auto& [name, j] : {std::pair<std::string, const nlohmann::json&>{
                                      "metrics.json", metrics},
                                  {"simulation_config.json", sim_config}}) {
        const auto tmp = std::filesystem::path(dir) / (name + ".tmp");
        { std::ofstream os(tmp); os << dump(j); }
        std::filesystem::rename(tmp, std::filesystem::path(dir) / name);  // 原子替换
    }
}
```

`src/main.cpp`：加 `--experiment-dir` 解析与结束后落盘（**不 include `tlm/cep/**`**）：

```cpp
#include "experiment/experiment_sink.hh"
// ...
std::string experiment_dir;
// 解析: else if (strcmp(argv[i], "--experiment-dir") == 0 && i + 1 < argc) experiment_dir = argv[++i];
// 跑完后:
if (!experiment_dir.empty()) {
    ExperimentContext ctx;
    ctx.total_cycles = current_cycle;              // 实际推进数
    ctx.config_path = config_path;
    ctx.instances = &factory.getAllInstances();
    nlohmann::json m = nlohmann::json::object(), c = nlohmann::json::object();
    run_all_sinks(ctx, m, c);
    write_experiment_dir(experiment_dir, m, c);
}
```

- [ ] **Step 4: Run test to verify it passes**

Run: `./build.sh && ./build/bin/cpptlm_tests "[cep][e2e][sink]" -r compact`
Expected: PASS

- [ ] **Step 5: Defer commit**

同上。

---

### Task 4: CEP collector（`include/tlm/cep/e2e_metrics.hh`）

**Files:**
- Create: `include/tlm/cep/e2e_metrics.hh`
- Modify: `include/chstream_register.hh`（末尾注册 sink）
- Test: `test/test_cep_experiment_sink.cc`（追加一节）

- [ ] **Step 1: Write the failing test**

```cpp
TEST_CASE("CEP collector: 13 必纳 not-collected + 双向计数 + 档位", "[cep][e2e][sink]") {
    nlohmann::json m = nlohmann::json::object(), c = nlohmann::json::object();
    cpptlm::cep::contribute_e2e_metrics(ExperimentContext{}, m, c);   // 零实例 ⇒ 计数 0
    for (const char* k : {"total_transactions", "transactions_per_cycle", "avg_latency_cycles"})
        REQUIRE(m[k] == "not-collected");
    REQUIRE(m["_measured"] == nlohmann::json::array({"total_cycles", "protocol_path_msgs"}));
    REQUIRE(c["hypothesis_id"] == "H9");
    REQUIRE(c["preregistration_deviation"]["key"] == "total_cycles");
    REQUIRE(c["verification_scope"].get<std::string>().find("运行期无 SSP") != std::string::npos);
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `./build.sh && ./build/bin/cpptlm_tests "[cep][e2e][sink]" -r compact`
Expected: 编译失败（`contribute_e2e_metrics` 未声明）

- [ ] **Step 3: Write minimal implementation**

```cpp
// include/tlm/cep/e2e_metrics.hh
#pragma once
#include "experiment/experiment_sink.hh"
#include "tlm/cep/cohif_responder.hh"
#include "tlm/cep/stub_cache_endpoint.hh"

namespace cpptlm::cep {

inline void contribute_e2e_metrics(const ExperimentContext& ctx, nlohmann::json& m,
                                   nlohmann::json& c) {
    std::uint64_t req = 0, comp = 0;
    if (ctx.instances != nullptr) {
        for (const auto& [name, obj] : *ctx.instances) {
            if (auto* r = dynamic_cast<tlm::cep::CohIfResponderTLM*>(obj.get()))
                req += r->counters().requests_consumed;
            if (auto* s = dynamic_cast<tlm::cep::StubCacheEndpointTLM*>(obj.get()))
                comp += s->counters().net_completions_in;
        }
    }
    const char* k13[] = {"total_cycles", "total_transactions", "transactions_per_cycle",
                         "avg_latency_cycles", "p50_latency_cycles", "p95_latency_cycles",
                         "p99_latency_cycles", "max_latency_cycles", "coherence_stalls",
                         "collective_stalls", "directory_misses", "deadlock_violations",
                         "memory_violations"};
    nlohmann::json reasons = nlohmann::json::object();
    for (const char* k : k13) {
        m[k] = "not-collected";
        reasons[k] = "档 0 只覆盖拓扑级通路活性（tick 数 + 消息计数）⇒ 本装置无该 metric 的采集链路";
    }
    m["total_cycles"] = ctx.total_cycles;                    // 实测
    m["protocol_path_msgs"] = req + comp;                    // 实测（消息级）
    m["_measured"] = nlohmann::json::array({"total_cycles", "protocol_path_msgs"});
    m["_not_collected"] = reasons;
    m["observation_keys"]["protocol_path_msgs_by_direction"] =
        {{"requests_consumed", req}, {"net_completions_in", comp}};
    m["verification_mode"] = "sampled";
    m["verification_scope"] =
        "SSP 生成 + 拓扑级 E2E（档 0）· " + std::to_string(ctx.total_cycles) +
        " ticks（tick 数，⛔ 非模型测得延迟）· 零时序 · SSP 仅生成期生效（运行期无 SSP 消费）"
        " · ⛔ 不承诺语义（活性 / 无死锁 / 一致性 / 兼容性）";
    c["simulation_mode"] = "functional";
    c["verification_mode"] = "sampled";
    c["verification_scope"] = m["verification_scope"];
    c["hypothesis_id"] = "H9";
    c["preregistration_deviation"] = {{"key", "total_cycles"},
                                      {"reason", "H9 的 out_of_scope 含该键；本 run 实测它 ⇒ ⛔ 不得据此宣称 H9 预注册结论"}};
}

namespace detail {
inline const bool kCepE2ESinkRegistered =
    (register_experiment_sink("cep_e2e", &contribute_e2e_metrics), true);
}  // namespace detail
}  // namespace cpptlm::cep
```

`include/chstream_register.hh` 末尾加 `#include "tlm/cep/e2e_metrics.hh"`（main.cpp 已 include 该头 ⇒ 同 TU 静态注册）。

- [ ] **Step 4: Run test to verify it passes**

Run: `./build.sh && ./build/bin/cpptlm_tests "[cep][e2e][sink]" -r compact`
Expected: PASS

- [ ] **Step 5: Defer commit**

同上。

---

### Task 5: 洞检 CLI（`examples/cep_ssp_hole_check.cc`）

**Files:**
- Create: `examples/cep_ssp_hole_check.cc`
- Modify: `examples/CMakeLists.txt`
- Test: `test/test_cep_ssp_hole_check.sh`

- [ ] **Step 1: Write the failing test**

```bash
# 正控：user SSP 9 格全定义 ⇒ rc=0 且 checked == declared == 9
bash scripts/cep/ssp_e2e_run.sh --hole-check configs/cep/user/mesh_cap_ssp.json mesh_cap_ssp \
    >/dev/null 2>&1 && ok "洞检正控 rc=0" || ng "洞检正控失败"
# 反向：临时副本把一格改 null ⇒ SSPE2E-01
TMPD="$(mktemp -d)"; python3 - configs/cep/user/mesh_cap_ssp.json "$TMPD/holed.json" <<'PY'
import json,sys
d=json.load(open(sys.argv[1],encoding="utf-8")); d["ssps"][0]["transition"][0][0]=None
json.dump(d,open(sys.argv[2],"w"),ensure_ascii=False)
PY
out=$(build/bin/examples/cep_ssp_hole_check "$TMPD/holed.json" mesh_cap_ssp 2>&1); rc=$?
[ "$rc" -ne 0 ] && printf '%s' "$out" | grep -q 'SSPE2E-01' && ok "反向 fixture 按签名红" || ng "反向 fixture 未按 SSPE2E-01 红"
rm -rf "$TMPD"
```

- [ ] **Step 2: Run test to verify it fails**

Run: `bash test/test_cep_ssp_hole_check.sh`
Expected: FAIL（二进制不存在）

- [ ] **Step 3: Write minimal implementation**

```cpp
// examples/cep_ssp_hole_check.cc
#include <cstdio>
#include <fstream>
#include <nlohmann/json.hpp>
#include "tlm/cep/ssp_interpreter.hh"
#include "tlm/cep/ssp_loader.hh"

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "  ✗ [SSPE2E-03] usage: %s <ssp-doc.json> <ssp-id>\n", argv[0]);
        return 2;
    }
    nlohmann::json doc;
    { std::ifstream in(argv[1]); if (!in) { std::fprintf(stderr, "  ✗ [SSPE2E-02] 声明不可读: %s\n", argv[1]); return 2; } in >> doc; }
    const std::string id = argv[2];
    const auto chk = tlm::cep::ssp::check_ssp_document(doc);
    if (!chk.ok) { std::fprintf(stderr, "  ✗ [SSPE2E-02] %s: %s\n", chk.code.c_str(), chk.detail.c_str()); return 2; }
    const auto* s = tlm::cep::ssp::find_ssp_entry(doc, id);
    if (s == nullptr) { std::fprintf(stderr, "  ✗ [SSPE2E-02] 未登记 ssp: %s\n", id.c_str()); return 2; }
    std::size_t declared = 0, checked = 0, holes = 0;
    for (const auto& st : (*s)["states"]) {
        for (const auto& ev : (*s)["events"]) {
            ++declared;
            const auto r = tlm::cep::ssp::interpret_ssp(doc, id, st.get<std::string>(),
                                                        {ev["name"].get<std::string>()});
            ++checked;                                  // 每格都真的解释过一次
            if (r.violation_count > 0u) ++holes;
        }
    }
    nlohmann::json out{{"ssp_id", id}, {"declared_cells", declared},
                       {"checked_cells", checked}, {"holes", holes}};
    std::printf("%s\n", out.dump(2).c_str());
    if (declared == 0 || checked != declared || holes != 0) {
        std::fprintf(stderr, "  ✗ [SSPE2E-01] 洞命中 %zu / 声明格 %zu\n", holes, declared);
        return 1;
    }
    return 0;
}
```

- [ ] **Step 4: Run test to verify it passes**

Run: `bash test/test_cep_ssp_hole_check.sh`
Expected: PASS

- [ ] **Step 5: Defer commit**

同上。

---

### Task 6: 声明面资产（user SSP / 实例源 / 模板 / 生成物）

**Files:**
- Create: `configs/cep/user/mesh_cap_ssp.json`
- Create: `configs/cep_e2e_instances.json`
- Create: `configs/cep_templates/ssp_e2e_mesh.template.json`
- Create: `configs/cep_ssp_e2e.json` + `.provenance.json`（生成器产出）
- Modify: `scripts/CMakeLists.txt`（C6 清单）

- [ ] **Step 1: Write the failing test**

```bash
# user SSP 可被既有 SSP 闸接受（锚集 / 无锚占比 / E 码）
bash scripts/test/cep_ssp_check.sh >/dev/null 2>&1 && ok "user SSP 过既有 SSP 闸" || ng "cep_ssp_check 红"
# 9 格全非空（E13 反例）+ 维度与既有手写面不同
python3 - <<'PY' && ok "user SSP 9 格全定义且维度不同" || ng "user SSP 形态不符"
import json
d=json.load(open("configs/cep/user/mesh_cap_ssp.json",encoding="utf-8"))["ssps"][0]
assert d["source"]=="user_defined"
assert all(c is not None for row in d["transition"] for c in row)
assert (len(d["states"]),len(d["events"])) not in {(5,6),(3,4)}
PY
# 装配闸 PASS（不是 SKIP）
python3 -c "print('x')" >/dev/null
build/bin/examples/cep_instance_assembly_gate configs/cep_ssp_e2e.json 2>&1 | grep -q '\[IAG\] PASS — mounted=' \
    && ok "IAG PASS mounted" || ng "IAG 未 PASS"
```

- [ ] **Step 2: Run test to verify it fails**

Run: 上述片段
Expected: FAIL（文件不存在）

- [ ] **Step 3: Write minimal implementation**

`configs/cep/user/mesh_cap_ssp.json`：

```json
{
  "schema": "cep-ssp-declaration/v1",
  "ssps": [
    {
      "id": "mesh_cap_ssp",
      "source": "user_defined",
      "states": ["none", "read_cap", "write_cap"],
      "events": [
        {"name": "Cap", "anchor": "Cap"},
        {"name": "Grow", "anchor": "Grow"},
        {"name": "Prune", "anchor": "Prune"}
      ],
      "transition": [
        ["read_cap", "write_cap", "none"],
        ["read_cap", "write_cap", "none"],
        ["write_cap", "write_cap", "none"]
      ],
      "perm": ["none", "read", "unique"],
      "basis_kind": [
        ["structural", "structural", "structural"],
        ["structural", "structural", "structural"],
        ["structural", "structural", "structural"]
      ],
      "basis_pending": [
        [false, false, false],
        [false, false, false],
        [false, false, false]
      ],
      "basis_projection_kind": ["structural", "structural", "structural"],
      "basis_projection_pending": [false, false, false]
    }
  ]
}
```

`configs/cep_e2e_instances.json`：

```json
{
  "instances": [
    {"id": "mesh_cap", "family": "user-defined", "protocol_version": "user:mesh_cap_ssp",
     "adapter": "cohif_noc"}
  ]
}
```

模板：以 `configs/cep_mesh_e2e.json` 的 `modules` / `connections` 原样搬进 `skeleton`，加：

```json
"ssp_id": "mesh_cap_ssp",
"protocol_slots": [{"bridge": "cohif_noc", "instance": "mesh_cap", "modules": ["w", "home"]}],
"ssp_capable_modules": [],
"fillable": {"modules[*].params.ssp_id": "ssp", "modules[*].params.event_map_ref": "ssp",
             "protocol_slots[*].bridge_id": "template", "cep.protocol_instances": "instance"}
```

生成：`python3 tools/ssp_gen_topology.py --template configs/cep_templates/ssp_e2e_mesh.template.json --ssp-file configs/cep/user/mesh_cap_ssp.json --instance configs/cep_e2e_instances.json --out configs/cep_ssp_e2e.json`

`scripts/CMakeLists.txt` 的 CEP config 清单追加 `"${CMAKE_SOURCE_DIR}/configs/cep_ssp_e2e.json"`。

- [ ] **Step 4: Run test to verify it passes**

Run: 同上片段
Expected: PASS（`cep_ssp_check` rc=0 · IAG PASS）

- [ ] **Step 5: Defer commit**

同上。

---

### Task 7: 一条命令（`scripts/cep/ssp_e2e_run.sh` 三模式）

**Files:**
- Create: `scripts/cep/ssp_e2e_run.sh`
- Create: `scripts/test/cep_ssp_e2e_check.sh`（断言片段，供 ctest 复用）

- [ ] **Step 1: Write the failing test**

```bash
# --verify-committed 零写盘 + 5 类断言
before=$(git status --porcelain | wc -l)
bash scripts/cep/ssp_e2e_run.sh --verify-committed && ok "verify rc=0" || ng "verify 失败"
after=$(git status --porcelain | wc -l)
[ "$before" = "$after" ] && ok "verify 零写盘" || ng "verify 写了盘"
# --run 产物 4 件
bash scripts/cep/ssp_e2e_run.sh --run --out "$TMP/run" >/dev/null 2>&1
for f in metrics.json simulation_config.json trace.h5 report.html; do [ -f "$TMP/run/$f" ] || ng "缺 $f"; done
# 双向计数
python3 - "$TMP/run/metrics.json" <<'PY'
import json,sys
m=json.load(open(sys.argv[1],encoding="utf-8"))
b=m["observation_keys"]["protocol_path_msgs_by_direction"]
assert b["requests_consumed"]>0 and b["net_completions_in"]>0, b
assert m["protocol_path_msgs"]==b["requests_consumed"]+b["net_completions_in"]
PY
```

- [ ] **Step 2: Run test to verify it fails**

Run: `bash scripts/test/cep_ssp_e2e_check.sh`
Expected: FAIL（脚本不存在）

- [ ] **Step 3: Write minimal implementation**

```bash
#!/usr/bin/env bash
# scripts/cep/ssp_e2e_run.sh —— 三模式：--run / --verify-committed / --reproduce
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"; cd "$ROOT"
MODE=""; OUT="experimental/run-2026-11-29-ssp-e2e"; CYCLES=300
while [[ $# -gt 0 ]]; do case "$1" in
  --run|--verify-committed|--reproduce) MODE="${1#--}"; shift ;;
  --out) OUT="$2"; shift 2 ;; --cycles) CYCLES="$2"; shift 2 ;;
  --hole-check) shift; exec build/bin/examples/cep_ssp_hole_check "$@" ;;
  *) echo "✗ 未知参数: $1" >&2; exit 2 ;;
esac; done
[[ -z "$MODE" ]] && { echo "usage: $0 --run|--verify-committed|--reproduce" >&2; exit 2; }

preflight() {
  [[ -f .git && -d openspec ]] || { echo "✗ [SSPE2E-03] 必须从仓根运行" >&2; exit 2; }
  [[ -x build/bin/cpptlm_sim ]] || { echo "✗ [SSPE2E-03] 缺 build/bin/cpptlm_sim ⇒ 先跑 ./build.sh" >&2; exit 2; }
  python3 -c 'import h5py' 2>/dev/null || { echo "✗ [SSPE2E-03] 缺 h5py ⇒ pip install h5py" >&2; exit 2; }
}
emit_trace() { python3 - "$1" <<'PY'
import json,sys,h5py
d=sys.argv[1]; m=json.load(open(f"{d}/metrics.json",encoding="utf-8"))
with h5py.File(f"{d}/trace.h5","w") as f:
    f.attrs.update({"source":"ssp_e2e_run","grain":"run-summary","note":"run 级摘要，⛔ 不冒充 cycle-level"})
    g=f.create_group("run_summary")
    for k,v in m.items():
        if isinstance(v,(int,float)) and not isinstance(v,bool): g.create_dataset(k,data=v)
PY
}
assert_all() {            # $1 = 产物目录
  bash scripts/test/cep_ssp_e2e_check.sh "$1"
}
preflight

case "$MODE" in
  verify-committed)
    python3 tools/ssp_gen_topology.py --template configs/cep_templates/ssp_e2e_mesh.template.json \
      --ssp-file configs/cep/user/mesh_cap_ssp.json --instance configs/cep_e2e_instances.json \
      --out configs/cep_ssp_e2e.json --check
    build/bin/examples/cep_instance_assembly_gate configs/cep_ssp_e2e.json | grep -q '\[IAG\] PASS — mounted='
    assert_all "$OUT"; echo "✓ --verify-committed 通过（零写盘）";;
  run)
    python3 tools/ssp_gen_topology.py --template configs/cep_templates/ssp_e2e_mesh.template.json \
      --ssp-file configs/cep/user/mesh_cap_ssp.json --instance configs/cep_e2e_instances.json \
      --out configs/cep_ssp_e2e.json --check
    build/bin/examples/cep_ssp_hole_check configs/cep/user/mesh_cap_ssp.json mesh_cap_ssp >/dev/null
    mkdir -p "$OUT"; rm -f "$OUT"/{metrics.json,simulation_config.json,trace.h5,report.html}
    build/bin/cpptlm_sim configs/cep_ssp_e2e.json --cycles "$CYCLES" --experiment-dir "$OUT" >/dev/null
    emit_trace "$OUT"
    python3 tools/render_report.py "$OUT" >/dev/null
    python3 tools/render_report.py "$OUT" --check >/dev/null
    assert_all "$OUT"; echo "✓ --run 完成: $OUT";;
  reproduce)
    TMP="$(mktemp -d "${TMPDIR:-/tmp/opencode}/ssp-e2e-repro.XXXXXX")"
    build/bin/cpptlm_sim configs/cep_ssp_e2e.json --cycles "$CYCLES" --experiment-dir "$TMP" >/dev/null
    cmp "$TMP/metrics.json" "$OUT/metrics.json"
    cmp "$TMP/simulation_config.json" "$OUT/simulation_config.json"
    echo "✓ --reproduce 字节相同";;
esac
```

`scripts/test/cep_ssp_e2e_check.sh` 断言（目录参数缺省取证据目录）：4 件齐备 · `_measured` 恰 2 项 · 13 必纳全 not-collected 且有原因 · 双向 > 0 · 档位 4 字段 · `preregistration_deviation` · `render_report --check`。

- [ ] **Step 4: Run test to verify it passes**

Run: `bash scripts/test/cep_ssp_e2e_check.sh`
Expected: PASS（含 `--verify-committed` 零写盘）

- [ ] **Step 5: Defer commit**

同上。

---

### Task 8: 台账与档位 + 退役标注 + 可抄走文档

**Files:**
- Modify: `test/cep_e2e_runs.jsonl` · `test/cep_e2e_run_tiers.json`
- Modify: `test/test_cep_ssp_experiment_emit.cc` · `scripts/test/cep_experiment_run.sh`
- Create: `docs/guide/cep-ssp-e2e-demo.md`
- Modify: `scripts/README.md` · `docs/ONBOARDING.md` · `docs/REPO-MAP.md`

- [ ] **Step 1: Write the failing test**

```bash
bash scripts/test/cep_e2e_reconcile_check.sh >/dev/null 2>&1 && ok "台账双向一致" || ng "台账不一致"
grep -q 'harness-only' test/test_cep_ssp_experiment_emit.cc && ok "旧装置已标 harness-only" || ng "缺 harness-only 标注"
grep -q 'harness-only' scripts/test/cep_experiment_run.sh && ok "旧脚本已标 harness-only" || ng "缺 harness-only 标注"
```

- [ ] **Step 2: Run test to verify it fails**

Run: 上述片段
Expected: FAIL（台账缺行 / 无标注）

- [ ] **Step 3: Write minimal implementation**

- `test/cep_e2e_runs.jsonl` 追加一行（`run_id: cep-ssp-e2e-2026-11-29`，`metrics_path` 指证据目录，`metrics_sha256` 用 `sha256sum` 实测值，`metrics_13` 全 `not-collected` + `metrics_13_reasons`，`ic3_verdict: "⚪ 不适用"`，`evidence_scope` 含档 0 词 + 限定语）；
- `run_tiers` 加 `"cep-ssp-e2e-2026-11-29": 0` + `declaration_required` 加同名；
- 两个旧产物各加一行注释与输出文案 `harness-only`（⛔ 不改产出语义）；
- `docs/guide/cep-ssp-e2e-demo.md` 写 3 条命令 + 期望输出摘要 + 前置 + 边界（`trace.h5`/`report.html` 不入库）。

- [ ] **Step 4: Run test to verify it passes**

Run: `bash scripts/test/cep_e2e_reconcile_check.sh && ctest --test-dir build -R cep_ --output-on-failure`
Expected: PASS

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。
