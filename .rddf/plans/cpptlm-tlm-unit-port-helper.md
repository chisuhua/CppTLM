# cpptlm-tlm-unit-port-helper Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 为 `TlmUnit` 增加 Packet 端口声明 helper（三重载，返回 `std::unique_ptr`，一行创建 + mirror），并迁移 `TlmUnitPacketShell`、8 个参考模块与两份 guide，旧构造/夹具/冻结面行为不变。

**Architecture:** helper 是 `TlmUnit` 的薄方法：`make_unique` 到局部 `unique_ptr` → `getPortManager().mirrorExisting{Upstream,Downstream}Port(label, raw)` → 返回 `unique_ptr`；空标签由 helper 显式抛 `TlmUnitBoundaryError`，重复/含点标签沿用 `PortManager` 原文案；异常时 map 未写入且端口随 `unique_ptr` 释放。端口构造语义/`PortManager` mirror 语义/冻结面零改动。

**Tech Stack:** C++23 · Catch2 v3.7.0 · CMake（`build` 目录）· OpenSpec CLI

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `include/core/tlm_unit.hh` | 三个 helper：`declarePacketTargetPort(label)` / `declarePacketInitiatorPort(label)`（canonical）/ `declarePacketInitiatorPort(label, PacketDirection)`（legacy） |
| `src/core/tlm_unit_packet_shell.cc` | `req_in_` → `declarePacketTargetPort("req_in")`；`rsp_out_` → `declarePacketInitiatorPort("rsp_out", PacketDirection::Response)` |
| `examples/tlm_unit_modules/tlm_unit_typical_modules.hh` | 8 个参考模块的端口创建全部改用 helper（canonical 用 1 参；逻辑边/成员类型/签名不变） |

### Spec Delta（change-local）

| File | Responsibility |
|---|---|
| `openspec/changes/cpptlm-tlm-unit-port-helper/specs/tlm-unit-assembly-surface/spec.md` | ADDED `tlm-unit-port-helper`（PORT-HELPER-01/02/03） |

### Docs

| File | Responsibility |
|---|---|
| `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` | §0 最小骨架改 helper 写法；§1.1 补 helper 一句；§1.2 模式表补 helper 构造方式 |
| `docs/guide/TLM_UNIT_EXAMPLES.md` | §2 共同写法第 1~2 条改 helper 写法 |

### Tests

| File | Responsibility |
|---|---|
| `test/test_tlm_unit_port_helper.cc` | 新增：PORT-HELPER-01/02/03（三重载/模式/JSON 可连接/空标签/重复与含点原文案/无残留/纯数字时机/壳与参考模块迁移后模式标签） |

---

### Task 1: `TlmUnit` 端口声明 helper 三重载 + 单测

**Files:**
- Modify: `include/core/tlm_unit.hh`
- Create: `test/test_tlm_unit_port_helper.cc`

- [ ] **Step 1: Write the failing test**

新建 `test/test_tlm_unit_port_helper.cc`：

```cpp
// test/test_tlm_unit_port_helper.cc
// cpptlm-tlm-unit-port-helper 的可机判判据（PORT-HELPER-01 ~ 03）
//
// 关联 change: cpptlm-tlm-unit-port-helper
// 关联决策:   docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md（D25-2）
//
// 作者: CppTLM Team
// 日期: 2026-12-21
#include <catch2/catch_all.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "../examples/tlm_unit_modules/tlm_unit_typical_modules.hh"

#include "core/event_queue.hh"
#include "core/module_factory.hh"
#include "core/tlm_unit.hh"
#include "core/tlm_unit_packet_port.hh"
#include "core/tlm_unit_packet_shell.hh"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <unistd.h>
#include <vector>

using json = nlohmann::json;
using namespace cpptlm;

namespace {

/// 三重载探针：target 1 参 / initiator 1 参 canonical / initiator 2 参 legacy Response
class HelperProbeUnit : public TlmUnit {
public:
    explicit HelperProbeUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        in_ = declarePacketTargetPort("pkt_in");
        out_ = declarePacketInitiatorPort("pkt_out");
        rsp_ = declarePacketInitiatorPort("rsp_out", cpptlm::PacketDirection::Response);
    }
    std::string get_module_type() const override { return "HelperProbeUnit"; }
    cpptlm::TlmUnitPacketPortTarget* inPort() { return in_.get(); }
    cpptlm::TlmUnitPacketPortInitiator* outPort() { return out_.get(); }
    cpptlm::TlmUnitPacketPortInitiator* rspPort() { return rsp_.get(); }

private:
    std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> in_;
    std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> out_;
    std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> rsp_;
};

/// 纯数字标签探针：declare 期不抛；错误保持在 JSON 连接解析期
class NumericDeclUnit : public TlmUnit {
public:
    explicit NumericDeclUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {
        in_ = declarePacketTargetPort("42");
        out_ = declarePacketInitiatorPort("7");
    }
    std::string get_module_type() const override { return "NumericDeclUnit"; }

private:
    std::unique_ptr<cpptlm::TlmUnitPacketPortTarget> in_;
    std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator> out_;
};

/// 空 TlmUnit：直接调用 helper 测标签校验/异常安全
class BareUnit : public TlmUnit {
public:
    explicit BareUnit(const std::string& n, EventQueue* eq) : TlmUnit(n, eq) {}
    std::string get_module_type() const override { return "BareUnit"; }
};

bool g_registered = false;
void ensure_registered() {
    if (g_registered) return;
    ModuleFactory::registerModule<HelperProbeUnit>("HelperProbeUnit");
    ModuleFactory::registerModule<NumericDeclUnit>("NumericDeclUnit");
    g_registered = true;
}

std::string capture_stderr(const std::function<void()>& fn) {
    std::fflush(stderr);
    const int saved = dup(fileno(stderr));
    std::string tmpl = "/tmp/opencode/phXXXXXX";
    std::vector<char> buf(tmpl.begin(), tmpl.end());
    buf.push_back('\0');
    const int fd = mkstemp(buf.data());
    dup2(fd, fileno(stderr));
    fn();
    std::fflush(stderr);
    dup2(saved, fileno(stderr));
    close(saved);
    close(fd);
    std::ifstream in(buf.data());
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    std::remove(buf.data());
    return text;
}

struct RunResult {
    bool ok = false;
    std::string stderr_text;
};

RunResult run_factory(const json& cfg) {
    ensure_registered();
    RunResult r;
    EventQueue eq;
    r.stderr_text = capture_stderr([&] {
        ModuleFactory factory(&eq);
        r.ok = factory.instantiateAll(cfg);
    });
    return r;
}

}  // namespace

TEST_CASE("PORT-HELPER-01: 三重载创建 / 模式无二义 / JSON 可连接",
          "[tlm_unit][port-helper][x25-port-helper]") {
    ensure_registered();
    EventQueue eq;
    HelperProbeUnit u("u", &eq);
    REQUIRE(u.inPort() != nullptr);
    REQUIRE(u.outPort() != nullptr);
    REQUIRE(u.rspPort() != nullptr);
    REQUIRE(u.getPortManager().getUpstreamPort("pkt_in") == u.inPort());
    REQUIRE(u.getPortManager().getDownstreamPort("pkt_out") == u.outPort());
    REQUIRE(u.getPortManager().getDownstreamPort("rsp_out") == u.rspPort());

    REQUIRE(u.inPort()->getName() == "u.pkt_in");
    REQUIRE(u.outPort()->getName() == "u.pkt_out");
    REQUIRE(u.rspPort()->getName() == "u.rsp_out");

    REQUIRE(u.outPort()->mode() == cpptlm::PortDeclMode::Canonical);
    REQUIRE_FALSE(u.outPort()->direction().has_value());
    REQUIRE(u.rspPort()->mode() == cpptlm::PortDeclMode::Legacy);
    REQUIRE(u.rspPort()->direction() == cpptlm::PacketDirection::Response);
    REQUIRE(u.logicEdges().empty());

    auto r = run_factory(json{
        {"modules", json::array({
            json{{"name", "u"}, {"type", "HelperProbeUnit"}},
            json{{"name", "v"}, {"type", "HelperProbeUnit"}},
            json{{"name", "w"}, {"type", "HelperProbeUnit"}},
        })},
        {"connections", json::array({
            json{{"src", "u.pkt_out"}, {"dst", "v.pkt_in"}},
            json{{"src", "u.rsp_out"}, {"dst", "w.pkt_in"}},
        })},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE(r.ok);
}

TEST_CASE("PORT-HELPER-02: 标签校验 / 异常安全无残留 / 纯数字时机",
          "[tlm_unit][port-helper][x25-port-helper]") {
    ensure_registered();
    EventQueue eq;
    BareUnit u("u", &eq);

    REQUIRE_THROWS_AS(u.declarePacketTargetPort(""), TlmUnitBoundaryError);
    REQUIRE_THROWS_AS(u.declarePacketInitiatorPort(""), TlmUnitBoundaryError);
    REQUIRE_THROWS_AS(u.declarePacketInitiatorPort("", cpptlm::PacketDirection::Request),
                      TlmUnitBoundaryError);
    REQUIRE(u.getPortManager().getUpstreamPort("") == nullptr);
    REQUIRE(u.getPortManager().getDownstreamPort("") == nullptr);

    auto in1 = u.declarePacketTargetPort("pkt_in");
    REQUIRE_THROWS_WITH(u.declarePacketTargetPort("pkt_in"),
                        Catch::Matchers::ContainsSubstring(
                            "duplicate mirror upstream port label: pkt_in"));
    REQUIRE(u.getPortManager().getUpstreamPort("pkt_in") == in1.get());

    auto out1 = u.declarePacketInitiatorPort("pkt_out");
    REQUIRE_THROWS_WITH(u.declarePacketInitiatorPort("pkt_out"),
                        Catch::Matchers::ContainsSubstring(
                            "duplicate mirror downstream port label: pkt_out"));
    REQUIRE(u.getPortManager().getDownstreamPort("pkt_out") == out1.get());

    REQUIRE_THROWS_WITH(u.declarePacketTargetPort("bad.label"),
                        Catch::Matchers::ContainsSubstring(
                            "port label must not contain '.': bad.label"));
    REQUIRE_THROWS_WITH(u.declarePacketInitiatorPort("bad.out"),
                        Catch::Matchers::ContainsSubstring(
                            "port label must not contain '.': bad.out"));
    REQUIRE(u.getPortManager().getUpstreamPort("bad.label") == nullptr);
    REQUIRE(u.getPortManager().getDownstreamPort("bad.out") == nullptr);

    auto in2 = u.declarePacketTargetPort("pkt_in2");
    auto out2 = u.declarePacketInitiatorPort("pkt_out2");
    REQUIRE(u.getPortManager().getUpstreamPort("pkt_in2") == in2.get());
    REQUIRE(u.getPortManager().getDownstreamPort("pkt_out2") == out2.get());

    REQUIRE_NOTHROW(NumericDeclUnit("num", &eq));
    auto r = run_factory(json{
        {"modules", json::array({
            json{{"name", "num"}, {"type", "NumericDeclUnit"}},
            json{{"name", "v"}, {"type", "HelperProbeUnit"}},
        })},
        {"connections", json::array({
            json{{"src", "v.pkt_out"}, {"dst", "num.42"}},
        })},
    });
    INFO("stderr: " << r.stderr_text);
    REQUIRE_FALSE(r.ok);
    REQUIRE_THAT(r.stderr_text, Catch::Matchers::ContainsSubstring("纯数字"));
}

TEST_CASE("PORT-HELPER-03: 壳/参考模块迁移后模式与标签不变",
          "[tlm_unit][port-helper][x25-port-helper]") {
    EventQueue eq;
    auto canonical_ports = [](TlmUnit& u, const std::vector<std::string>& labels) {
        for (const auto& label : labels) {
            auto* ini = dynamic_cast<cpptlm::TlmUnitPacketPortInitiator*>(
                u.getPortManager().getDownstreamPort(label));
            INFO("label: " << label);
            REQUIRE(ini != nullptr);
            REQUIRE(ini->mode() == cpptlm::PortDeclMode::Canonical);
            REQUIRE_FALSE(ini->direction().has_value());
        }
    };
    {
        TlmUnitPacketShell shell("sh", &eq);
        REQUIRE(shell.getPortManager().getUpstreamPort("req_in") ==
                shell.externalRequestIn());
        auto* rsp = dynamic_cast<cpptlm::TlmUnitPacketPortInitiator*>(
            shell.getPortManager().getDownstreamPort("rsp_out"));
        REQUIRE(rsp != nullptr);
        REQUIRE(rsp == shell.externalResponseOut());
        REQUIRE(rsp->mode() == cpptlm::PortDeclMode::Legacy);
        REQUIRE(rsp->direction() == cpptlm::PacketDirection::Response);
    }
    {
        tlm_unit_examples::PassThroughUnit u("pt", &eq);
        REQUIRE(dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(
                    u.getPortManager().getUpstreamPort("pkt_in")) != nullptr);
        canonical_ports(u, {"pkt_out"});
        REQUIRE(u.logicEdges().size() == 1);
    }
    {
        tlm_unit_examples::TransformUnit u("tf", &eq);
        canonical_ports(u, {"pkt_out"});
    }
    {
        tlm_unit_examples::MemoryUnit u("mem", &eq);
        REQUIRE(dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(
                    u.getPortManager().getUpstreamPort("pkt_in")) != nullptr);
    }
    {
        tlm_unit_examples::SplitterUnit u("sp", &eq);
        canonical_ports(u, {"pkt_out[0]", "pkt_out[1]"});
    }
    {
        tlm_unit_examples::MergerUnit u("mg", &eq);
        REQUIRE(dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(
                    u.getPortManager().getUpstreamPort("pkt_in[0]")) != nullptr);
        REQUIRE(dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(
                    u.getPortManager().getUpstreamPort("pkt_in[1]")) != nullptr);
        canonical_ports(u, {"pkt_out"});
    }
    {
        tlm_unit_examples::CrossbarUnit u("xb", &eq);
        REQUIRE(dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(
                    u.getPortManager().getUpstreamPort("pkt_in[0]")) != nullptr);
        REQUIRE(dynamic_cast<cpptlm::TlmUnitPacketPortTarget*>(
                    u.getPortManager().getUpstreamPort("pkt_in[1]")) != nullptr);
        canonical_ports(u, {"pkt_out[0]", "pkt_out[1]"});
    }
    {
        tlm_unit_examples::SpontaneousCounterUnit u("sc", &eq);
        canonical_ports(u, {"pkt_out"});
    }
    {
        tlm_unit_examples::WriteThenReadUnit u("wr", &eq);
        canonical_ports(u, {"pkt_out"});
    }
}
```

- [ ] **Step 2: Run test to verify it fails**

```bash
nice -n 10 cmake --build build --target cpptlm_tests -j"$(bash $HOME/.config/opencode/scripts/build-budget.sh)" 2>&1 | tail -20
```

Expected: 编译失败（`declarePacketTargetPort` / `declarePacketInitiatorPort` 未声明）。

- [ ] **Step 3: Implement helpers in `include/core/tlm_unit.hh`**

在 `class TlmUnit` 公共段新增（实现见 `design.md` §3.1）：

```cpp
    // ── ADR-X.25 D25-2：Packet 端口声明 helper（一行创建 + mirror；返回 unique_ptr）──
    // 仅构造期调用（on_assembled() 内调用在装配失败重跑会撞重复标签）。
    // 不自动 registerLogicEdge；标签校验/重复与含点硬错误沿用 PortManager 原文案。
    std::unique_ptr<cpptlm::TlmUnitPacketPortTarget>
    declarePacketTargetPort(const std::string& label) {
        if (label.empty()) {
            throw TlmUnitBoundaryError(unitName(), "Packet 端口标签不得为空");
        }
        auto port = std::make_unique<cpptlm::TlmUnitPacketPortTarget>(
            getName() + "." + label, getEventQueue(), this, unitName());
        getPortManager().mirrorExistingUpstreamPort(label, port.get());
        return port;
    }

    std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator>
    declarePacketInitiatorPort(const std::string& label) {
        if (label.empty()) {
            throw TlmUnitBoundaryError(unitName(), "Packet 端口标签不得为空");
        }
        auto port = std::make_unique<cpptlm::TlmUnitPacketPortInitiator>(
            getName() + "." + label, getEventQueue(), this, unitName(),
            cpptlm::TlmUnitPacketPortInitiator::CanonicalTag{});
        getPortManager().mirrorExistingDownstreamPort(label, port.get());
        return port;
    }

    std::unique_ptr<cpptlm::TlmUnitPacketPortInitiator>
    declarePacketInitiatorPort(const std::string& label, cpptlm::PacketDirection dir) {
        if (label.empty()) {
            throw TlmUnitBoundaryError(unitName(), "Packet 端口标签不得为空");
        }
        auto port = std::make_unique<cpptlm::TlmUnitPacketPortInitiator>(
            getName() + "." + label, getEventQueue(), this, unitName(), dir);
        getPortManager().mirrorExistingDownstreamPort(label, port.get());
        return port;
    }
```

- [ ] **Step 4: Rebuild and run PORT-HELPER tests**

```bash
nice -n 10 cmake --build build --target cpptlm_tests -j"$(bash $HOME/.config/opencode/scripts/build-budget.sh)" 2>&1 | tail -10
./build/bin/cpptlm_tests "[port-helper]" -r compact
```

Expected: PORT-HELPER-01/03 绿（若第 2 步未同时做 Task 2 迁移，PORT-HELPER-03 断言壳/参考模块模式仍时任旧实现也应为绿——旧构造已满足 canonical/legacy；Task 2 迁移后再复跑确认）。

- [ ] **Step 5: Commit**

```bash
git add include/core/tlm_unit.hh test/test_tlm_unit_port_helper.cc
git commit -m "feat(tlm-unit): Packet 端口声明 helper 三重载（返回 unique_ptr；C2）"
```

---

### Task 2: 迁移壳 / 参考模块 / guide 到 helper

**Files:**
- Modify: `src/core/tlm_unit_packet_shell.cc`
- Modify: `examples/tlm_unit_modules/tlm_unit_typical_modules.hh`
- Modify: `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md`
- Modify: `docs/guide/TLM_UNIT_EXAMPLES.md`

- [ ] **Step 1: 迁移壳（`src/core/tlm_unit_packet_shell.cc` 构造函数）**

```cpp
    req_in_ = declarePacketTargetPort("req_in");
    rsp_out_ = declarePacketInitiatorPort("rsp_out", cpptlm::PacketDirection::Response);
```

删除原 4 行（`make_unique<Target>` + `make_unique<Initiator>(..., Response)` + 两行 `mirrorExisting*`）。⚠️ `rsp_out_` 保持 legacy Response（不得改成 1 参 canonical）。

- [ ] **Step 2: 迁移 8 个参考模块（`examples/tlm_unit_modules/tlm_unit_typical_modules.hh`）**

逐模块替换（全部 canonical ⇒ initiator 用 1 参；删除对应 `mirrorExisting*` 行；`CrossbarUnit` 的 `auto& pm` 不再需要）：

- `SinglePortForwardUnit`：`in_ = declarePacketTargetPort("pkt_in"); out_ = declarePacketInitiatorPort("pkt_out");`
- `MemoryUnit`：`in_ = declarePacketTargetPort("pkt_in");`
- `SplitterUnit`：`in_ = declarePacketTargetPort("pkt_in"); out0_ = declarePacketInitiatorPort("pkt_out[0]"); out1_ = declarePacketInitiatorPort("pkt_out[1]");`
- `MergerUnit`：`in0_ = declarePacketTargetPort("pkt_in[0]"); in1_ = declarePacketTargetPort("pkt_in[1]"); out_ = declarePacketInitiatorPort("pkt_out");`
- `CrossbarUnit`：`in0_ = declarePacketTargetPort("pkt_in[0]"); in1_ = declarePacketTargetPort("pkt_in[1]"); out0_ = declarePacketInitiatorPort("pkt_out[0]"); out1_ = declarePacketInitiatorPort("pkt_out[1]");`
- `SpontaneousCounterUnit` / `WriteThenReadUnit`：`out_ = declarePacketInitiatorPort("pkt_out");`

保留 `registerLogicEdge(...)` 调用、成员类型、函数签名不变。

- [ ] **Step 3: 迁移两份 guide**

- `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md`：
  - §0 最小骨架：`in_ = declarePacketTargetPort("pkt_in"); out_ = declarePacketInitiatorPort("pkt_out");`（删除 `make_unique` + `mirrorExisting*` 四行代码）。
  - §1.1 补一句：推荐用 `declarePacket{Target,Initiator}Port` helper（一行创建 + mirror）；仍保留端口表。
  - §1.2 模式表：canonical 行改 `declarePacketInitiatorPort(label)`（或 `TlmUnitPacketPortInitiator(..., CanonicalTag{})`）；legacy 行改 `declarePacketInitiatorPort(label, cpptlm::PacketDirection::Request/Response)`（或对应构造）。
- `docs/guide/TLM_UNIT_EXAMPLES.md` §2 共同写法：第 1 条改「构造里 `in_ = declarePacketTargetPort("pkt_in"); out_ = declarePacketInitiatorPort("pkt_out");` 声明端口（canonical 1 参；legacy 用 2 参）」；第 2 条改为「mirror 已由 helper 完成（直接构造时需 `getPortManager().mirrorExisting*Port`）」。

- [ ] **Step 4: Rebuild and run `[port-helper]` + `[x25-typical]` + `[x25-reset]`**

```bash
nice -n 10 cmake --build build --target cpptlm_tests -j"$(bash $HOME/.config/opencode/scripts/build-budget.sh)" 2>&1 | tail -10
./build/bin/cpptlm_tests "[port-helper],[x25-typical],[x25-reset]" -r compact
```

Expected: PORT-HELPER-03 断言壳 `rsp_out` 仍为 Legacy Response、参考模块全部 Canonical；`[x25-typical]` 14 cases / 219 assertions 全绿；`[x25-reset]` 13 cases / 134 assertions 全绿。

- [ ] **Step 5: Commit**

```bash
git add src/core/tlm_unit_packet_shell.cc examples/tlm_unit_modules/tlm_unit_typical_modules.hh docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md docs/guide/TLM_UNIT_EXAMPLES.md
git commit -m "refactor(tlm-unit): 壳/参考模块/guide 迁移 declarePacket*Port helper（C2）"
```

---

### Task 3: 契约校验 + 全套共享门禁

**Files:**
- Read/Verify: `openspec/changes/cpptlm-tlm-unit-port-helper/specs/tlm-unit-assembly-surface/spec.md`
- Verify: 全量测试 + 横向标签 + ASan/LSan + 冻结面 + 注册表 + 文档闸 + 遗留清扫

- [ ] **Step 1: `openspec validate`**

```bash
openspec validate cpptlm-tlm-unit-port-helper --strict
```

Expected: `Change 'cpptlm-tlm-unit-port-helper' is valid`（rc=0）。

- [ ] **Step 2: `[tlm_unit]` 全量回归**

```bash
./build/bin/cpptlm_tests "[tlm_unit]" -r compact
```

Expected: 既有 263 cases / 2635 assertions 基线全绿 + 新增 3 个 PORT-HELPER 用例（139 左右断言）通过、失败 0。

- [ ] **Step 3: 横向门禁**

```bash
./build/bin/cpptlm_tests "[pcie]" -r compact
./build/bin/cpptlm_tests "[cep]" -r compact
./build/bin/cpptlm_tests "[dgpu_soc_timing]" -r compact
./build/bin/cpptlm_tests "[simmodule],[chstream],[phase6]" -r compact
```

Expected: 全绿（基线 `[pcie]` 453/36777、`[cep]` 666/14414、`[dgpu_soc_timing]` 37/12024、`[simmodule],[chstream],[phase6]` 102/443）。

- [ ] **Step 4: Debug + ASan/LSan**

```bash
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=Debug -DUSE_ASAN=ON
nice -n 10 cmake --build build-asan --target cpptlm_tests -j"$(bash $HOME/.config/opencode/scripts/build-budget.sh)" 2>&1 | tail -10
ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]" -r compact > /tmp/opencode/c2_asan.log 2>&1; echo rc=$?
grep -c "ERROR: AddressSanitizer" /tmp/opencode/c2_asan.log
grep -c "port_manager.hh" /tmp/opencode/c2_asan.log
grep "SUMMARY: AddressSanitizer" /tmp/opencode/c2_asan.log
```

Expected: 全用例通过；`ERROR: AddressSanitizer` 0；`port_manager.hh` 帧 0；LSan `SUMMARY` ≤ 基线 `261066 byte(s) leaked in 1667 allocation(s)`。

- [ ] **Step 5: 冻结面 + 类型注册表 + 文档闸**

```bash
git diff --exit-code <base>..HEAD -- include/abi/cpptlm_emulator.h include/tlm/gpu/pcie_endpoint_tlm.h include/bundles/pcie_bundles_tlm.hh include/tlm/gpu/pcie_display_device.hh
./build/bin/cpptlm_sim --list-types --json | python3 -c "import json,sys; d=json.load(sys.stdin); print('count=', d['count'])"
bash scripts/test/config_type_registration_check.sh
bash scripts/test/docs_index_consistency_check.sh
bash scripts/test/docs_sync_check.sh --strict
bash scripts/test/markdown_link_check.sh
```

Expected: 冻结面零 diff；`count==65`；各闸 rc=0。

- [ ] **Step 6: 遗留清扫**

- 扫描本次 diff 新增行：`TODO|FIXME|XXX|fprintf|printf|std::cerr|std::cout|static FILE|DISABLED|SKIP|TEMP|HACK` 0 命中。
- 确认 guide 中最小骨架无 `make_unique<cpptlm::TlmUnitPacketPort` 残留。
- 确认无未迁移的壳/参考模块 `mirrorExisting[Up/Down]streamPort` 残留（仅测试夹具/文档说明与 `PortManager` 实现保留）。
- 所有 `tasks.md` 任务勾选；无临时日志/调试代码。
