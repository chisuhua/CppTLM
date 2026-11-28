# cep-ssp-config-surface Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 给 SSP 声明面补上**可配置的定位入口** —— `cep.ssps` 四形态 + 10 条解析规则（固定红因码 `SSPCFG-01..12`）+ 目录化冻结边界 + 消费者零残留迁移。

**Architecture:** 新增 header-only `include/tlm/cep/ssp_config_surface.hh` 承担**文件系统面**（四形态分发 · 10 条规则 · 合并 · 逐件 provenance）；`instance_assembly_loader.hh` 只做**接线**（四形态 → `source_error` / `ssps_unavailable` 二选一）；`ssp_loader.hh` 的**语义**面不动。冻结边界由**目录**表达：`configs/cep/std/` 逐件入冻结清单（需授权）、`configs/cep/user/` 免授权。

**Tech Stack:** C++17 · nlohmann/json · `std::filesystem`（C++23，per `CMakeLists.txt:45`）· Catch2 v3 · bash 闸脚本 · OpenSpec（change-local delta spec）。

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `include/tlm/cep/ssp_config_surface.hh` | **新建**：`cep.ssps` 四形态解析 + 10 条规则 + 合并 + 逐件 provenance + 红因码 `SSPCFG-01..12` |
| `include/tlm/cep/instance_assembly_loader.hh` | 改：接线 `cep.ssps`（显式失败 ⇒ `source_error`；缺省不可读 ⇒ `ssps_unavailable`） |
| `include/tlm/cep/instance_assembly_gate.hh` | 改：`[IAG-09]` 的判定对象改「合并后文档」 |
| `include/tlm/cep/ssp_interpreter.hh` · `ssp_loader.hh` | 改：注释与声明源清单改指新声明面（⛔ 语义面零改动） |
| `include/tlm/cep/AGENTS.md` | 改：铁律 3（schema 成对）口径 + 声明源清单 |

### Declarations（数据件）

| File | Responsibility |
|---|---|
| `configs/cep/std/mesif_ssp.json` · `configs/cep/std/tilelink_cap_ssp.json` | **新建**：从旧 `include/tlm/cep/ssps.json` 拆出的 2 件内置声明（**完整文档**形态） |
| `configs/cep/user/.gitkeep` | **新建**：`user/` 空目录占位（git 不保存空目录 ⇒ 非 `.json` 白名单） |
| `include/tlm/cep/ssps.json` | **删除**（⛔ 不留双真源） |

### Tests & Gates

| File | Responsibility |
|---|---|
| `scripts/test/cep_ssp_layout_check.sh` | **新建**：10 条规则 × **红因签名断言** + 第 10 条 + 空 glob + 零残留 + ≥2 决定性变异 |
| `test/test_cep_ssp_layout.sh` | **新建**：C++ 侧规则用例（被上面那个闸调用，或直接跑 Catch2） |
| `scripts/test/cep_freeze_check.sh` | 改：新增 glob + **「该 glob 匹配数 > 0」断言**（显式白名单）+ C-1b 移出声明行 |
| `scripts/test/cep_ssp_check.sh` | 改：`DATA=` 改目录面 + D-2/D-3/A-9 逐件化 + D-1 成对口径重述 |
| `scripts/test/config_type_registration_check.sh` | 改：排除 `configs/cep/user/` |
| `test/cep_adr_parser.hh` | 改：`parse_registered_ssp_ids()` **改调 loader API**（⛔ 不再纯文本扫描） |
| `test/CMakeLists.txt` | 改：注册 `cep_ssp_layout_check` |

---

### Task 1: 红因码族与错误载体

**Files:**
- Create: `include/tlm/cep/ssp_config_surface.hh`
- Test: `test/test_cep_ssp_layout.cc`（新建）

- [ ] **Step 1: Write the failing test**

```cpp
// test/test_cep_ssp_layout.cc —— 红因码族存在性 + 形态
#include <catch2/catch_test_macros.hpp>
#include "tlm/cep/ssp_config_surface.hh"

TEST_CASE("SSPCFG 码族齐备且互不重复", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    const auto codes = detail::all_codes();
    REQUIRE(codes.size() == 12);                       // SSPCFG-01..12
    REQUIRE(std::set<std::string>(codes.begin(), codes.end()).size() == 12);
    REQUIRE(detail::code_of("SSPCFG-09") == "SSPCFG-09");
    REQUIRE(detail::code_of("E2") == "");               // ⛔ 不复用既有 E 码
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `cmake --build build -j2 --target cpptlm_tests && ./build/bin/cpptlm_tests "[cep][ssp][layout]"`
Expected: **编译失败**（`tlm/cep/ssp_config_surface.hh` 不存在）

- [ ] **Step 3: Write minimal implementation**

```cpp
// include/tlm/cep/ssp_config_surface.hh（骨架）
#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace tlm::cep::ssp_surface {

/// 固定红因码族（⛔ 不复用 E1~E16；前缀化先例 = SSPENG-01..05）
inline constexpr const char* kCodeFamily = "SSPCFG";

struct LayoutError {
    std::string code;    ///< "SSPCFG-09"
    std::string detail;  ///< 人读
    std::string file;    ///< 触发文件（相对路径）；无则空
};

namespace detail {
inline std::vector<std::string> all_codes() {
    return {"SSPCFG-01","SSPCFG-02","SSPCFG-03","SSPCFG-04","SSPCFG-05","SSPCFG-06",
            "SSPCFG-07","SSPCFG-08","SSPCFG-09","SSPCFG-10","SSPCFG-11","SSPCFG-12"};
}
inline std::string code_of(const std::string& s) {
    const auto& all = all_codes();
    return std::find(all.begin(), all.end(), s) != all.end() ? s : std::string();
}
} // namespace detail
} // namespace tlm::cep::ssp_surface
```

- [ ] **Step 4: Run test to verify it passes**

Run: `./build/bin/cpptlm_tests "[cep][ssp][layout]"`
Expected: **PASS**（1 case / N assertions）

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。

---

### Task 2: 文件形态 + 缺省形态 + 三态语义（第一半）

**Files:**
- Modify: `include/tlm/cep/ssp_config_surface.hh`
- Test: `test/test_cep_ssp_layout.cc`

- [ ] **Step 1: Write the failing test**

```cpp
TEST_CASE("文件形态可解析 · 缺省形态落默认目录", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    Surface out;
    REQUIRE(resolve_file("include/tlm/cep/ssps.json", out).ok);
    REQUIRE(out.doc.contains("ssps"));
    REQUIRE(out.doc["ssps"].size() == 2);
    REQUIRE(out.source_error == false);      // 显式形态成功 ⇒ 不是错误
}

TEST_CASE("显式形态不可读 ⇒ 红（SSPCFG-12）", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    Surface out;
    const auto r = resolve_file("no/such/file.json", out);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.error.code == "SSPCFG-12");
    REQUIRE(out.source_error == true);       // ⛔ 显式失败必须走 source_error
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `./build/bin/cpptlm_tests "[cep][ssp][layout]"`
Expected: **编译失败**（`resolve_file` 未声明）

- [ ] **Step 3: Write minimal implementation**

```cpp
struct Surface {
    nlohmann::json doc;                 ///< 合并后文档
    bool source_error = false;          ///< 显式形态失败 ⇒ 红
    bool unavailable = false;           ///< 缺省形态不可读 ⇒ 不阻断
    LayoutError error;                  ///< 红因（source_error 时有效）
    std::vector<std::string> sources;   ///< 逐件来源文件
};

struct ResolveResult { bool ok = false; LayoutError error; };

inline ResolveResult resolve_file(const std::string& path, Surface& out) {
    nlohmann::json d;
    std::string err;
    if (!read_json_file(path, d, err)) {
        out.source_error = true;
        return {false, LayoutError{"SSPCFG-12", err, path}};
    }
    out.doc = d;
    out.sources.push_back(path);
    return {true, {}};
}
```

- [ ] **Step 4: Run test to verify it passes**

Run: `./build/bin/cpptlm_tests "[cep][ssp][layout]"`
Expected: **PASS**

- [ ] **Step 5: Defer commit**

---

### Task 3: 目录形态 —— 布局 / 逃逸 / symlink / 扩展名

**Files:**
- Modify: `include/tlm/cep/ssp_config_surface.hh`
- Test: `test/test_cep_ssp_layout.cc`

- [ ] **Step 1: Write the failing test**

```cpp
TEST_CASE("目录形态：只认 std/user 且不递归", "[cep][ssp][layout]") {
    using namespace tlm::cep::ssp_surface;
    // fixture: tmp/std/a.json, tmp/user/b.json, tmp/other/c.json, tmp/std/sub/d.json, tmp/root.json
    Surface out;
    auto r = resolve_dir(tmp_dir, out);
    REQUIRE_FALSE(r.ok);
    REQUIRE(r.error.code == "SSPCFG-02");   // 其它子目录 / 根级 .json
}

TEST_CASE("目录形态：逃逸与 symlink 判红", "[cep][ssp][layout]") {
    REQUIRE(resolve_dir(tmp_with_dotdot, out).error.code == "SSPCFG-04");
    REQUIRE(resolve_dir(tmp_with_symlink, out).error.code == "SSPCFG-05");
    REQUIRE(resolve_dir(tmp_with_uppercase_ext, out).error.code == "SSPCFG-06");
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `./build/bin/cpptlm_tests "[cep][ssp][layout]"`
Expected: **编译失败**（`resolve_dir` 未声明）

- [ ] **Step 3: Write minimal implementation**

```cpp
// 规则 1/2/3/扩展名 四条判据（要点）
// ① 枚举 <dir> 下的**条目**：任何名字不是 "std" 且不是 "user" 的**目录** ⇒ SSPCFG-02
//    任何 <dir>/*.json（根级）⇒ SSPCFG-02
// ② std/ 或 user/ 下的**子目录** ⇒ SSPCFG-11（不递归，但也不静默忽略）
// ③ 每个候选件：std::filesystem::canonical(root) 与 canonical(file) 的父路径比较，
//    两侧都 realpath 后比较（⛔ 不用字面前缀 ⇒ 容器 /workspace→/mnt symlink 不假红）
//    不在 root 内 ⇒ SSPCFG-04
// ④ canonical(file) == file ⇒ 已是 realpath；若 symlink_status(file) 是 symlink ⇒ SSPCFG-05
// ⑤ 扩展名必须**恰好** ".json"（⛔ ".JSON" 也红）⇒ 否则 SSPCFG-06
```

- [ ] **Step 4: Run test to verify it passes**

Run: `./build/bin/cpptlm_tests "[cep][ssp][layout]"`
Expected: **PASS**

- [ ] **Step 5: Defer commit**

---

### Task 4: 目录形态 —— source 规则 / 空 std / 跨文件 id / `..` 段

**Files:**
- Modify: `include/tlm/cep/ssp_config_surface.hh`
- Test: `test/test_cep_ssp_layout.cc`

- [ ] **Step 1: Write the failing test**

```cpp
TEST_CASE("目录形态：source 规则按条目判", "[cep][ssp][layout]") {
    REQUIRE(resolve_dir(std_with_user_defined, out).error.code == "SSPCFG-07");
    REQUIRE(resolve_dir(user_without_source,   out).error.code == "SSPCFG-08");
}
TEST_CASE("目录形态：空 std ⇒ 红 · 空 user ⇒ 合法", "[cep][ssp][layout]") {
    REQUIRE(resolve_dir(empty_std_dir, out).error.code == "SSPCFG-01");
    REQUIRE(resolve_dir(std_only_dir,  out).ok);        // user/ 空 ⇒ 合法
}
TEST_CASE("目录形态：跨文件 id 重复 ⇒ 红（SSPCFG-09）", "[cep][ssp][layout]") {
    REQUIRE(resolve_dir(dup_id_dir, out).error.code == "SSPCFG-09");
}
TEST_CASE("目录形态：含 . / .. 段的路径 ⇒ 红（SSPCFG-10）", "[cep][ssp][layout]") {
    REQUIRE(resolve_dir(dotdot_segment_dir, out).error.code == "SSPCFG-10");
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `./build/bin/cpptlm_tests "[cep][ssp][layout]"`
Expected: **编译失败 / 断言失败**（规则未实现）

- [ ] **Step 3: Write minimal implementation**

```cpp
// 规则 6/7/9/10 的判据（要点）
// ⑥ std/ 下解析出 0 个 SSP 条目 ⇒ SSPCFG-01（user/ 0 个 ⇒ 合法）
// ⑦ 逐**条目**判 source：std/ 条目带 source=="user_defined" ⇒ SSPCFG-07；
//    user/ 条目缺该字段 ⇒ SSPCFG-08（⛔ 其它字面量由既有 E15 兜底，不抢码）
// ⑨ 合并时按 id 建索引；跨文件同 id ⇒ SSPCFG-09（⛔ 不复用 E2）
// ⑩ 候选件的**相对路径**若含 "." 或 ".." 段 ⇒ SSPCFG-10
//    （realpath 在内但字面不匹配 configs/cep/std/*.json ⇒ 会逃出冻结展开集）
```

- [ ] **Step 4: Run test to verify it passes**

Run: `./build/bin/cpptlm_tests "[cep][ssp][layout]"`
Expected: **PASS**

- [ ] **Step 5: Defer commit**

---

### Task 5: 合并契约 + 逐件 provenance

**Files:**
- Modify: `include/tlm/cep/ssp_config_surface.hh`
- Test: `test/test_cep_ssp_layout.cc`

- [ ] **Step 1: Write the failing test**

```cpp
TEST_CASE("合并后文档含全部条目 + 逐件来源", "[cep][ssp][layout]") {
    Surface out;
    REQUIRE(resolve_dir(multi_dir, out).ok);
    REQUIRE(out.doc["ssps"].size() == 3);
    REQUIRE(out.sources.size() == 3);                 // 逐件来源文件
    REQUIRE(out.provenance["mesif_ssp"].subdir == "std");  // 条目 → 来源子目录
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `./build/bin/cpptlm_tests "[cep][ssp][layout]"`
Expected: 断言失败（`provenance` 字段未实现）

- [ ] **Step 3: Write minimal implementation**

```cpp
// 合并：doc = {"schema": <第一件的 schema>, "ssps": [全部条目按 std→user→文件名序]}
// provenance: id → {file, subdir}（⛔ 规则 9：所有消费者吃**整份** doc，不只合并 id 列表）
```

- [ ] **Step 4: Run test to verify it passes**

Run: `./build/bin/cpptlm_tests "[cep][ssp][layout]"`
Expected: **PASS**

- [ ] **Step 5: Defer commit**

---

### Task 6: 内联形态（对象）+ 数组判红 + 类型非法

**Files:**
- Modify: `include/tlm/cep/ssp_config_surface.hh`
- Test: `test/test_cep_ssp_layout.cc`

- [ ] **Step 1: Write the failing test**

```cpp
TEST_CASE("内联对象可解析；数组 / 数字 / 布尔 / null ⇒ 红", "[cep][ssp][layout]") {
    Surface out;
    REQUIRE(resolve_inline(nlohmann::json::parse(R"({"schema":"cep-ssp-declaration/v1","ssps":[{"id":"x"}]})"), out).ok);
    for (auto bad : {nlohmann::json::parse("[]"), nlohmann::json(1), nlohmann::json(true), nlohmann::json()}) {
        Surface o2;
        REQUIRE(resolve_inline(bad, o2).error.code == "SSPCFG-03");
    }
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `./build/bin/cpptlm_tests "[cep][ssp][layout]"`
Expected: 编译失败（`resolve_inline` 未声明）

- [ ] **Step 3: Write minimal implementation**

```cpp
// 内联：**只接受对象**（⛔ 数组必红 SSPCFG-03 —— ssp_loader 要求 schema 字面量 + ssps 非空数组）
// 内联对象仍走同一套「文档形状」校验（复用 ssp_loader 的判定，⛔ 不复制实现）
```

- [ ] **Step 4: Run test to verify it passes**

Run: `./build/bin/cpptlm_tests "[cep][ssp][layout]"`
Expected: **PASS**

- [ ] **Step 5: Defer commit**

---

### Task 7: 接线 —— `instance_assembly_loader.hh`

**Files:**
- Modify: `include/tlm/cep/instance_assembly_loader.hh:36-40,78-150`
- Test: `test/test_cep_instance_assembly.cc`

- [ ] **Step 1: Write the failing test**

```cpp
TEST_CASE("cep.ssps 四形态接线 + 红因不失真", "[cep][ssp][layout]") {
    // 显式给不存在的路径 ⇒ source_error == true（⛔ 不是 ssps_unavailable）
    // 缺省且默认目录不可读 ⇒ ssps_unavailable == true，source_error == false
    // 显式给目录且合法 ⇒ ssps_doc 含合并后条目
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `./build/bin/cpptlm_tests "[cep][ssp][layout]"`
Expected: 断言失败（`cep.ssps` 未被读取）

- [ ] **Step 3: Write minimal implementation**

```cpp
// instance_assembly_loader.hh：
//   const auto& cep = config.value("cep", nlohmann::json::object());
//   if (cep.contains("ssps")) {
//       const auto& s = cep.at("ssps");
//       if (s.is_string())      → resolve_file 或 resolve_dir（按 stat 判定）
//       else if (s.is_object()) → resolve_inline
//       else                    → SSPCFG-03（source_error）
//   } else {
//       // 缺省：resolve_dir(kDefaultSspsDir="configs/cep/")
//       //   不可读 ⇒ ssps_unavailable = true（不阻断，⛔ 不得 source_error）
//       //   可读但 0 个 ⇒ source_error（SSPCFG-01）
//   }
//   ⛔ kDefaultSspsPath 常量删除（不留第二默认路径常量）
```

- [ ] **Step 4: Run test to verify it passes**

Run: `./build/bin/cpptlm_tests "[cep][ssp][layout]" && ./build/bin/cpptlm_tests "[cep][instance-assembly]"`
Expected: **PASS**

- [ ] **Step 5: Defer commit**

---

### Task 8: 声明件迁移 —— 新建 std 件 + 删旧件 + user 目录

**Files:**
- Create: `configs/cep/std/mesif_ssp.json`, `configs/cep/std/tilelink_cap_ssp.json`
- Create: `configs/cep/user/.gitkeep`
- Delete: `include/tlm/cep/ssps.json`

- [ ] **Step 1: Write the failing test**

```bash
# test/test_cep_ssp_gen_topology.sh 的 G13（入库示例未漂移）在旧路径下仍绿 ⇒ 不够
# ⇒ 本任务的自检脚本（临时）：旧件存在 ⇒ 红
test ! -f include/tlm/cep/ssps.json && echo "旧件已退场"
```

- [ ] **Step 2: Run test to verify it fails**

Run: `test ! -f include/tlm/cep/ssps.json && echo ok || echo "旧件仍在 ⇒ 失败"`
Expected: **失败**（旧件仍在）

- [ ] **Step 3: Write minimal implementation**

```bash
python3 - <<'PY'
import json, pathlib
src = json.load(open("include/tlm/cep/ssps.json", encoding="utf-8"))
out = pathlib.Path("configs/cep/std"); out.mkdir(parents=True, exist_ok=True)
for s in src["ssps"]:
    doc = {"schema": src["schema"], "ssps": [s]}
    (out / f"{s['id']}.json").write_text(json.dumps(doc, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
pathlib.Path("configs/cep/user").mkdir(parents=True, exist_ok=True)
pathlib.Path("configs/cep/user/.gitkeep").write_text("", encoding="utf-8")
PY
rm include/tlm/cep/ssps.json
```

- [ ] **Step 4: Run test to verify it passes**

Run: `test ! -f include/tlm/cep/ssps.json && ls configs/cep/std/`
Expected: **PASS** + 列出 2 件

- [ ] **Step 5: Defer commit**

---

### Task 9: 消费者迁移 —— 头 / 文档 5 处

**Files:**
- Modify: `include/tlm/cep/ssp_interpreter.hh`, `ssp_loader.hh`, `instance_assembly_gate.hh`, `instance_assembly_loader.hh`, `include/tlm/cep/AGENTS.md`

- [ ] **Step 1: Write the failing test**

```bash
grep -rn "include/tlm/cep/ssps.json" include/ | grep -v AGENTS.md   # 期望 0 命中
```

- [ ] **Step 2: Run test to verify it fails**

Run: `grep -rn "include/tlm/cep/ssps.json" include/ | grep -v AGENTS.md | wc -l`
Expected: **> 0**（尚未迁移）

- [ ] **Step 3: Write minimal implementation**

把 4 个头里的「`ssps.json`」注释/常量引用改指 `configs/cep/std/`（或新头 `ssp_config_surface.hh`）；`AGENTS.md` 的声明源清单同步。

- [ ] **Step 4: Run test to verify it passes**

Run: `grep -rn "include/tlm/cep/ssps.json" include/ | grep -v AGENTS.md | wc -l`
Expected: **0**

- [ ] **Step 5: Defer commit**

---

### Task 10: 消费者迁移 —— 测试 9 处（含 `parse_registered_ssp_ids` 改调 loader API）

**Files:**
- Modify: `test/cep_adr_parser.hh:663-700`, `test/test_cep_instance_assembly.cc`, `test/test_cep_schema.cc`, `test/test_cep_ssp_contract.cc`, `test/test_cep_ssp_declaration.cc`, `test/test_cep_ssp_driven_engine.cc`, `test/test_cep_ssp_experiment_emit.cc`, `test/test_cep_ssp_runtime.cc`, `test/test_cep_ssp_gen_topology.sh`

- [ ] **Step 1: Write the failing test**

```bash
grep -rn "include/tlm/cep/ssps.json" test/ | wc -l    # 期望 0
```

- [ ] **Step 2: Run test to verify it fails**

Run: `grep -rn "include/tlm/cep/ssps.json" test/ | wc -l`
Expected: **> 0**

- [ ] **Step 3: Write minimal implementation**

⭐ `test/cep_adr_parser.hh::parse_registered_ssp_ids()`：删掉纯文本扫描，改调 loader API：

```cpp
// ⛔ 不再扫描 "ssps" 数组段文本（目录形态下必然失效）
inline std::set<std::string> parse_registered_ssp_ids(const nlohmann::json& merged_doc) {
    return tlm::cep::ssp::registered_ssp_ids(merged_doc);
}
```

其余测试的路径字面量改指 `configs/cep/std/`（或用新 API 拿合并文档）。

- [ ] **Step 4: Run test to verify it passes**

Run: `grep -rn "include/tlm/cep/ssps.json" test/ | wc -l && ./build/bin/cpptlm_tests "[cep]"`
Expected: **0** + 全绿

- [ ] **Step 5: Defer commit**

---

### Task 11: 消费者迁移 —— 闸 3 处

**Files:**
- Modify: `scripts/test/cep_ssp_check.sh:43,91`, `scripts/test/cep_freeze_check.sh:46-90`, `scripts/README.md`

- [ ] **Step 1: Write the failing test**

```bash
grep -rn "include/tlm/cep/ssps.json" scripts/ | wc -l    # 期望 0
```

- [ ] **Step 2: Run test to verify it fails**

Run: `grep -rn "include/tlm/cep/ssps.json" scripts/ | wc -l`
Expected: **> 0**

- [ ] **Step 3: Write minimal implementation**

- `cep_ssp_check.sh`：`DATA="$INC/ssps.json"` ⇒ `DATA_DIR="configs/cep/std"` + `DATA_USER_DIR="configs/cep/user"`；Python 判据块改为**逐件**校验（`std/` + `user/` 合并后判 D-2/D-3/A-9）。
- `cep_freeze_check.sh`：枚举行改指新 glob（见 Task 12）。
- `scripts/README.md`：闸表行更新。

- [ ] **Step 4: Run test to verify it passes**

Run: `grep -rn "include/tlm/cep/ssps.json" scripts/ | wc -l && bash scripts/test/cep_ssp_check.sh`
Expected: **0** + rc=0

- [ ] **Step 5: Defer commit**

---

### Task 12: 冻结面 —— 新增 glob + 空 glob 断言 + C-1b 移出声明行

**Files:**
- Modify: `scripts/test/cep_freeze_check.sh:46-90`（FROZEN_GLOBS）+ 空 glob 断言段
- Modify: `.rddf/roadmap/objectives/obj-cep-platform.md`（Entry #566 的 C-1b 声明行已就位 ⇒ 本任务只**核**）

- [ ] **Step 1: Write the failing test**

```bash
# 临时清空 std/ ⇒ 空 glob 断言必须红
mv configs/cep/std /tmp/opencode/std_bak && mkdir -p configs/cep/std
bash scripts/test/cep_freeze_check.sh; rc=$?; rmdir configs/cep/std; mv /tmp/opencode/std_bak configs/cep/std
echo "rc=$rc (期望非 0)"
```

- [ ] **Step 2: Run test to verify it fails**

Run: 同上
Expected: **rc=0**（断言未实现 ⇒ 不红 ⇒ 判别力为零）

- [ ] **Step 3: Write minimal implementation**

```bash
# FROZEN_GLOBS 追加（字面 glob，⛔ 不得用 **）：
#   "configs/cep/std/*.json"
# 空 glob 断言（**显式白名单**，⛔ 不推广为「所有 glob 必须非空」）：
#   MUST_NONEMPTY_GLOBS=("configs/cep/std/*.json")
#   展开匹配数 == 0 ⇒ 报红（固定签名 "FROZEN_GLOB_EMPTY"）
```

- [ ] **Step 4: Run test to verify it passes**

Run: 同 Step 1（再跑一次）
Expected: **rc≠0** 且输出含 `FROZEN_GLOB_EMPTY`；恢复后 `bash scripts/test/cep_freeze_check.sh` ⇒ rc=0

- [ ] **Step 5: Defer commit**

---

### Task 13: 新闸 —— 10 条规则 × 红因签名断言 + 决定性变异

**Files:**
- Create: `scripts/test/cep_ssp_layout_check.sh`
- Modify: `test/CMakeLists.txt`

- [ ] **Step 1: Write the failing test**

```bash
# 闸脚本尚不存在 ⇒ 跑它应失败
bash scripts/test/cep_ssp_layout_check.sh; echo "rc=$?"
```

- [ ] **Step 2: Run test to verify it fails**

Run: 同上
Expected: **rc≠0**（文件不存在）

- [ ] **Step 3: Write minimal implementation**

```bash
#!/usr/bin/env bash
# scripts/test/cep_ssp_layout_check.sh —— 10 条规则 × **红因签名断言**
#   ⛔ 判据只认「红因签名命中」；⛔ 不断言 rc≠0
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"; cd "$ROOT" || exit 2
# 每条规则一个 fixture：造违规输入 ⇒ 期望输出含对应 SSPCFG-xx
# 例：SSPCFG-04（逃逸）
#   printf 'x' > /tmp/.../outside.json
#   期望：输出含 "SSPCFG-04"
# ≥2 条决定性变异：把某判据临时改坏 ⇒ 闸必须红（判别力自检）
```

- [ ] **Step 4: Run test to verify it passes**

Run: `bash scripts/test/cep_ssp_layout_check.sh`
Expected: 逐条「按签名红」全部命中 + 决定性变异自检通过 ⇒ rc=0

- [ ] **Step 5: Defer commit**

---

### Task 14: 新闸 —— 零残留 grep + 空 glob + 用户面隔离

**Files:**
- Modify: `scripts/test/cep_ssp_layout_check.sh`

- [ ] **Step 1: Write the failing test**

```bash
grep -rn "include/tlm/cep/ssps.json" include/ src/ test/ scripts/ tools/ configs/ examples/ \
  | grep -vE "^\S+:\s*#|冻结 ADR|豁免" | wc -l    # 期望 0
```

- [ ] **Step 2: Run test to verify it fails**

Run: 同上
Expected: **> 0**（若前序任务未做完）

- [ ] **Step 3: Write minimal implementation**

在闸里加三条判据：① **零残留 grep**（豁免清单逐条列出，仅含冻结 ADR/spec 引用）② 空 glob 断言（复用 Task 12 的口径）③ **用户面隔离**：在 `configs/cep/user/` 放一个畸形 json ⇒ 类型注册闸 rc 仍为 0、本闸红。

- [ ] **Step 4: Run test to verify it passes**

Run: `bash scripts/test/cep_ssp_layout_check.sh`
Expected: rc=0

- [ ] **Step 5: Defer commit**

---

### Task 15: `config_type_registration_check.sh` 排除 `configs/cep/user/`

**Files:**
- Modify: `scripts/test/config_type_registration_check.sh`（排除表）

- [ ] **Step 1: Write the failing test**

```bash
printf '{ broken' > configs/cep/user/_tmp_broken.json
bash scripts/test/config_type_registration_check.sh >/dev/null 2>&1; echo "rc=$? (期望 0)"
rm configs/cep/user/_tmp_broken.json
```

- [ ] **Step 2: Run test to verify it fails**

Run: 同上
Expected: **rc≠0**（当前会红全仓 CI）

- [ ] **Step 3: Write minimal implementation**

在排除表加 `configs/cep/user/`（同 `param_rules` 先例）。

- [ ] **Step 4: Run test to verify it passes**

Run: 同 Step 1
Expected: **rc=0**

- [ ] **Step 5: Defer commit**

---

### Task 16: SYN-2 生成物再生成（新路径）

**Files:**
- Modify: `configs/cep_ssp_soc_minimal.json`, `configs/cep_ssp_soc_minimal.json.provenance.json`
- Modify: `test/test_cep_ssp_gen_topology.sh`（G13 的路径）

- [ ] **Step 1: Write the failing test**

```bash
bash test/test_cep_ssp_gen_topology.sh 2>&1 | grep -E "G13"
```

- [ ] **Step 2: Run test to verify it fails**

Run: 同上
Expected: **G13 红**（`provenance` 记的 `ssp_file` 仍是旧路径 ⇒ 内容不一致）

- [ ] **Step 3: Write minimal implementation**

```bash
python3 tools/ssp_gen_topology.py --template configs/cep_templates/minimal_ssp_soc.template.json \
  --ssp-file configs/cep/std/mesif_ssp.json --out configs/cep_ssp_soc_minimal.json
```

- [ ] **Step 4: Run test to verify it passes**

Run: `bash test/test_cep_ssp_gen_topology.sh`
Expected: **G1~G14 全绿**

- [ ] **Step 5: Defer commit**

---

### Task 17: 冻结文本同步 + `ADR-CEP-24` append-only SU 重锚

**Files:**
- Modify: `openspec/specs/cep-core-contracts/spec.md:340`, `openspec/specs/cep-ssp-declaration/spec.md:21,60,65,71`, `openspec/specs/cep-ssp-runtime/spec.md:27`, `openspec/specs/cep-topology-synthesis/spec.md:15`
- Modify: `docs/adr/ADR-CEP-24-user-defined-ssp-declaration.md`（**仅追加** `## Status Update`）

- [ ] **Step 1: Write the failing test**

```bash
grep -rn "include/tlm/cep/ssps.json" openspec/specs/ docs/adr/ | wc -l    # 期望仅剩 ADR 的历史记述
```

- [ ] **Step 2: Run test to verify it fails**

Run: 同上
Expected: **> 0**（冻结 spec 仍指向旧路径 ⇒ 事实性腐化）

- [ ] **Step 3: Write minimal implementation**

- 4 份冻结 spec 的路径引用改指 `configs/cep/std/`（⛔ `cep-ssp-declaration:65` 的「schema 与数据件成对存在」义务条款要重述为「**一个 schema 覆盖一族声明件**」）。
- `ADR-CEP-24`：**仅追加** `## Status Update` 段，把 V-24-14/15/17 的锚点改指新 glob 与新计数（⛔ 决策正文不动）。

- [ ] **Step 4: Run test to verify it passes**

Run: `grep -rn "include/tlm/cep/ssps.json" openspec/specs/ | wc -l` ⇒ **0**；`bash scripts/test/cep_spec_strict_check.sh` ⇒ rc=0
Expected: PASS

- [ ] **Step 5: Defer commit**

---

### Task 18: schema 成对重述

**Files:**
- Modify: `include/tlm/cep/AGENTS.md`（铁律 3 + `:39` 声明源清单）, `scripts/test/cep_ssp_check.sh:87`（D-1）

- [ ] **Step 1: Write the failing test**

```bash
grep -n "成对" include/tlm/cep/AGENTS.md scripts/test/cep_ssp_check.sh | wc -l
```

- [ ] **Step 2: Run test to verify it fails**

Run: 同上（记录基线行数，供 Step 4 比对）
Expected: 基线（记录即可）

- [ ] **Step 3: Write minimal implementation**

口径改为「**一个 schema 覆盖一族声明件**」：`ssp.schema.json` 覆盖 `configs/cep/std/*.json` 与 `configs/cep/user/*.json` 全部 ⇒ D-1 判据改为「每件都能过 `ssp.schema.json` 的形状」（⛔ 不再要求「一数据件 ↔ 一同名 schema」）。

- [ ] **Step 4: Run test to verify it passes**

Run: `bash scripts/test/cep_ssp_check.sh` ⇒ rc=0（⛔ 旧 D-1 口径已不再适用 ⇒ 判据必须同步改，否则恒红）

- [ ] **Step 5: Defer commit**

---

### Task 19: 载体登记

**Files:**
- Modify: `test/CMakeLists.txt`, `scripts/README.md`, `docs/ONBOARDING.md`, `configs/AGENTS.md`, `AGENTS.md`, `docs/REPO-MAP.md`

- [ ] **Step 1: Write the failing test**

```bash
ctest --test-dir build -N | grep cep_ssp_layout_check   # 期望 1
python3 scripts/test/agents_md_lint.py --all --strict     # 期望 0
```

- [ ] **Step 2: Run test to verify it fails**

Run: 同上
Expected: **ctest 无该测试** / lint 红（若新增了 `configs/cep/AGENTS.md` 则根清单未同步）

- [ ] **Step 3: Write minimal implementation**

- `test/CMakeLists.txt`：`add_test(NAME cep_ssp_layout_check COMMAND bash ${CMAKE_SOURCE_DIR}/scripts/test/cep_ssp_layout_check.sh)`
- `scripts/README.md` 闸表 + `docs/ONBOARDING.md §5.5` 脚本表 + `configs/AGENTS.md` 子目录表 + 根 `AGENTS.md` STRUCTURE + `docs/REPO-MAP.md` 逐文件清单
- 若新增 `configs/cep/AGENTS.md` ⇒ 同步根 AGENTS.md 的 **19 份子目录清单**（`agents_md_lint.py --all` 对账）

- [ ] **Step 4: Run test to verify it passes**

Run: `ctest --test-dir build -N | grep cep_ssp_layout_check` ⇒ 1；`python3 scripts/test/agents_md_lint.py --all --strict` ⇒ rc=0
Expected: PASS

- [ ] **Step 5: Defer commit**

---

### Task 20: 五步链 + 全量回归 + 遗留清扫

**Files:**
- Modify: `docs/implementation/2026-10-21-cep-stage0-freeze-manifest.json`（由闸生成）

- [ ] **Step 1: Write the failing test**

```bash
bash scripts/test/cep_freeze_check.sh >/dev/null 2>&1; echo "rc=$? (期望 0，但此时新件未登记 ⇒ 预期非 0)"
```

- [ ] **Step 2: Run test to verify it fails**

Run: 同上
Expected: **rc≠0**（新 main spec / 新 std 件未登记）

- [ ] **Step 3: Write minimal implementation（五步链 · ⛔ 不得合并提交）**

```bash
# ① 台账 Entry #566 已落（含 C-1b 移出声明行）
# ② 产物 commit（本 plan 的全部代码/数据/文档改动）
# ③ 清单重生成
bash scripts/test/cep_freeze_check.sh --update --authorized-by "Entry #566"
# ④ 清单**单独** commit
# ⑤ 无参复验
bash scripts/test/cep_freeze_check.sh; echo "rc=$? (期望 0)"
```

- [ ] **Step 4: Run test to verify it passes**

Run: 全量回归：`./build/bin/cpptlm_tests "[cep]"` + `ctest --test-dir build -j4` + `for s in scripts/test/cep_*.sh; do bash "$s" || echo "FAIL $s"; done` + `openspec validate cep-ssp-config-surface --strict`
Expected: 全绿（遗留清扫：TODO/FIXME/HACK/.disabled/skip 测试 均 0）

- [ ] **Step 5: Defer commit**

（archive 阶段统一提交；⛔ 本任务不单独 commit）
