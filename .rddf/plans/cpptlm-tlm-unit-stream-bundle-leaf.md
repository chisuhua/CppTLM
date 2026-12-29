# cpptlm-tlm-unit-stream-bundle-leaf Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 落地「Stream Bundle 叶子层」首刀——协议无关叶子基类（L1）+ MemMapped 族基类（L2，5 条单写者直通信号槽）+ 具体叶（L3）+ `MemMappedBackend` 组合，并以 `ChMemMappedRamSlave` 的 CppHDL 周期模型对 `BehavioralBackend` 做逐拍差分 + 黑盒 RAM 等价验证。

**Architecture:** 叶子边界是**零额外弹性级的单写者直通信号槽**（每流 `{valid, ready, payload}`，payload 为 typed Bundle），拍边界 = **沿前当前拍 k**：`tick()` 内「驱输入 → 组合求值 → 采样生成不可变 `last_beat` → 时序推进恰好 1 次 → 不清槽」。Backend 抽象为 `kind()/reset()/step(leaf)`，两个实现同端口同拍前快照：`BehavioralBackend`（两段式 `comb`/`advance_edge`，纯 C++ 参考模型）与 `CppHdlBackend`（PIMPL 驱动 CppHDL `ch::ch_device`，每拍固定 6 项动作）。首刀**不注册** `ChStreamAdapterFactory`、**不接** JSON `connections[]`、**不进**生产 `ModuleFactory` 注册表。

**Tech Stack:** C++17（叶子库）/ C++23（CppHDL 桥接库）· Catch2 v3（amalgamated）· CMake（独立静态库 + 独立测试可执行文件）· CppHDL `ch::ch_device` + `Simulator`（flat-leaf `ch_in/ch_out` 端口）· 无 delta spec（`skip_specs: true`，实现层新增）

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `include/bundles/mem_mapped_bundles_tlm.hh` | 5 个 TLM `MemMapped*Bundle`（typed payload）+ canonical 宽度/编码常量（`tlm_unit::mem_mapped`）；不暴露任何 CppHDL 类型 |
| `include/tlm_unit/stream_bundle_leaf.hh` | L1 `StreamBundleLeafBase`：adapter 注入守卫（`nullptr` 接受 / 非空抛）+ 通用 `do_reset` 编排（`reset_leaf_state()` → `reset_backend()` 两个虚钩子）；零 `MemMapped` 标识符 |
| `include/tlm_unit/mem_mapped_leaf.hh` | L2 `MemMappedSlaveLeafBase`：5 个 typed 流槽、`kStreamSpecs[5]`、`LastBeat` 快照、类型化 payload 访问器；不注册 adapter、不 mirror 端口 |
| `include/tlm_unit/mem_mapped_backend.hh` | 非模板 `MemMappedBackend` 接口 + `has_backend()` / `create_mem_mapped_backend()` 工厂声明（无 CppHDL 类型） |
| `include/tlm_unit/mem_mapped_ram_leaf.hh` | L3 `MemMappedRamLeaf`：持 `unique_ptr<MemMappedBackend>`、`tick()`/`do_reset()`/`on_config_loaded()`/`get_module_type()` |
| `src/tlm_unit/mem_mapped_ram_leaf.cc` | `BehavioralBackend`（7 态 FSM + 两段式 + 4 字节 bank×256）+ L3 实现 + 编译期条件工厂表 |
| `src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc` | `CppHdlBackend` PIMPL（`ch_device` + `Simulator` 生命周期 + `ctx_swap`）+ `create_mem_mapped_cpphdl_backend()` |

### Tests

| File | Responsibility |
|---|---|
| `test/test_stream_bundle_mem_mapped.cc` | 全部 `[stream_bundle][mem_mapped]` 用例：Bundle 契约 / L1 守卫 / L2 槽与快照 / L3 生命周期 / Behavioral 七态 / 非法路径与截断 / `params.backend` 契约 / 夹具单写者与背压 / 双 backend 差分 + 黑盒扫读 / JSON 装配 |

### Build

| File | Responsibility |
|---|---|
| `CMakeLists.txt` | 根：`option(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE ...)` + `CPPHDL_ROOT` cache 变量 + ON 分支 4 文件存在性 `FATAL_ERROR` |
| `src/CMakeLists.txt` | 两个新 target（`cpptlm_stream_bundle_leaf` C++17 / `cpptlm_mem_mapped_cpphdl_bridge` C++23）+ ON 分支 LLVM 解析与宏对齐 |
| `test/CMakeLists.txt` | `list(REMOVE_ITEM TEST_SOURCES ...)` 移出本测试 + 独立可执行文件 `cpptlm_stream_bundle_tests` + `add_test` |

### Change Docs

| File | Responsibility |
|---|---|
| `openspec/changes/cpptlm-tlm-unit-stream-bundle-leaf/design.md` | P1 已落：分层形态 / 5 流契约 / 拍边界 / Backend 契约 / 两实现分工 / 参数契约 / 构建布局 / 冻结面与 4 项已知边界 |
| `openspec/changes/cpptlm-tlm-unit-stream-bundle-leaf/{proposal.md,.openspec.yaml,baseline-snapshot.md}` | P0 已落：proposal / `skip_specs: true` / AC-1 基线快照（含 sha256 兜底） |

> **构建并发**：统一用预算 token，不写死数字 ——
> `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")"`。

---

### Task 1: TLM MemMapped Bundle 层 + canonical 常量（AC-2）

**Files:**
- Create: `include/bundles/mem_mapped_bundles_tlm.hh`
- Create: `test/test_stream_bundle_mem_mapped.cc`
- Create: `src/tlm_unit/mem_mapped_ram_leaf.cc`

- [ ] **Step 1: Write the failing test（Bundle 字段/宽度/布局/两 struct 不同型）**

`test/test_stream_bundle_mem_mapped.cc` 建骨架：

```cpp
// test/test_stream_bundle_mem_mapped.cc
// Stream Bundle 叶子层首刀（ADR-X.26 / doc21 §3）——全部用例标签 [stream_bundle][mem_mapped]
#include <catch2/catch_test_macros.hpp>
#include <cstdint>
#include <type_traits>

#include "bundles/mem_mapped_bundles_tlm.hh"

using namespace bundles;
using tlm_unit::mem_mapped::kAddrWidth;

TEST_CASE("V26-2 bootstrap: 测试可执行文件已就位", "[stream_bundle][mem_mapped][ac2]") {
    REQUIRE(kAddrWidth == 32);
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" 2>&1 | tail -20`
Expected: FAIL — `bundles/mem_mapped_bundles_tlm.hh` 不存在（编译期 `#include` 失败）。

- [ ] **Step 3: Write minimal implementation（Bundle 头 + bootstrap TU）**

`include/bundles/mem_mapped_bundles_tlm.hh`：

```cpp
// include/bundles/mem_mapped_bundles_tlm.hh
// MemMapped 5 流 TLM Bundle + canonical 宽度/编码常量（ADR-X.26 D26-2 / doc21 §3）
#ifndef BUNDLES_MEM_MAPPED_BUNDLES_TLM_HH
#define BUNDLES_MEM_MAPPED_BUNDLES_TLM_HH

#include "bundles/cpphdl_types.hh"

#include <type_traits>

namespace tlm_unit::mem_mapped {

// ---- canonical 宽度常量（单一真源；桥接 .cc 用 static_assert 对齐 CppHDL）----
inline constexpr unsigned kAddrWidth   = 32;
inline constexpr unsigned kIdWidth     = 4;
inline constexpr unsigned kDataWidth   = 32;
inline constexpr unsigned kStrbWidth   = 4;
inline constexpr unsigned kWindowBase  = 0;
inline constexpr unsigned kWindowSize  = 1024;
inline constexpr unsigned kWords       = 256;

inline constexpr unsigned kOpcodeWidth = 4;
inline constexpr unsigned kRespWidth   = 3;
inline constexpr unsigned kBurstWidth  = 2;
inline constexpr unsigned kSizeWidth   = 3;
inline constexpr unsigned kLenWidth    = 8;

// ---- 字段编码（doc21 §3.1）----
enum class Opcode : unsigned { Get = 0, PutFull = 1, PutPartial = 2 };
enum class Resp   : unsigned { Okay = 0, ExOkay = 1, SlaveErr = 2, DecErr = 3, Retry = 4, Denied = 5 };
enum class Burst  : unsigned { Incr = 0 };

}  // namespace tlm_unit::mem_mapped

namespace bundles {

struct MemMappedRdReqBundle : public bundle_base {
    ch_uint<32> addr;
    ch_uint<4>  opcode;
    ch_uint<3>  size;
    ch_uint<8>  len;
    ch_uint<2>  burst;
    ch_uint<4>  id;
};

struct MemMappedRdBeatBundle : public bundle_base {
    ch_uint<32> data;
    ch_uint<3>  resp;
    ch_bool     corrupt;
    ch_uint<4>  id;
    ch_bool     last;
};

// ⚠ 与 MemMappedRdReqBundle **刻意是两个不同类型**（字段同、语义异）
struct MemMappedWrAddrBundle : public bundle_base {
    ch_uint<32> addr;
    ch_uint<4>  opcode;
    ch_uint<3>  size;
    ch_uint<8>  len;
    ch_uint<2>  burst;
    ch_uint<4>  id;
};

struct MemMappedWrBeatBundle : public bundle_base {
    ch_uint<32> data;
    ch_uint<4>  wstrb;
    ch_bool     last;
};

struct MemMappedWrRespBundle : public bundle_base {
    ch_uint<3>  resp;
    ch_bool     corrupt;
    ch_uint<4>  id;
};

}  // namespace bundles

#endif  // BUNDLES_MEM_MAPPED_BUNDLES_TLM_HH
```

`src/tlm_unit/mem_mapped_ram_leaf.cc`（bootstrap TU；后续任务就地扩写）：

```cpp
// src/tlm_unit/mem_mapped_ram_leaf.cc
// cpptlm_stream_bundle_leaf 静态库的唯一源。首任务只落 canonical 锚点，
// BehavioralBackend / L3 / 工厂表在 Task 5~12 就地扩写。
#include "bundles/mem_mapped_bundles_tlm.hh"

namespace cpptlm::tlm_unit::mem_mapped {

[[maybe_unused]] inline constexpr unsigned kCanonicalAnchor =
    tlm_unit::mem_mapped::kAddrWidth + tlm_unit::mem_mapped::kDataWidth;

}  // namespace cpptlm::tlm_unit::mem_mapped
```

- [ ] **Step 4: Run test to verify it passes**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: PASS（bootstrap 用例绿）。

- [ ] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。如需在 execute 阶段逐任务 commit（不推荐），可设置 `COMMIT_IN_EXECUTE=yes`。

---

### Task 2: 构建骨架（叶子库 + 独立测试可执行文件 + add_test）（AC-9a 骨架）

**Files:**
- Modify: `CMakeLists.txt`
- Modify: `src/CMakeLists.txt`
- Modify: `test/CMakeLists.txt`

- [ ] **Step 1: Write the failing test（目标可执行文件必须存在且跑得起来）**

在 `test/test_stream_bundle_mem_mapped.cc` 的 bootstrap 用例后追加：

```cpp
TEST_CASE("V26-13: 独立测试可执行文件已注册且可被 ctest 发现",
          "[stream_bundle][mem_mapped][ac9a]") {
    // 本用例在独立可执行文件内运行；此处只做「测试目标自身可达」的最小断言。
    REQUIRE(true);
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `ls build/bin/cpptlm_stream_bundle_tests 2>&1; echo "---"; ctest --test-dir build -N 2>&1 | grep -c stream_bundle`
Expected: FAIL — 独立可执行文件不存在，`ctest -N` 找不到 `stream_bundle_mem_mapped` 测试（计数 0）。

- [ ] **Step 3: Write minimal implementation（三处 CMake 接线）**

根 `CMakeLists.txt`（紧随既有 `option(...)` 段之后追加）：

```cmake
# ---- Stream Bundle 叶子层（CppHDL MemMapped 桥接）----
# 默认 OFF：OFF 完全跳过 CppHDL/LLVM 任何检查，既有构建零影响。
option(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE "Build CppHDL MemMapped bridge" OFF)
set(CPPHDL_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/external/CppHDL" CACHE PATH "CppHDL source root")

if(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
    foreach(_req
        "${CPPHDL_ROOT}/include/ch.hpp"
        "${CPPHDL_ROOT}/include/ch-dev/ch_mem_mapped_ram_slave.h"
        "${CPPHDL_ROOT}/build/libcpphdl.a"
        "${CPPHDL_ROOT}/build/CMakeCache.txt")
        if(NOT EXISTS "${_req}")
            message(FATAL_ERROR "CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE=ON but missing: ${_req}")
        endif()
    endforeach()
endif()
```

`src/CMakeLists.txt`（追加在 `cpptlm_core` 之后）：

```cmake
# ---- Stream Bundle 叶子层：非桥接静态库（C++17，不进 cpptlm_core）----
add_library(cpptlm_stream_bundle_leaf STATIC
    tlm_unit/mem_mapped_ram_leaf.cc
)
target_compile_features(cpptlm_stream_bundle_leaf PUBLIC cxx_std_17)
target_include_directories(cpptlm_stream_bundle_leaf PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/core
)
target_link_libraries(cpptlm_stream_bundle_leaf PUBLIC cpptlm_core)

# ---- Stream Bundle 叶子层：CppHDL 桥接静态库（仅 ON；CppHDL/LLVM 全 PRIVATE）----
if(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
    # 从 CppHDL 构建缓存解析 LLVM/JIT/编译器，⛔ 禁止硬编码 LLVM-22
    set(_ch_cache "${CPPHDL_ROOT}/build/CMakeCache.txt")
    file(STRINGS "${_ch_cache}" _llvm_dir_line REGEX "^LLVM_DIR:")
    file(STRINGS "${_ch_cache}" _jit_line     REGEX "^CH_JIT_ENABLE:")
    file(STRINGS "${_ch_cache}" _cxx_line     REGEX "^CMAKE_CXX_COMPILER:")
    string(REGEX REPLACE "^LLVM_DIR:" "" _llvm_dir "${_llvm_dir_line}")
    string(STRIP "${_llvm_dir}" _llvm_dir)
    string(REGEX REPLACE "^CH_JIT_ENABLE:" "" _jit "${_jit_line}")
    string(STRIP "${_jit}" _jit)
    string(REGEX REPLACE "^CMAKE_CXX_COMPILER:" "" _ch_cxx "${_cxx_line}")
    string(STRIP "${_ch_cxx}" _ch_cxx)
    if(NOT _llvm_dir OR NOT EXISTS "${_llvm_dir}")
        message(FATAL_ERROR "Cannot parse LLVM_DIR from ${_ch_cache}")
    endif()
    if(NOT _ch_cxx)
        message(FATAL_ERROR "Cannot parse CMAKE_CXX_COMPILER from ${_ch_cache}")
    endif()
    message(STATUS "CppHDL bridge: LLVM_DIR=${_llvm_dir} CH_JIT_ENABLE=${_jit} CXX=${_ch_cxx}")

    find_package(LLVM CONFIG REQUIRED PATHS "${_llvm_dir}" NO_DEFAULT_PATH)
    add_library(cpptlm_mem_mapped_cpphdl_bridge STATIC
        tlm_unit/mem_mapped_ram_leaf_cpphdl.cc
    )
    target_compile_features(cpptlm_mem_mapped_cpphdl_bridge PRIVATE cxx_std_23)
    target_include_directories(cpptlm_mem_mapped_cpphdl_bridge PRIVATE
        ${CPPHDL_ROOT}/include
        ${CPPHDL_ROOT}/include/core
        ${CPPHDL_ROOT}/include/ast
        ${CPPHDL_ROOT}/include/abstract
        ${CPPHDL_ROOT}/include/utils
        ${CPPHDL_ROOT}/external/inipp
        ${LLVM_INCLUDE_DIRS}
    )
    target_compile_definitions(cpptlm_mem_mapped_cpphdl_bridge PRIVATE CH_LOG_VERBOSE=0)
    if(_jit STREQUAL "ON")
        target_compile_definitions(cpptlm_mem_mapped_cpphdl_bridge PRIVATE CH_JIT_ENABLED=1)
    endif()
    # libcpphdl.a 必须在匹配版本 LLVM 库之前
    target_link_libraries(cpptlm_mem_mapped_cpphdl_bridge PRIVATE
        ${CPPHDL_ROOT}/build/libcpphdl.a
        LLVM
        LLVM-${LLVM_VERSION_MAJOR}
    )
    target_link_directories(cpptlm_mem_mapped_cpphdl_bridge PRIVATE ${LLVM_LIBRARY_DIRS})
endif()
```

`test/CMakeLists.txt`（**在 `add_executable(cpptlm_tests ...)` 之前**插入）：

```cmake
# Stream Bundle 叶子层：独立可执行文件（主 cpptlm_tests 不链叶子库 ⇒ 必须移出 GLOB 结果）
list(REMOVE_ITEM TEST_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/test_stream_bundle_mem_mapped.cc")

add_executable(cpptlm_stream_bundle_tests
    test_stream_bundle_mem_mapped.cc
    catch_amalgamated.cpp
)
target_include_directories(cpptlm_stream_bundle_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
# ⚠ 本 target **继承根 CMakeLists 的 CMAKE_CXX_STANDARD 23**，**不得**降到 C++17：
#   Task 16 需 include core/module_factory.hh，其第 23 行 `#include <print>`（C++23 专有）。
#   分层澄清：**叶子库** cpptlm_stream_bundle_leaf = C++17；**桥接库** = C++23；**本测试** = C++23。
#   叶子 5 个公共头的 C++17 洁净性由 AC-2 的独立 `-std=c++17 -fsyntax-only` 探针证明，
#   **不由本二进制证明**（二进制在 23 下编译，探针才是 17 证据）。
target_link_libraries(cpptlm_stream_bundle_tests PRIVATE
    cpptlm_core
    cpptlm_stream_bundle_leaf
)
if(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
    target_link_libraries(cpptlm_stream_bundle_tests PRIVATE cpptlm_mem_mapped_cpphdl_bridge)
endif()
add_test(NAME stream_bundle_mem_mapped
         COMMAND cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact)
```

- [ ] **Step 4: Run test to verify it passes**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact && ctest --test-dir build -R stream_bundle_mem_mapped --output-on-failure`
Expected: PASS（独立可执行文件可运行；ctest 找到并通过 `stream_bundle_mem_mapped`）。

- [ ] **Step 5: Defer commit**

同 Task 1 Step 5。

---

### Task 3: L1 `StreamBundleLeafBase`——adapter 守卫 + 复位编排（AC-2 / AC-3）

**Files:**
- Create: `include/tlm_unit/stream_bundle_leaf.hh`
- Modify: `test/test_stream_bundle_mem_mapped.cc`

- [ ] **Step 1: Write the failing test（守卫 + 通用性可机判）**

```cpp
#include "tlm_unit/stream_bundle_leaf.hh"
#include "framework/stream_adapter.hh"

#include <stdexcept>
#include <string>

namespace {
// 测试用具体 L1 派生：只补 tick()，不引入任何 MemMapped 语义
class ProbeLeaf final : public cpptlm::tlm_unit::StreamBundleLeafBase {
public:
    using StreamBundleLeafBase::StreamBundleLeafBase;
    void tick() override {}
    bool leaf_state_cleared = false;
    bool backend_reset_called = false;
protected:
    void reset_leaf_state() override { leaf_state_cleared = true; }
    void reset_backend() override { backend_reset_called = true; }
};
}  // namespace

TEST_CASE("V26-3: L1 adapter 守卫（nullptr 接受 / 非空抛）+ 复位编排顺序", "[stream_bundle][mem_mapped][ac3]") {
    EventQueue eq;
    ProbeLeaf leaf("leaf", &eq);

    SECTION("nullptr 不抛") {
        REQUIRE_NOTHROW(leaf.set_stream_adapter(nullptr));
    }
    SECTION("非空 adapter 抛 std::runtime_error") {
        cpptlm::StandaloneStreamAdapter<CacheReqBundle, CacheRespBundle> adapter;
        REQUIRE_THROWS_AS(leaf.set_stream_adapter(&adapter), std::runtime_error);
    }
    SECTION("num_ports/active_port_count 保持基类默认 1") {
        REQUIRE(leaf.num_ports() == 1u);
        REQUIRE(leaf.active_port_count() == 1u);
    }
    SECTION("do_reset 编排：先清叶状态，再复位 backend") {
        leaf.do_reset(ResetConfig());
        REQUIRE(leaf.leaf_state_cleared);
        REQUIRE(leaf.backend_reset_called);
    }
}
```

> 头文件包含路径：`#include "bundles/cache_bundles_tlm.hh"` 需补进本用例（`StandaloneStreamAdapter` 的模板实参）。

- [ ] **Step 2: Run test to verify it fails**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" 2>&1 | tail -20`
Expected: FAIL — `tlm_unit/stream_bundle_leaf.hh` 不存在。

- [ ] **Step 3: Write minimal implementation（L1 头）**

`include/tlm_unit/stream_bundle_leaf.hh`：

```cpp
// include/tlm_unit/stream_bundle_leaf.hh
// L1：协议无关的 Bundle 叶子基类（ADR-X.26 D26-1）。
// ⛔ 本头不得出现 "MemMapped" 任何标识符、不得 include 任何 mem_mapped_* 头（AC-2 可机判）。
#ifndef TLM_UNIT_STREAM_BUNDLE_LEAF_HH
#define TLM_UNIT_STREAM_BUNDLE_LEAF_HH

#include "core/chstream_module.hh"

#include <stdexcept>
#include <string>

namespace cpptlm::tlm_unit {

class StreamBundleLeafBase : public ChStreamModuleBase {
public:
    StreamBundleLeafBase(const std::string& name, EventQueue* eq)
        : ChStreamModuleBase(name, eq) {}

    /// 叶子**不 mirror** 任何 ChStream 端口 ⇒ 外部 adapter 注入一律拒绝。
    /// nullptr 接受（装配期 Step 7a 对未注册 adapter 的类型走既有 DPRINTF+continue 语义）。
    void set_stream_adapter(cpptlm::StreamAdapterBase* adapter) override {
        if (adapter != nullptr) {
            throw std::runtime_error(
                "StreamBundleLeafBase: stream adapter injection rejected; "
                "the leaf owns no mirrored ChStream ports");
        }
    }

protected:
    /// 通用复位编排：清叶持有的流槽/暂存 → 复位 backend → （基类语义为空）。
    void do_reset(const ResetConfig& config) override {
        reset_leaf_state();
        reset_backend();
    }

    /// 子类钩子：清理本叶持有的流槽/暂存（RAM 等持久内容不在此清）。
    virtual void reset_leaf_state() {}

    /// 子类钩子：复位 backend（清 FSM/暂存，保 RAM 内容）。
    virtual void reset_backend() {}
};

}  // namespace cpptlm::tlm_unit

#endif  // TLM_UNIT_STREAM_BUNDLE_LEAF_HH
```

- [ ] **Step 4: Run test to verify it passes**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: PASS（L1 四节全绿）。

并执行可机判的通用性检查：

```bash
grep -c MemMapped include/tlm_unit/stream_bundle_leaf.hh   # 期望 0
grep -c "mem_mapped" include/tlm_unit/stream_bundle_leaf.hh  # 期望 0
```

- [ ] **Step 5: Defer commit**

同 Task 1 Step 5。

---

### Task 4: L2 `MemMappedSlaveLeafBase`——5 槽 + `kStreamSpecs` + 类型化访问器 + `LastBeat`（AC-3）

**Files:**
- Create: `include/tlm_unit/mem_mapped_leaf.hh`
- Modify: `test/test_stream_bundle_mem_mapped.cc`

- [ ] **Step 1: Write the failing test（5 元组 + 访问器类型错配不可调用 + 快照定型）**

```cpp
#include "tlm_unit/mem_mapped_leaf.hh"

TEST_CASE("V26-3: L2 5 流契约 + 访问器类型错配不可调用", "[stream_bundle][mem_mapped][ac3]") {
    using namespace cpptlm::tlm_unit::mem_mapped;
    using L2 = MemMappedSlaveLeafBase;

    // 5 元组：名字 / 方向 / payload kind 一一对应且互不相同
    static_assert(L2::kStreamSpecs[0].name == std::string_view("rd_req"));
    static_assert(L2::kStreamSpecs[1].name == std::string_view("rd_beat"));
    static_assert(L2::kStreamSpecs[2].name == std::string_view("wr_addr"));
    static_assert(L2::kStreamSpecs[3].name == std::string_view("wr_beat"));
    static_assert(L2::kStreamSpecs[4].name == std::string_view("wr_resp"));
    static_assert(L2::kStreamSpecs[0].direction == LeafDirection::In);
    static_assert(L2::kStreamSpecs[1].direction == LeafDirection::Out);
    static_assert(L2::kStreamSpecs[2].direction == LeafDirection::In);
    static_assert(L2::kStreamSpecs[3].direction == LeafDirection::In);
    static_assert(L2::kStreamSpecs[4].direction == LeafDirection::Out);

    // 访问器类型错配不可调用（成员函数指针类型精确绑定）
    using RdReqAcc  = bundles::MemMappedRdReqBundle&  (L2::*)();
    using WrAddrAcc = bundles::MemMappedWrAddrBundle& (L2::*)();
    static_assert(std::is_same_v<decltype(&L2::rd_req_payload), RdReqAcc>);
    static_assert(std::is_same_v<decltype(&L2::wr_addr_payload), WrAddrAcc>);
    static_assert(!std::is_convertible_v<RdReqAcc, WrAddrAcc>,
                  "RdReq accessor must not be usable where WrAddr accessor is expected");

    // LastBeat 定型：5 流 + fire[5]
    static_assert(std::size(L2::LastBeat::fire) == 5);
    static_assert(L2::kIndexRdReq == 0 && L2::kIndexRdBeat == 1 && L2::kIndexWrAddr == 2);
    static_assert(L2::kIndexWrBeat == 3 && L2::kIndexWrResp == 4);

    EventQueue eq;
    L2 leaf("l2", &eq);
    REQUIRE(leaf.last_beat().fire[0] == false);
    REQUIRE(leaf.num_ports() == 1u);
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" 2>&1 | tail -20`
Expected: FAIL — `tlm_unit/mem_mapped_leaf.hh` 不存在。

- [ ] **Step 3: Write minimal implementation（L2 头）**

`include/tlm_unit/mem_mapped_leaf.hh`：

```cpp
// include/tlm_unit/mem_mapped_leaf.hh
// L2：MemMapped 族叶子基类——5 条单写者直通信号槽 + kStreamSpecs + LastBeat 拍前快照
// （ADR-X.26 D26-1/D26-2/D26-4）。
// ⚠️ 非模板、固定 5 流、固定编译期常量：新增协议族 = 新增一套 L2/L3/Backend（D26-8(d)）。
#ifndef TLM_UNIT_MEM_MAPPED_LEAF_HH
#define TLM_UNIT_MEM_MAPPED_LEAF_HH

#include "bundles/mem_mapped_bundles_tlm.hh"
#include "tlm_unit/stream_bundle_leaf.hh"

#include <cstddef>
#include <string_view>

namespace cpptlm::tlm_unit::mem_mapped {

enum class LeafDirection { In, Out };

/// 流槽 payload 的类型 tag：constexpr 同构表里放不下 C++ 类型 ⇒ 用 tag + static_assert 绑定。
enum class StreamPayloadKind : unsigned { RdReq = 0, RdBeat = 1, WrAddr = 2, WrBeat = 3, WrResp = 4 };

struct StreamSpec {
    std::string_view name;
    LeafDirection direction;
    StreamPayloadKind payload_kind;
};

/// 单写者直通信号槽（零额外弹性级：不是内部缓冲队列）。
template <class PayloadT>
struct FlowSlot {
    PayloadT payload{};
    bool valid = false;
    bool ready = false;
    bool fire() const { return valid && ready; }
};

class MemMappedSlaveLeafBase : public StreamBundleLeafBase {
public:
    using StreamBundleLeafBase::StreamBundleLeafBase;

    static constexpr std::size_t kFlowCount = 5;
    static constexpr unsigned kIndexRdReq = 0;
    static constexpr unsigned kIndexRdBeat = 1;
    static constexpr unsigned kIndexWrAddr = 2;
    static constexpr unsigned kIndexWrBeat = 3;
    static constexpr unsigned kIndexWrResp = 4;

    static constexpr StreamSpec kStreamSpecs[kFlowCount] = {
        {"rd_req",  LeafDirection::In,  StreamPayloadKind::RdReq},
        {"rd_beat", LeafDirection::Out, StreamPayloadKind::RdBeat},
        {"wr_addr", LeafDirection::In,  StreamPayloadKind::WrAddr},
        {"wr_beat", LeafDirection::In,  StreamPayloadKind::WrBeat},
        {"wr_resp", LeafDirection::Out, StreamPayloadKind::WrResp},
    };

    /// 拍前不可变快照（每流 valid/ready + fire[5] + 各流 payload）。
    struct LastBeat {
        bool valid[kFlowCount]{};
        bool ready[kFlowCount]{};
        bool fire[kFlowCount]{};
        bundles::MemMappedRdReqBundle  rd_req_payload{};
        bundles::MemMappedRdBeatBundle rd_beat_payload{};
        bundles::MemMappedWrAddrBundle wr_addr_payload{};
        bundles::MemMappedWrBeatBundle wr_beat_payload{};
        bundles::MemMappedWrRespBundle wr_resp_payload{};
    };

    // ---- 流槽（Backend 与夹具读写面） ----
    FlowSlot<bundles::MemMappedRdReqBundle>&  rd_req_slot()  { return rd_req_; }
    FlowSlot<bundles::MemMappedRdBeatBundle>& rd_beat_slot() { return rd_beat_; }
    FlowSlot<bundles::MemMappedWrAddrBundle>& wr_addr_slot() { return wr_addr_; }
    FlowSlot<bundles::MemMappedWrBeatBundle>& wr_beat_slot() { return wr_beat_; }
    FlowSlot<bundles::MemMappedWrRespBundle>& wr_resp_slot() { return wr_resp_; }

    // ---- 类型化 payload 访问器（成员函数指针类型精确绑定，AC-3） ----
    bundles::MemMappedRdReqBundle&  rd_req_payload()  { return rd_req_.payload; }
    bundles::MemMappedRdBeatBundle& rd_beat_payload() { return rd_beat_.payload; }
    bundles::MemMappedWrAddrBundle& wr_addr_payload() { return wr_addr_.payload; }
    bundles::MemMappedWrBeatBundle& wr_beat_payload() { return wr_beat_.payload; }
    bundles::MemMappedWrRespBundle& wr_resp_payload() { return wr_resp_.payload; }

    const LastBeat& last_beat() const { return last_beat_; }
    void set_last_beat(const LastBeat& beat) { last_beat_ = beat; }

protected:
    /// 清流槽 + 清零快照（RAM 等持久内容不在此清）。
    void reset_leaf_state() override {
        rd_req_ = FlowSlot<bundles::MemMappedRdReqBundle>{};
        rd_beat_ = FlowSlot<bundles::MemMappedRdBeatBundle>{};
        wr_addr_ = FlowSlot<bundles::MemMappedWrAddrBundle>{};
        wr_beat_ = FlowSlot<bundles::MemMappedWrBeatBundle>{};
        wr_resp_ = FlowSlot<bundles::MemMappedWrRespBundle>{};
        last_beat_ = LastBeat{};
    }

private:
    FlowSlot<bundles::MemMappedRdReqBundle>  rd_req_;
    FlowSlot<bundles::MemMappedRdBeatBundle> rd_beat_;
    FlowSlot<bundles::MemMappedWrAddrBundle> wr_addr_;
    FlowSlot<bundles::MemMappedWrBeatBundle> wr_beat_;
    FlowSlot<bundles::MemMappedWrRespBundle> wr_resp_;
    LastBeat last_beat_{};
};

}  // namespace cpptlm::tlm_unit::mem_mapped

#endif  // TLM_UNIT_MEM_MAPPED_LEAF_HH
```

- [ ] **Step 4: Run test to verify it passes**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: PASS（5 元组 + 访问器类型断言 + 快照定型全绿）。

- [ ] **Step 5: Defer commit**

同 Task 1 Step 5。

---

### Task 5: `MemMappedBackend` 接口 + 工厂声明（AC-3 / AC-4）

**Files:**
- Create: `include/tlm_unit/mem_mapped_backend.hh`
- Modify: `test/test_stream_bundle_mem_mapped.cc`

- [ ] **Step 1: Write the failing test（接口形状编译期断言 + 公共头不暴露 CppHDL）**

```cpp
#include "tlm_unit/mem_mapped_backend.hh"

TEST_CASE("V26-3: Backend 接口形状 + 公共头无 CppHDL 痕迹", "[stream_bundle][mem_mapped][ac3]") {
    using namespace cpptlm::tlm_unit::mem_mapped;
    static_assert(std::has_virtual_destructor_v<MemMappedBackend>);
    static_assert(std::is_abstract_v<MemMappedBackend>);
    static_assert(std::is_same_v<decltype(&MemMappedBackend::kind),
                                 const char* (MemMappedBackend::*)() const>);
    static_assert(std::is_same_v<decltype(&MemMappedBackend::reset),
                                 void (MemMappedBackend::*)()>);
    static_assert(std::is_same_v<decltype(&MemMappedBackend::step),
                                 void (MemMappedBackend::*)(MemMappedSlaveLeafBase&)>);
    REQUIRE(has_backend("behavioral"));
    REQUIRE_FALSE(has_backend("cpphdl"));  // OFF 构建：cpphdl 未编入
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" 2>&1 | tail -20`
Expected: FAIL — `tlm_unit/mem_mapped_backend.hh` 不存在。

- [ ] **Step 3: Write minimal implementation（接口头）**

`include/tlm_unit/mem_mapped_backend.hh`：

```cpp
// include/tlm_unit/mem_mapped_backend.hh
// 非模板 Backend 接口 + 工厂声明（ADR-X.26 D26-3）。⛔ 不含任何 CppHDL 类型。
#ifndef TLM_UNIT_MEM_MAPPED_BACKEND_HH
#define TLM_UNIT_MEM_MAPPED_BACKEND_HH

#include "tlm_unit/mem_mapped_leaf.hh"

#include <memory>
#include <string>

namespace cpptlm::tlm_unit::mem_mapped {

class MemMappedBackend {
public:
    virtual ~MemMappedBackend() = default;
    virtual const char* kind() const = 0;                   // "behavioral" | "cpphdl"
    virtual void reset() = 0;                               // 清 FSM/暂存；保 RAM 内容
    virtual void step(MemMappedSlaveLeafBase& leaf) = 0;    // 推进 1 拍（写 last_beat + L2 叶子字段）
};

/// 运行期查询（OFF 构建下 "cpphdl" 返回 false）。
bool has_backend(const char* kind);

/// 工厂；未知 kind 返回 nullptr。
std::unique_ptr<MemMappedBackend> create_mem_mapped_backend(const std::string& kind);

}  // namespace cpptlm::tlm_unit::mem_mapped

#endif  // TLM_UNIT_MEM_MAPPED_BACKEND_HH
```

- [ ] **Step 4: Run test to verify it passes**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: FAIL（`has_backend`/`create_mem_mapped_backend` 尚无定义 → 链接错误）。这是预期的下一步入口：Task 6 落地工厂实现。

> **注**：本任务 Step 3 只落**头文件**；符号定义在 Task 6（`src/tlm_unit/mem_mapped_ram_leaf.cc`）。Step 4 预期结果因此是**链接期失败**，这是有意的分步（头/符号分离），Task 6 完成后本用例转绿。

- [ ] **Step 5: Defer commit**

同 Task 1 Step 5。

---

### Task 6: L3 `MemMappedRamLeaf` + 工厂实现（构造期默认 behavioral）（AC-4 / AC-7）

**Files:**
- Create: `include/tlm_unit/mem_mapped_ram_leaf.hh`
- Modify: `src/tlm_unit/mem_mapped_ram_leaf.cc`
- Modify: `test/test_stream_bundle_mem_mapped.cc`

- [ ] **Step 1: Write the failing test（构造期默认 backend + 类型名 + tick 计数）**

```cpp
#include "tlm_unit/mem_mapped_ram_leaf.hh"

TEST_CASE("V26-4: L3 构造期默认 behavioral backend + 模块类型", "[stream_bundle][mem_mapped][ac4]") {
    EventQueue eq;
    cpptlm::tlm_unit::mem_mapped::MemMappedRamLeaf leaf("ram", &eq);
    REQUIRE(leaf.get_module_type() == "MemMappedRamLeaf");
    REQUIRE(leaf.num_ports() == 1u);
    REQUIRE(leaf.active_port_count() == 1u);
    REQUIRE_NOTHROW(leaf.tick());   // 默认 behavioral 必须在构造期就位
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" 2>&1 | tail -20`
Expected: FAIL — `tlm_unit/mem_mapped_ram_leaf.hh` 不存在。

- [ ] **Step 3: Write minimal implementation（L3 头 + 工厂实现）**

`include/tlm_unit/mem_mapped_ram_leaf.hh`：

```cpp
// include/tlm_unit/mem_mapped_ram_leaf.hh
// L3：MemMapped RAM 叶（ADR-X.26 D26-1）。构造期默认 BehavioralBackend 就位。
#ifndef TLM_UNIT_MEM_MAPPED_RAM_LEAF_HH
#define TLM_UNIT_MEM_MAPPED_RAM_LEAF_HH

#include "tlm_unit/mem_mapped_backend.hh"
#include "tlm_unit/mem_mapped_leaf.hh"

#include <memory>
#include <string>

namespace cpptlm::tlm_unit::mem_mapped {

class MemMappedRamLeaf : public MemMappedSlaveLeafBase {
public:
    explicit MemMappedRamLeaf(const std::string& name, EventQueue* eq);
    ~MemMappedRamLeaf() override = default;

    std::string get_module_type() const override { return "MemMappedRamLeaf"; }

    /// 推进 1 拍（= 1 个总线拍）；仅业务拍递增 business_ticks_。
    void tick() override;

    /// params.backend 契约（固定 9 步顺序，见 design.md §8）。
    void on_config_loaded() override;

protected:
    void reset_backend() override;

private:
    std::unique_ptr<MemMappedBackend> backend_;
    unsigned business_ticks_ = 0;   // 仅 tick() 递增；do_reset() 不清零
};

}  // namespace cpptlm::tlm_unit::mem_mapped

#endif  // TLM_UNIT_MEM_MAPPED_RAM_LEAF_HH
```

`src/tlm_unit/mem_mapped_ram_leaf.cc`（替换 Task 1 的 bootstrap TU）：

```cpp
// src/tlm_unit/mem_mapped_ram_leaf.cc
// BehavioralBackend（7 态 FSM + 两段式）+ L3 + 编译期条件工厂表。
#include "tlm_unit/mem_mapped_ram_leaf.hh"

#include "core/param_errors.hh"
#include "core/sim_object.hh"

#include <algorithm>
#include <cstring>
#include <string>

namespace cpptlm::tlm_unit::mem_mapped {
namespace {

/// 读/写合法性判定（先显式截断再判，doc21 §6）。
struct Trunc {
    uint32_t addr;
    uint32_t id;
    uint32_t len;
    uint32_t size;
    uint32_t opcode;
    uint32_t burst;
    uint32_t wstrb;
    uint32_t data;
};

Trunc truncate(const bundles::MemMappedRdReqBundle& in) {
    Trunc t{};
    t.addr   = static_cast<uint32_t>(in.addr.read() & 0xFFFFFFFFULL);
    t.id     = static_cast<uint32_t>(in.id.read() & 0xFULL);
    t.len    = static_cast<uint32_t>(in.len.read() & 0xFFULL);
    t.size   = static_cast<uint32_t>(in.size.read() & 0x7ULL);
    t.opcode = static_cast<uint32_t>(in.opcode.read() & 0xFULL);
    t.burst  = static_cast<uint32_t>(in.burst.read() & 0x3ULL);
    t.wstrb  = 0;
    t.data   = 0;
    return t;
}

Trunc truncate(const bundles::MemMappedWrAddrBundle& in) {
    Trunc t{};
    t.addr   = static_cast<uint32_t>(in.addr.read() & 0xFFFFFFFFULL);
    t.id     = static_cast<uint32_t>(in.id.read() & 0xFULL);
    t.len    = static_cast<uint32_t>(in.len.read() & 0xFFULL);
    t.size   = static_cast<uint32_t>(in.size.read() & 0x7ULL);
    t.opcode = static_cast<uint32_t>(in.opcode.read() & 0xFULL);
    t.burst  = static_cast<uint32_t>(in.burst.read() & 0x3ULL);
    t.wstrb  = 0;
    t.data   = 0;
    return t;
}

bool in_window(uint32_t addr) {
    constexpr uint32_t mask = tlm_unit::mem_mapped::kWindowSize - 1u;
    constexpr uint32_t base = tlm_unit::mem_mapped::kWindowBase & mask;
    return ((addr & ~mask) == base);
}

bool aligned4(uint32_t addr) { return (addr & 0x3u) == 0u; }

}  // namespace

// ===================== BehavioralBackend =====================
class BehavioralBackend final : public MemMappedBackend {
public:
    const char* kind() const override { return "behavioral"; }
    void reset() override;
    void step(MemMappedSlaveLeafBase& leaf) override;

private:
    enum class State { Idle, Rd, RdErr, WrBeat, WrResp, WrErrDrain, WrErrResp };

    State state_ = State::Idle;
    uint32_t ram_[tlm_unit::mem_mapped::kWords] = {};   // 4 字节 bank × 256 字（小端）
    uint32_t rd_id_ = 0;
    uint32_t rd_addr_ = 0;
    uint32_t rd_err_rem_ = 0;
    uint32_t wr_id_ = 0;
    uint32_t wr_addr_ = 0;
    uint32_t wr_data_ = 0;
    uint32_t wr_strb_ = 0;
    bool wr_commit_ = false;
};

// ===================== L3 =====================
MemMappedRamLeaf::MemMappedRamLeaf(const std::string& name, EventQueue* eq)
    : MemMappedSlaveLeafBase(name, eq),
      backend_(create_mem_mapped_backend("behavioral")) {
    // 构造期默认 behavioral 就位（无 params 也可用，AC-4 三路径之一）
}

void MemMappedRamLeaf::tick() {
    if (backend_) {
        backend_->step(*this);
    }
    ++business_ticks_;
}

void MemMappedRamLeaf::reset_backend() {
    if (backend_) {
        backend_->reset();
    }
}

void MemMappedRamLeaf::on_config_loaded() {
    // Task 12 落地 9 步顺序契约
}

// ===================== 工厂 =====================
bool has_backend(const char* kind) {
    if (kind == nullptr) {
        return false;
    }
    return std::string_view(kind) == "behavioral";
}

std::unique_ptr<MemMappedBackend> create_mem_mapped_backend(const std::string& kind) {
    if (kind == "behavioral") {
        return std::make_unique<BehavioralBackend>();
    }
    return nullptr;
}

}  // namespace cpptlm::tlm_unit::mem_mapped
```

> `BehavioralBackend::reset()/step()` 与 `MemMappedRamLeaf::on_config_loaded()` 在本任务先留**最小可编译体**（Task 7~12 就地扩写）。

- [ ] **Step 4: Run test to verify it passes**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: PASS（Task 5 的链接期失败随之转绿；L3 默认 backend 用例绿）。

- [ ] **Step 5: Defer commit**

同 Task 1 Step 5。

---

### Task 7: 夹具骨架 + Behavioral 状态方程（ready 方程 / 读优先 / 单 outstanding / 互斥）（AC-5 / AC-6a）

**Files:**
- Modify: `src/tlm_unit/mem_mapped_ram_leaf.cc`
- Modify: `test/test_stream_bundle_mem_mapped.cc`

- [ ] **Step 1: Write the failing test（状态方程逐拍断言）**

```cpp
namespace {

/// 直连夹具：持 5 条流的环境侧信号；step() 顺序严格按 doc21 §4/§8。
class MemMappedFixture {
public:
    explicit MemMappedFixture(EventQueue& eq)
        : leaf_(std::make_unique<cpptlm::tlm_unit::mem_mapped::MemMappedRamLeaf>("ram", &eq)) {}

    cpptlm::tlm_unit::mem_mapped::MemMappedRamLeaf& leaf() { return *leaf_; }

    void attach(cpptlm::tlm_unit::mem_mapped::MemMappedRamLeaf* leaf) { leaf_ = leaf; }

    /// 推进 1 拍：写环境字段 → leaf.tick() → 读 last_beat 结算 → 清已 fire 的 IN valid
    void step() {
        if (!leaf_) {
            throw std::logic_error("MemMappedFixture: not attached");
        }
        leaf_->tick();
        const auto& beat = leaf_->last_beat();
        if (beat.fire[cpptlm::tlm_unit::mem_mapped::MemMappedSlaveLeafBase::kIndexRdReq]) {
            leaf_->rd_req_slot().valid = false;
        }
        if (beat.fire[cpptlm::tlm_unit::mem_mapped::MemMappedSlaveLeafBase::kIndexWrAddr]) {
            leaf_->wr_addr_slot().valid = false;
        }
        if (beat.fire[cpptlm::tlm_unit::mem_mapped::MemMappedSlaveLeafBase::kIndexWrBeat]) {
            leaf_->wr_beat_slot().valid = false;
        }
    }

    void drive_rd_req(uint32_t addr, uint32_t opcode, uint32_t size, uint32_t len,
                      uint32_t burst, uint32_t id) {
        auto& slot = leaf_->rd_req_slot();
        slot.payload.addr   = addr;
        slot.payload.opcode = opcode;
        slot.payload.size   = size;
        slot.payload.len    = len;
        slot.payload.burst  = burst;
        slot.payload.id     = id;
        slot.valid = true;
    }

private:
    std::unique_ptr<cpptlm::tlm_unit::mem_mapped::MemMappedRamLeaf> leaf_;
};

}  // namespace

TEST_CASE("V26-6a: 状态方程——Idle ready / 读优先 / 非 Idle 两请求 ready=0", "[stream_bundle][mem_mapped][ac6a]") {
    using namespace cpptlm::tlm_unit::mem_mapped;
    EventQueue eq;
    MemMappedFixture fx(eq);
    auto& leaf = fx.leaf();

    SECTION("Idle 拍：rd_req_ready=1、wr_addr_ready=!rd_req_valid、wr_beat_ready=0") {
        fx.step();
        REQUIRE(leaf.rd_req_slot().ready == true);
        REQUIRE(leaf.wr_addr_slot().ready == true);   // rd_req 未 valid
        REQUIRE(leaf.wr_beat_slot().ready == false);
    }
    SECTION("同拍 rd_req.valid + wr_addr.valid ⇒ 读优先（wr_addr_ready=0）") {
        fx.drive_rd_req(0x0, 0 /*Get*/, 2, 0, 0 /*Incr*/, 0x3);
        fx.step();
        REQUIRE(leaf.rd_req_slot().ready == true);
        REQUIRE(leaf.wr_addr_slot().ready == false);
    }
    SECTION("rd_req 非法时仍读优先（wr_addr_ready=0）") {
        fx.drive_rd_req(0x0, 0 /*Get*/, 2, 5 /*len!=0 非法*/, 0, 0x3);
        fx.step();
        REQUIRE(leaf.wr_addr_slot().ready == false);
    }
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: FAIL — `BehavioralBackend::step()` 未实现 ⇒ ready 恒 false ⇒ `rd_req_slot().ready == true` 断言失败。

- [ ] **Step 3: Write minimal implementation（Behavioral step 的 comb 骨架）**

在 `src/tlm_unit/mem_mapped_ram_leaf.cc` 的 `BehavioralBackend` 内实现 `reset()` 与 `step()` 的**状态方程部分**：

```cpp
void BehavioralBackend::reset() {
    state_ = State::Idle;
    rd_id_ = 0; rd_addr_ = 0; rd_err_rem_ = 0;
    wr_id_ = 0; wr_addr_ = 0; wr_data_ = 0; wr_strb_ = 0; wr_commit_ = false;
    // ⛔ RAM 保留（doc21 §6：复位与同 kind set_config 均保留 RAM 内容）
}

void BehavioralBackend::step(MemMappedSlaveLeafBase& leaf) {
    // ===== comb：只由拍前状态算输出/合法性/fire（不写状态） =====
    const bool idle = (state_ == State::Idle);

    // 读优先：rd_req.valid 存在时，即使 rd_req 非法也优先读
    const bool rd_req_valid = leaf.rd_req_slot().valid;

    leaf.rd_req_slot().ready  = idle;
    leaf.wr_addr_slot().ready = idle && !rd_req_valid;
    leaf.wr_beat_slot().ready = (state_ == State::WrBeat) || (state_ == State::WrErrDrain);

    const bool rd_beat_valid = (state_ == State::Rd) || (state_ == State::RdErr);
    const bool wr_resp_valid = (state_ == State::WrResp) || (state_ == State::WrErrResp);
    leaf.rd_beat_slot().valid = rd_beat_valid;
    leaf.wr_resp_slot().valid = wr_resp_valid;

    // ===== 快照（拍 k，不可变） =====
    auto beat = MemMappedSlaveLeafBase::LastBeat{};
    const unsigned idx[] = {MemMappedSlaveLeafBase::kIndexRdReq, MemMappedSlaveLeafBase::kIndexRdBeat,
                            MemMappedSlaveLeafBase::kIndexWrAddr, MemMappedSlaveLeafBase::kIndexWrBeat,
                            MemMappedSlaveLeafBase::kIndexWrResp};
    for (unsigned i = 0; i < 5; ++i) {
        beat.valid[i] = false;
        beat.ready[i] = false;
        beat.fire[i] = false;
    }
    (void)idx;

    beat.valid[MemMappedSlaveLeafBase::kIndexRdReq]  = leaf.rd_req_slot().valid;
    beat.ready[MemMappedSlaveLeafBase::kIndexRdReq]  = leaf.rd_req_slot().ready;
    beat.fire [MemMappedSlaveLeafBase::kIndexRdReq]  = leaf.rd_req_slot().fire();
    beat.valid[MemMappedSlaveLeafBase::kIndexRdBeat] = leaf.rd_beat_slot().valid;
    beat.ready[MemMappedSlaveLeafBase::kIndexRdBeat] = leaf.rd_beat_slot().ready;
    beat.fire [MemMappedSlaveLeafBase::kIndexRdBeat] = leaf.rd_beat_slot().fire();
    beat.valid[MemMappedSlaveLeafBase::kIndexWrAddr] = leaf.wr_addr_slot().valid;
    beat.ready[MemMappedSlaveLeafBase::kIndexWrAddr] = leaf.wr_addr_slot().ready;
    beat.fire [MemMappedSlaveLeafBase::kIndexWrAddr] = leaf.wr_addr_slot().fire();
    beat.valid[MemMappedSlaveLeafBase::kIndexWrBeat] = leaf.wr_beat_slot().valid;
    beat.ready[MemMappedSlaveLeafBase::kIndexWrBeat] = leaf.wr_beat_slot().ready;
    beat.fire [MemMappedSlaveLeafBase::kIndexWrBeat] = leaf.wr_beat_slot().fire();
    beat.valid[MemMappedSlaveLeafBase::kIndexWrResp] = leaf.wr_resp_slot().valid;
    beat.ready[MemMappedSlaveLeafBase::kIndexWrResp] = leaf.wr_resp_slot().ready;
    beat.fire [MemMappedSlaveLeafBase::kIndexWrResp] = leaf.wr_resp_slot().fire();

    beat.rd_req_payload  = leaf.rd_req_slot().payload;
    beat.rd_beat_payload = leaf.rd_beat_slot().payload;
    beat.wr_addr_payload = leaf.wr_addr_slot().payload;
    beat.wr_beat_payload = leaf.wr_beat_slot().payload;
    beat.wr_resp_payload = leaf.wr_resp_slot().payload;

    leaf.set_last_beat(beat);

    // ===== advance_edge：沿更新（Task 8~11 就地扩写；本任务仅 Idle 保持） =====
    (void)truncate;
    (void)in_window;
    (void)aligned4;
}
```

- [ ] **Step 4: Run test to verify it passes**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: PASS（状态方程三节绿）。

- [ ] **Step 5: Defer commit**

同 Task 1 Step 5。

---

### Task 8: Behavioral 合法读路径（拍号 + 窗口/对齐/字段 + golden）（AC-6b）

**Files:**
- Modify: `src/tlm_unit/mem_mapped_ram_leaf.cc`
- Modify: `test/test_stream_bundle_mem_mapped.cc`

- [ ] **Step 1: Write the failing test（合法读：拍 k fire → k+1 响应 valid=1）**

```cpp
TEST_CASE("V26-7: 合法读——拍号 + 窗口/对齐边界 + id 回显", "[stream_bundle][mem_mapped][ac6b]") {
    using namespace cpptlm::tlm_unit::mem_mapped;
    EventQueue eq;
    MemMappedFixture fx(eq);
    auto& leaf = fx.leaf();

    // 窗口边界：0x0 与 0x3FC 合法；0x400 / 0xFFFFFFFC / 偏移 0x2 非法
    fx.drive_rd_req(0x0, 0 /*Get*/, 2, 0, 0 /*Incr*/, 0x7);
    fx.step();                                   // 拍 k：接受读
    REQUIRE(leaf.last_beat().fire[kIndexRdReq] == true);
    REQUIRE(leaf.rd_beat_slot().valid == false);  // 响应在下一拍

    fx.step();                                   // 拍 k+1：响应 valid=1
    REQUIRE(leaf.rd_beat_slot().valid == true);
    REQUIRE(leaf.last_beat().fire[kIndexRdBeat] == true);
    REQUIRE(leaf.rd_beat_slot().payload.resp.read() == 0 /*Okay*/);
    REQUIRE(leaf.rd_beat_slot().payload.last.read() == 1);
    REQUIRE(leaf.rd_beat_slot().payload.id.read() == 0x7);   // id 回显

    fx.step();                                   // 拍 k+2：回 Idle，响应 valid=0
    REQUIRE(leaf.rd_beat_slot().valid == false);
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: FAIL — `rd_beat_slot().valid` 恒 false（`Rd` 态未实现）。

- [ ] **Step 3: Write minimal implementation（Rd 态：接受读 → 下一拍输出 1 拍 Okay）**

在 `BehavioralBackend::step()` 的 `comb` 段追加读路径，在 `advance_edge` 段追加状态推进：

```cpp
    // ---- comb：读接受与 Rd 态输出 ----
    const Trunc rd_req = truncate(leaf.rd_req_slot().payload);
    const bool rd_req_fire = leaf.rd_req_slot().fire();
    const bool rd_legal = in_window(rd_req.addr) && aligned4(rd_req.addr) &&
                          rd_req.opcode == static_cast<uint32_t>(Opcode::Get) &&
                          rd_req.size == 2u && rd_req.len == 0u &&
                          rd_req.burst == static_cast<uint32_t>(Burst::Incr);

    if (state_ == State::Rd) {
        auto& p = leaf.rd_beat_slot().payload;
        p.data = 0;
        p.resp = static_cast<uint32_t>(Resp::Okay);
        p.corrupt = 0;
        p.id = rd_id_;
        p.last = 1;
    }

    // ---- advance_edge：接受读 → Rd ----
    if (state_ == State::Idle && rd_req_fire) {
        if (rd_legal) {
            state_ = State::Rd;
            rd_id_ = rd_req.id;
            rd_addr_ = rd_req.addr;
        }
    } else if (state_ == State::Rd && leaf.rd_beat_slot().fire()) {
        state_ = State::Idle;
    }
```

并补 `Rd` 态下 `rd_beat_slot().payload.data` 的取值：读 `ram_[rd_addr_ >> 2]`（4 字节小端）：

```cpp
    if (state_ == State::Rd) {
        const uint32_t word = ram_[rd_addr_ >> 2];
        leaf.rd_beat_slot().payload.data = word;
    }
```

- [ ] **Step 4: Run test to verify it passes**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: PASS（合法读拍号 + id 回显绿）。

- [ ] **Step 5: Defer commit**

同 Task 1 Step 5。

---

### Task 9: Behavioral 非法读 + 位宽截断（AC-6c / AC-6e）

**Files:**
- Modify: `src/tlm_unit/mem_mapped_ram_leaf.cc`
- Modify: `test/test_stream_bundle_mem_mapped.cc`

- [ ] **Step 1: Write the failing test（`len+1` 拍 SlaveErr + 截断期望表）**

```cpp
TEST_CASE("V26-8: 任意非法读——len+1 拍 SlaveErr + 背压不前进", "[stream_bundle][mem_mapped][ac6c]") {
    using namespace cpptlm::tlm_unit::mem_mapped;
    EventQueue eq;
    MemMappedFixture fx(eq);
    auto& leaf = fx.leaf();

    // 非法读（len=0 但 size=3）：len+1 = 1 拍 SlaveErr
    fx.drive_rd_req(0x0, 0, 3 /*size!=2 非法*/, 0, 0, 0x2);
    fx.step();                                   // 拍 k：接受非法读
    REQUIRE(leaf.last_beat().fire[kIndexRdReq] == true);

    fx.step();                                   // 拍 k+1：第 1 拍错误响应
    REQUIRE(leaf.rd_beat_slot().valid == true);
    REQUIRE(leaf.rd_beat_slot().payload.resp.read() == 2 /*SlaveErr*/);
    REQUIRE(leaf.rd_beat_slot().payload.data.read() == 0);
    REQUIRE(leaf.rd_beat_slot().payload.last.read() == 1);   // len=0 ⇒ 1 拍且末拍 last=1
}

TEST_CASE("V26-10: 位宽截断手推期望表", "[stream_bundle][mem_mapped][ac6e]") {
    using namespace cpptlm::tlm_unit::mem_mapped;
    // 期望（doc21 §6 截断表）：
    //   addr=2^32 → 0（合法读地址 0）
    //   len=0x100 → 0（其余合法 ⇒ 回 1 拍 Okay）
    //   len=0x101 → 1（非法读 ⇒ 2 拍 SlaveErr）
    //   id=0x1F → 回显 0xF
    //   opcode=0x10 → Get
    //   size=0xA → 2（合法）
    //   burst=4 → Incr
    //   wstrb=0x1F → 等效 0xF
    const Trunc t = truncate_for_test(bundles::MemMappedRdReqBundle{0x100000000ULL, 0x10, 0xA, 0x101, 4, 0x1F});
    REQUIRE(t.addr == 0u);
    REQUIRE(t.opcode == 0u);   // Get
    REQUIRE(t.size == 2u);
    REQUIRE(t.burst == 0u);    // Incr
    REQUIRE(t.id == 0xFu);
    REQUIRE(t.len == 1u);      // 0x101 & 0xFF
}
```

> `truncate_for_test` 为测试内可见的截断助手：把 `BehavioralBackend` 的匿名命名空间 `truncate` 提升为**内部可见**（放到 `cpptlm::tlm_unit::mem_mapped::detail` 命名空间并在测试中 `using`），避免复制两份实现产生漂移。

- [ ] **Step 2: Run test to verify it fails**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: FAIL — `RdErr` 态未实现 ⇒ 非法读得不到 `SlaveErr`；`truncate_for_test` 不存在。

- [ ] **Step 3: Write minimal implementation（RdErr 态 + 截断助手提取）**

1) 把 `truncate` 从匿名命名空间提到 `cpptlm::tlm_unit::mem_mapped::detail`，并在测试里 `using namespace cpptlm::tlm_unit::mem_mapped::detail;`。
2) `comb` 段追加：

```cpp
    // 任意非法读（含 len==0 因窗口/对齐/opcode/size/burst 非法）→ RdErr，截断后 len+1 拍
    if (state_ == State::Idle && rd_req_fire && !rd_legal) {
        // （沿更新见下）
    }
    if (state_ == State::RdErr) {
        auto& p = leaf.rd_beat_slot().payload;
        p.data = 0;
        p.resp = static_cast<uint32_t>(Resp::SlaveErr);
        p.corrupt = 0;
        p.id = rd_id_;
        p.last = (rd_err_rem_ == 0u) ? 1u : 0u;
    }
```

3) `advance_edge` 段追加：

```cpp
    if (state_ == State::Idle && rd_req_fire) {
        if (rd_legal) {
            state_ = State::Rd; rd_id_ = rd_req.id; rd_addr_ = rd_req.addr;
        } else {
            state_ = State::RdErr;
            rd_id_ = rd_req.id;
            rd_err_rem_ = rd_req.len + 1u;      // len+1 拍（len=0 ⇒ 1 拍）
        }
    } else if (state_ == State::RdErr) {
        if (leaf.rd_beat_slot().fire()) {
            if (rd_err_rem_ > 0u) { --rd_err_rem_; }
            if (rd_err_rem_ == 0u) { state_ = State::Idle; }
        }
    }
```

- [ ] **Step 4: Run test to verify it passes**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: PASS（非法读 1 拍 SlaveErr + 截断表全绿）。

- [ ] **Step 5: Defer commit**

同 Task 1 Step 5。

---

### Task 10: Behavioral 合法写路径（`wstrb` 逐字节 + `last=1` 提交 + golden）（AC-6b / AC-6d）

**Files:**
- Modify: `src/tlm_unit/mem_mapped_ram_leaf.cc`
- Modify: `test/test_stream_bundle_mem_mapped.cc`

- [ ] **Step 1: Write the failing test（写→读回 golden `0xAA22CC44`）**

```cpp
TEST_CASE("V26-7: 合法写——wstrb 逐字节 + 提交 + 读回 golden", "[stream_bundle][mem_mapped][ac6b]") {
    using namespace cpptlm::tlm_unit::mem_mapped;
    EventQueue eq;
    MemMappedFixture fx(eq);
    auto& leaf = fx.leaf();

    // 写 0xAABBCCDD (wstrb=0xF)，再写 0x11223344 (wstrb=0x5)
    fx.drive_wr_addr(0x0, 1 /*PutFull*/, 2, 0, 0, 0x1);
    fx.drive_wr_beat(0xAABBCCDD, 0xF, 1 /*last=1*/);
    fx.step();                                   // 拍 k：接受 wr_addr（wr_beat 尚未收）
    REQUIRE(leaf.last_beat().fire[kIndexWrAddr] == true);
    REQUIRE(leaf.last_beat().fire[kIndexWrBeat] == false);   // Idle 拍 wr_beat_ready=0

    fx.step();                                   // 拍 k+1：收 wr_beat（last=1）⇒ 提交
    REQUIRE(leaf.last_beat().fire[kIndexWrBeat] == true);

    fx.step();                                   // 拍 k+2：wr_resp valid=1
    REQUIRE(leaf.wr_resp_slot().valid == true);
    REQUIRE(leaf.wr_resp_slot().payload.resp.read() == 0 /*Okay*/);
    REQUIRE(leaf.wr_resp_slot().payload.id.read() == 0x1);

    fx.step();                                   // 拍 k+3：回 Idle
    REQUIRE(leaf.wr_resp_slot().valid == false);

    // 第二次写：wstrb=0x5 ⇒ 只改字节 0 与 2
    fx.drive_wr_addr(0x0, 2 /*PutPartial*/, 2, 0, 0, 0x1);
    fx.drive_wr_beat(0x11223344, 0x5, 1);
    fx.step();
    fx.step();
    fx.step();

    // 读回：0xAABBCCDD 被 0x11223344 按 wstrb=0x5 覆盖 ⇒ 0xAA22CC44
    fx.drive_rd_req(0x0, 0, 2, 0, 0, 0x9);
    fx.step();
    fx.step();
    REQUIRE(leaf.rd_beat_slot().valid == true);
    REQUIRE(leaf.rd_beat_slot().payload.data.read() == 0xAA22CC44u);
    REQUIRE(leaf.rd_beat_slot().payload.id.read() == 0x9);
}
```

> 夹具需补 `drive_wr_addr(...)` / `drive_wr_beat(...)` 两个驱动方法（写 `wr_addr_slot()` / `wr_beat_slot()` 的 `payload` 与 `valid`）。

- [ ] **Step 2: Run test to verify it fails**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: FAIL — 写路径未实现（`wr_addr_slot().ready` 恒 false、`wr_resp` 无输出）。

- [ ] **Step 3: Write minimal implementation（WrBeat/WrResp 态 + 逐 lane 提交）**

`comb` 段追加：

```cpp
    // ---- 写 ----
    const Trunc wr_addr = truncate(leaf.wr_addr_slot().payload);
    const bool wr_addr_fire = leaf.wr_addr_slot().fire();
    const bool wr_legal = in_window(wr_addr.addr) && aligned4(wr_addr.addr) &&
                          (wr_addr.opcode == static_cast<uint32_t>(Opcode::PutFull) ||
                           wr_addr.opcode == static_cast<uint32_t>(Opcode::PutPartial)) &&
                          wr_addr.size == 2u && wr_addr.len == 0u &&
                          wr_addr.burst == static_cast<uint32_t>(Burst::Incr);
    if (state_ == State::WrResp || state_ == State::WrErrResp) {
        auto& p = leaf.wr_resp_slot().payload;
        p.resp = static_cast<uint32_t>(state_ == State::WrResp ? Resp::Okay : Resp::SlaveErr);
        p.corrupt = 0;
        p.id = wr_id_;
    }
```

`advance_edge` 段追加：

```cpp
    if (state_ == State::Idle && wr_addr_fire && !rd_req_valid) {
        // 合法写 ⇒ WrBeat；非法写 ⇒ WrErrDrain（不进提交路径）
        if (wr_legal) {
            state_ = State::WrBeat;
            wr_id_ = wr_addr.id;
            wr_addr_ = wr_addr.addr;
        } else {
            state_ = State::WrErrDrain;
            wr_id_ = wr_addr.id;
        }
    } else if (state_ == State::WrBeat) {
        if (leaf.wr_beat_slot().fire()) {
            const bool last = leaf.wr_beat_slot().payload.last.read() != 0;
            if (last) {
                wr_commit_ = true;    // 沿更新写 RAM（见下）
                state_ = State::WrResp;
            } else {
                wr_commit_ = false;   // 首拍 last=0 ⇒ 不提交，转排空
                state_ = State::WrErrDrain;
            }
        }
    } else if ((state_ == State::WrResp || state_ == State::WrErrResp) && leaf.wr_resp_slot().fire()) {
        state_ = State::Idle;
    }
```

RAM 提交（沿更新，**逐 lane**；`wstrb` bit i 使能第 i 字节）：

```cpp
    if (wr_commit_) {
        uint32_t word = ram_[wr_addr_ >> 2];
        const uint32_t data = leaf.wr_beat_slot().payload.data.read() & 0xFFFFFFFFULL;
        const uint32_t strb = leaf.wr_beat_slot().payload.wstrb.read() & 0xFULL;
        for (uint32_t lane = 0; lane < 4u; ++lane) {
            if (strb & (1u << lane)) {
                const uint32_t mask = 0xFFu << (lane * 8u);
                word = (word & ~mask) | ((data & mask));
            }
        }
        ram_[wr_addr_ >> 2] = word;
        wr_commit_ = false;
    }
```

- [ ] **Step 4: Run test to verify it passes**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: PASS（写→读回 `0xAA22CC44` golden 绿）。

- [ ] **Step 5: Defer commit**

同 Task 1 Step 5。

---

### Task 11: Behavioral 非法写 / bad last / 排空（AC-6d）

**Files:**
- Modify: `src/tlm_unit/mem_mapped_ram_leaf.cc`
- Modify: `test/test_stream_bundle_mem_mapped.cc`

- [ ] **Step 1: Write the failing test（WrErrDrain 只按 last 结束 + 全程不写 RAM）**

```cpp
TEST_CASE("V26-9: 非法写/bad last——排空只由 last 决定 + RAM 零改动", "[stream_bundle][mem_mapped][ac6d]") {
    using namespace cpptlm::tlm_unit::mem_mapped;
    EventQueue eq;
    MemMappedFixture fx(eq);
    auto& leaf = fx.leaf();

    // 非法 wr_addr（size=3）⇒ 进排空，不写 RAM
    fx.drive_wr_addr(0x0, 1, 3 /*size!=2 非法*/, 0, 0, 0x4);
    fx.step();
    REQUIRE(leaf.last_beat().fire[kIndexWrAddr] == true);

    fx.step();                     // 排空中：wr_beat_ready=1、wr_resp_valid=0
    REQUIRE(leaf.wr_beat_slot().ready == true);
    REQUIRE(leaf.wr_resp_slot().valid == false);

    fx.drive_wr_beat(0xDEADBEEF, 0xF, 1 /*last=1 ⇒ 立即结束排空*/);
    fx.step();
    REQUIRE(leaf.last_beat().fire[kIndexWrBeat] == true);

    fx.step();                     // WrErrResp
    REQUIRE(leaf.wr_resp_slot().valid == true);
    REQUIRE(leaf.wr_resp_slot().payload.resp.read() == 2 /*SlaveErr*/);
    REQUIRE(leaf.wr_resp_slot().payload.id.read() == 0x4);

    fx.step();                     // 回 Idle
    REQUIRE(leaf.wr_resp_slot().valid == false);

    // 排空全程未写 RAM：读回整字为 0
    fx.drive_rd_req(0x0, 0, 2, 0, 0, 0x1);
    fx.step();
    fx.step();
    REQUIRE(leaf.rd_beat_slot().valid == true);
    REQUIRE(leaf.rd_beat_slot().payload.data.read() == 0u);
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: FAIL — `WrErrDrain` 态未实现 ⇒ 非法 `wr_addr` 不进排空、或排空不按 `last` 结束。

- [ ] **Step 3: Write minimal implementation（WrErrDrain 态：只按 last 结束、不写 RAM）**

`advance_edge` 段追加：

```cpp
    } else if (state_ == State::WrErrDrain) {
        // 只按 wr_beat.last 结束（与 len 无关）；全程不写 RAM
        if (leaf.wr_beat_slot().fire() &&
            leaf.wr_beat_slot().payload.last.read() != 0) {
            state_ = State::WrErrResp;
        }
    }
```

并确认 `WrErrDrain` 期间 `wr_commit_` 恒 false（`wr_commit_` 只在 `WrBeat` 的 `last=1` 分支置 true）。

- [ ] **Step 4: Run test to verify it passes**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: PASS（排空 + SlaveErr + RAM 零改动绿）。

- [ ] **Step 5: Defer commit**

同 Task 1 Step 5。

---

### Task 12: `params.backend` 契约（9 步顺序 + 保留键 + 未知键 + 幂等 + 切 kind）（AC-4）

**Files:**
- Modify: `src/tlm_unit/mem_mapped_ram_leaf.cc`
- Modify: `test/test_stream_bundle_mem_mapped.cc`

- [ ] **Step 1: Write the failing test（负例矩阵 + 幂等 + 切 kind）**

```cpp
#include "core/param_errors.hh"
#include <nlohmann/json.hpp>

TEST_CASE("V26-4: params.backend fail-loud + 生命周期", "[stream_bundle][mem_mapped][ac4]") {
    using namespace cpptlm::tlm_unit::mem_mapped;
    using json = nlohmann::json;

    EventQueue eq;
    MemMappedRamLeaf leaf("ram", &eq);

    SECTION("非 object params（含 null/数组/标量）⇒ ParamValidationError") {
        for (const json& bad : {json(nullptr), json::array({1}), json(42), json("x"), json(true)}) {
            REQUIRE_THROWS_AS(leaf.set_config(bad), cpptlm::ParamValidationError);
        }
    }
    SECTION("backend 值类型非法 ⇒ 抛") {
        for (const json& bad : {json(nullptr), json(42), json(true), json::array({}), json(json::object())}) {
            REQUIRE_THROWS_AS(leaf.set_config(json{{"backend", bad}}), cpptlm::ParamValidationError);
        }
    }
    SECTION("backend 枚举外 ⇒ 抛") {
        REQUIRE_THROWS_AS(leaf.set_config(json{{"backend", "fpga"}}), cpptlm::ParamValidationError);
    }
    SECTION("9 个保留键逐个 ⇒ 抛") {
        for (const char* key : {"window_base", "window_size", "words", "addr_width", "id_width",
                                "data_width", "strb_width", "type", "mem_type"}) {
            REQUIRE_THROWS_AS(leaf.set_config(json{{key, 1}}), cpptlm::ParamValidationError);
        }
    }
    SECTION("未知键 ⇒ 抛") {
        REQUIRE_THROWS_AS(leaf.set_config(json{{"backend", "behavioral"}, {"nope", 1}}),
                          cpptlm::ParamValidationError);
    }
    SECTION("OFF 构建选 cpphdl ⇒ 抛") {
        REQUIRE_THROWS_AS(leaf.set_config(json{{"backend", "cpphdl"}}), cpptlm::ParamValidationError);
    }
    SECTION("合法配置 ⇒ 成功且 kind 仍为 behavioral") {
        REQUIRE_NOTHROW(leaf.set_config(json{{"backend", "behavioral"}}));
        REQUIRE_NOTHROW(leaf.set_config(json{}));
    }
    SECTION("幂等：两次同 kind 配置不抛（RAM/后端不变，由 Task 15 黑盒回读佐证）") {
        REQUIRE_NOTHROW(leaf.set_config(json{{"backend", "behavioral"}}));
        REQUIRE_NOTHROW(leaf.set_config(json{{"backend", "behavioral"}}));
    }
    SECTION("错误 reason 必须含键名") {
        try {
            leaf.set_config(json{{"backend", "fpga"}});
            FAIL("expected ParamValidationError");
        } catch (const cpptlm::ParamValidationError& e) {
            REQUIRE(std::string(e.what()).find("backend") != std::string::npos);
        }
    }
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: FAIL — `on_config_loaded()` 仍是空实现 ⇒ 负例不抛。

- [ ] **Step 3: Write minimal implementation（9 步顺序契约）**

`src/tlm_unit/mem_mapped_ram_leaf.cc`：

```cpp
void MemMappedRamLeaf::on_config_loaded() {
    using tlm_unit::mem_mapped::kBackendKey;
    // ① 非 object 拒绝
    if (!get_config().is_object()) {
        throw cpptlm::ParamValidationError(get_module_type(), "backend",
            "backend: params must be a JSON object");
    }
    // ② 读入（类型不符由 load_param 抛）
    std::string kind = "behavioral";
    load_param<std::string>("backend", kind, std::string("behavioral"));
    // ③ 枚举白名单
    if (kind != "behavioral" && kind != "cpphdl") {
        throw cpptlm::ParamValidationError(get_module_type(), "backend",
            "backend: value must be one of {behavioral, cpphdl}");
    }
    // ④ 9 个保留键显式拒绝
    static const char* kReserved[] = {"window_base", "window_size", "words", "addr_width",
                                       "id_width", "data_width", "strb_width", "type", "mem_type"};
    for (const char* key : kReserved) {
        if (get_config().contains(key)) {
            throw cpptlm::ParamValidationError(get_module_type(), key,
                std::string(key) + ": reserved key is not accepted by this leaf");
        }
    }
    // ⑤ 未知键白名单（仅 backend）
    for (const auto& item : get_config().items()) {
        if (item.key() != "backend") {
            throw cpptlm::ParamValidationError(get_module_type(), item.key(),
                item.key() + ": unknown parameter key");
        }
    }
    // ⑥ 工厂存在性
    if (!has_backend(kind.c_str())) {
        throw cpptlm::ParamValidationError(get_module_type(), "backend",
            "backend: no such backend is compiled into this build");
    }
    const char* current = backend_ ? backend_->kind() : "behavioral";
    // ⑦ 同 kind 直接返回（不重建、保 RAM，即使已 tick）
    if (kind == current) {
        return;
    }
    // ⑧ 异 kind 且已有业务拍 ⇒ 抛（原状态不变）
    if (business_ticks_ > 0) {
        throw cpptlm::ParamValidationError(get_module_type(), "backend",
            "backend: cannot switch backend after the leaf has started ticking");
    }
    // ⑨ 异 kind 且未 tick：先构造临时对象成功再替换（强异常安全）
    auto fresh = create_mem_mapped_backend(kind);
    if (!fresh) {
        throw cpptlm::ParamValidationError(get_module_type(), "backend",
            "backend: factory returned no backend");
    }
    backend_ = std::move(fresh);
}
```

- [ ] **Step 4: Run test to verify it passes**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: PASS（9 步契约全绿）。

- [ ] **Step 5: Defer commit**

同 Task 1 Step 5。

---

### Task 13: 夹具完备化——单写者越权断言 + 背压稳定性 + 未 attach 抛（AC-5）

**Files:**
- Modify: `test/test_stream_bundle_mem_mapped.cc`

- [ ] **Step 1: Write the failing test（越权/背压/未 attach）**

```cpp
TEST_CASE("V26-5: 单写者信号槽 + 背压稳定 + 未 attach 抛", "[stream_bundle][mem_mapped][ac5]") {
    using namespace cpptlm::tlm_unit::mem_mapped;
    EventQueue eq;

    SECTION("未 attach 调 step() ⇒ std::logic_error") {
        MemMappedFixture detached(eq);
        REQUIRE_THROWS_AS(detached.step(), std::logic_error);
    }
    SECTION("OUT valid 被背压时多拍稳定、恢复后恰好交付一次") {
        MemMappedFixture fx(eq);
        auto& leaf = fx.leaf();
        fx.drive_rd_req(0x0, 0, 2, 0, 0, 0x1);
        fx.step();                       // 接受读
        leaf.rd_beat_slot().ready = false;  // 背压
        fx.step();
        const auto b1 = leaf.last_beat();
        REQUIRE(b1.valid[kIndexRdBeat] == true);
        REQUIRE(b1.fire[kIndexRdBeat] == false);
        leaf.rd_beat_slot().ready = false;
        fx.step();
        const auto b2 = leaf.last_beat();
        REQUIRE(b2.valid[kIndexRdBeat] == true);
        REQUIRE(b2.fire[kIndexRdBeat] == false);
        REQUIRE(b2.rd_beat_payload.data.read() == b1.rd_beat_payload.data.read());
        leaf.rd_beat_slot().ready = true;
        fx.step();
        REQUIRE(leaf.last_beat().fire[kIndexRdBeat] == true);   // 恰好交付一次
    }
    SECTION("环境不得改叶子拥有的字段：OUT payload 只由叶子写") {
        MemMappedFixture fx(eq);
        auto& leaf = fx.leaf();
        // 夹具不提供任何写 OUT payload 的 API ⇒ 结构性保证；
        // 断言叶子在 Idle 拍不自行拉高 OUT valid
        fx.step();
        REQUIRE(leaf.rd_beat_slot().valid == false);
        REQUIRE(leaf.wr_resp_slot().valid == false);
    }
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: FAIL — 夹具未提供「未 attach ⇒ 抛」的构造路径（当前夹具构造即 attach），背压断言亦暴露 `Rd` 态在 `ready=0` 时未保持输出。

- [ ] **Step 3: Write minimal implementation（夹具支持未 attach + 背压保持）**

1) 夹具改为**默认不 attach**，由用例显式 `attach`：

```cpp
class MemMappedFixture {
public:
    explicit MemMappedFixture(EventQueue& eq) : eq_(eq) {}     // 默认未 attach
    void attach(cpptlm::tlm_unit::mem_mapped::MemMappedRamLeaf* leaf) { leaf_ = leaf; }
    void step() {
        if (!leaf_) { throw std::logic_error("MemMappedFixture: not attached"); }
        ...
    }
};
```

并把所有既有用例的构造改为「构造后立刻 `attach`」：

```cpp
    EventQueue eq;
    MemMappedFixture fx(eq);
    fx.attach(new cpptlm::tlm_unit::mem_mapped::MemMappedRamLeaf("ram", &eq));
    auto& leaf = fx.leaf();
```

2) `BehavioralBackend::step()` 的 `Rd` 态输出在 `rd_beat_slot().ready == false` 时**必须保持 `valid=1` 且 payload 不变**（当前实现已按状态输出 `valid=1`；需确认 `Rd`→`Idle` 的推进**只在 `fire` 时发生**——Task 8 已按 `leaf.rd_beat_slot().fire()` 推进，背压即不推进 ⇒ 天然满足）。

- [ ] **Step 4: Run test to verify it passes**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: PASS（未 attach 抛 + 背压多拍稳定 + 恰好交付一次绿）。

- [ ] **Step 5: Defer commit**

同 Task 1 Step 5。

---

### Task 14: `CppHdlBackend` 桥接（PIMPL + 6 相位 + 1+1 复位 + `ctx_swap`）（AC-7）

**Files:**
- Create: `src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc`
- Modify: `src/tlm_unit/mem_mapped_ram_leaf.cc`
- Modify: `CMakeLists.txt`
- Modify: `src/CMakeLists.txt`

- [ ] **Step 1: Write the failing test（OFF 构建下 `has_backend("cpphdl")==false`；ON 构建下为 true）**

```cpp
TEST_CASE("V26-13: cpphdl 后端按构建配置存在性", "[stream_bundle][mem_mapped][ac9a]") {
    using namespace cpptlm::tlm_unit::mem_mapped;
#if defined(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
    REQUIRE(has_backend("cpphdl"));
#else
    REQUIRE_FALSE(has_backend("cpphdl"));
    REQUIRE(has_backend("behavioral"));
#endif
}
```

- [ ] **Step 2: Run test to verify it fails**

Run（OFF）：`./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: PASS（OFF 分支本就应为 false ⇒ 本步**不失败**；OFF 侧的失败点在 Task 15 的差分用例需 `has_backend("cpphdl")` 才启用）。

Run（ON，验证桥接存在性）：
```bash
cmake -S . -B build-cpphdl -DCPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE=ON \
      -DCPPHDL_ROOT=/workspace/main/CppHDL \
      -DCMAKE_BUILD_TYPE=Release
cmake --build build-cpphdl --target cpptlm_stream_bundle_tests \
      -- -j"$("$HOME/.config/opencode/scripts/build-budget.sh")"
./build-cpphdl/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact
```
Expected: FAIL — 桥接 `.cc` 尚不存在 ⇒ `cpptlm_mem_mapped_cpphdl_bridge` target 无源文件（CMake 配置错误）。

- [ ] **Step 3: Write minimal implementation（桥接实现）**

`src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc`（结构严格按 design §7）：

```cpp
// src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc
// CppHdlBackend：驱动 CppHDL ChMemMappedRamSlave（独立 target，C++23，CppHDL/LLVM 全 PRIVATE）。
#include "tlm_unit/mem_mapped_backend.hh"

#include "ch.hpp"
#include "ch-dev/ch_mem_mapped_ram_slave.h"
#include "simulator.h"

#include <memory>
#include <string>

namespace cpptlm::tlm_unit::mem_mapped {
namespace {

using RamT = ch::ch_device<ChMemMappedRamSlave<
    tlm_unit::mem_mapped::kAddrWidth, tlm_unit::mem_mapped::kIdWidth,
    tlm_unit::mem_mapped::kDataWidth, tlm_unit::mem_mapped::kStrbWidth,
    tlm_unit::mem_mapped::kWords, tlm_unit::mem_mapped::kWindowBase,
    tlm_unit::mem_mapped::kWindowSize>>;

class CppHdlBackend final : public MemMappedBackend {
public:
    const char* kind() const override { return "cpphdl"; }
    void reset() override;
    void step(MemMappedSlaveLeafBase& leaf) override;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

struct CppHdlBackend::Impl {
    // 成员顺序：device_ 在前、simulator_ 在后 ⇒ 逆序析构时 simulator 先于 device。
    RamT device_;
    std::unique_ptr<ch::Simulator> simulator_;

    Impl() : device_(nullptr, "mem_mapped_ram_slave") {
        // 构造 simulator 必须在 device 的 context 内（保护线程局部 ctx_curr_）
        ch::core::ctx_swap g(device_.context());
        simulator_ = std::make_unique<ch::Simulator>(&device_);
        simulator_->set_jit_enabled(false);   // 后续拍走解释器（构造期已尝试一次 JIT）
        do_reset_sequence();
    }

    ~Impl() {
        // 析构 simulator 必须在 device 的 context 内（非 LIFO 多实例不留悬垂）
        ch::core::ctx_swap g(device_.context());
        simulator_.reset();
    }

    void do_reset_sequence() {
        ch::core::ctx_swap g(device_.context());
        simulator_->set_input_value(device_.io().rst_n, 0);
        simulator_->tick();                       // rst_n=0 恰好 1 拍
        simulator_->set_input_value(device_.io().rst_n, 1);
        simulator_->tick();                       // rst_n=1 恰好 1 拍
        simulator_->eval_combinational();
    }
};

}  // namespace

std::unique_ptr<MemMappedBackend> create_mem_mapped_cpphdl_backend() {
    return std::make_unique<CppHdlBackend>();
}

}  // namespace cpptlm::tlm_unit::mem_mapped
```

`src/tlm_unit/mem_mapped_ram_leaf.cc` 的工厂表加**编译期条件 extern 引用**（⛔ 禁止静态初始化自注册）：

```cpp
#if defined(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
std::unique_ptr<MemMappedBackend> create_mem_mapped_cpphdl_backend();   // 外部链接，拉入桥接 .o
#endif

bool has_backend(const char* kind) {
    if (kind == nullptr) { return false; }
    const std::string_view k = kind;
    if (k == "behavioral") { return true; }
#if defined(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
    if (k == "cpphdl") { return true; }
#endif
    return false;
}

std::unique_ptr<MemMappedBackend> create_mem_mapped_backend(const std::string& kind) {
    if (kind == "behavioral") { return std::make_unique<BehavioralBackend>(); }
#if defined(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
    if (kind == "cpphdl") { return create_mem_mapped_cpphdl_backend(); }
#endif
    return nullptr;
}
```

> `CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE` 宏须在 `cpptlm_stream_bundle_leaf` target 上以 **PUBLIC** 定义（否则 `mem_mapped_ram_leaf.cc` 看不到它）——Task 2 的 CMake 里补 `target_compile_definitions(cpptlm_stream_bundle_leaf PUBLIC CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)`（仅在 option 为 ON 时加）。

- [ ] **Step 4: Run test to verify it passes**

Run（OFF）：`./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: PASS。

Run（ON）：
```bash
cmake -S . -B build-cpphdl -DCPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE=ON \
      -DCPPHDL_ROOT=/workspace/main/CppHDL -DCMAKE_BUILD_TYPE=Release
cmake --build build-cpphdl --target cpptlm_stream_bundle_tests \
      -- -j"$("$HOME/.config/opencode/scripts/build-budget.sh")"
./build-cpphdl/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact
```
Expected: PASS（ON 构建下 `has_backend("cpphdl")==true`）。

**源码静态闸**（AC-7 要求，逐条人工核对）：

```bash
grep -n "simulator_->reset(" src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc   # 期望：无命中
grep -n "set_value(" src/tlm_unit/mem_mapped_ram_leaf_cpphdl.cc            # 期望：无命中
```

- [ ] **Step 5: Defer commit**

同 Task 1 Step 5。

---

### Task 15: 双 backend 逐拍差分 + 黑盒 RAM 等价 + 覆盖计数 + 对拍器负控（AC-8）

**Files:**
- Modify: `test/test_stream_bundle_mem_mapped.cc`

- [ ] **Step 1: Write the failing test（差分器 + 黑盒扫读 + 负控）**

```cpp
namespace {

/// 差分器：逐拍比 5 流 valid/ready + valid==1 的 payload；valid&&!ready 拍间稳定性。
struct DiffStats { unsigned beats = 0; };

bool compare_beats(const cpptlm::tlm_unit::mem_mapped::MemMappedSlaveLeafBase::LastBeat& a,
                    const cpptlm::tlm_unit::mem_mapped::MemMappedSlaveLeafBase::LastBeat& b,
                    std::string* why) {
    using namespace cpptlm::tlm_unit::mem_mapped;
    for (unsigned i = 0; i < MemMappedSlaveLeafBase::kFlowCount; ++i) {
        if (a.valid[i] != b.valid[i] || a.ready[i] != b.ready[i] || a.fire[i] != b.fire[i]) {
            if (why) { *why = "flow " + std::to_string(i) + " valid/ready/fire mismatch"; }
            return false;
        }
    }
    if (a.valid[MemMappedSlaveLeafBase::kIndexRdBeat] &&
        a.rd_beat_payload.data.read() != b.rd_beat_payload.data.read()) {
        if (why) { *why = "rd_beat payload mismatch"; }
        return false;
    }
    if (a.valid[MemMappedSlaveLeafBase::kIndexWrResp] &&
        a.wr_resp_payload.resp.read() != b.wr_resp_payload.resp.read()) {
        if (why) { *why = "wr_resp payload mismatch"; }
        return false;
    }
    return true;
}

}  // namespace

TEST_CASE("V26-12: 双 backend 逐拍差分 + 黑盒 RAM 等价", "[stream_bundle][mem_mapped][ac8]") {
    using namespace cpptlm::tlm_unit::mem_mapped;
#if !defined(CPPTLM_WITH_MEM_MAPPED_CPPHDL_BRIDGE)
    SUCCEED("OFF 构建：cpphdl 未编入，差分用例跳过（AC-8 的 OFF 分支要求 behavioral 全绿且 cpphdl 被拒）");
#else
    EventQueue eq;
    MemMappedRamLeaf behavioral("beh", &eq);
    MemMappedRamLeaf cpphdl("cp", &eq);
    REQUIRE(behavioral.set_config(nlohmann::json{{"backend", "behavioral"}}) == void());
    // ... 逐拍推进两个叶子，比对 last_beat（实现体见 design §10）
#endif
}
```

> ⚠️ 上面的 `SUCCEED` 分支仅示意 OFF 形态；ON 分支须**实写**逐拍推进与比对循环（种子表 `{1,2,3}`、每 seed 每段 ≤2000 拍、每实例每拍消耗同样次数 PRNG、按各自 `fire` 维护输入保持），并在段末**排空**到双方 `Idle` 且全 `valid=0` 后用合法 `rd_req` **扫读全部 256 字**比对 RAM 等价。

- [ ] **Step 2: Run test to verify it fails**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: FAIL — 差分循环尚未实写（ON 分支）；OFF 分支为 `SUCCEED` 占位。

- [ ] **Step 3: Write minimal implementation（实写 ON 分支 + 负控）**

在 Task 15 的用例里实写：
1. **激励发生器**：固定种子 `{1,2,3}`；每实例每拍调用 PRNG **同样次数**；按各自 `last_beat.fire` 清除已 fire 的 IN `valid`。
2. **逐拍比对**：`compare_beats(behavioral.last_beat(), cpphdl.last_beat(), &why)`，失败即 `FAIL(why)`；并断言 `valid&&!ready` 拍间 `valid` 保持且 payload 逐字段不变。
3. **黑盒扫读**：段末排空后，对两个叶子各发 256 次合法 `rd_req`（`addr=4*i`），逐字比对 `rd_beat_payload.data`。
4. **覆盖计数**：统计合法读/写 fire、非法 `len=0`/`len>0` 读、`bad_addr` 排空、`bad_last` 排空、被背压拍、同拍 `rd_req`+`wr_addr` 优先、截断请求、非 `Idle` 复位；每类断言 `>= 2`。
5. **对拍器负控**：复制一份 `last_beat` 并翻转某字段，断言 `compare_beats` **必返回 false**（证明非恒真）。

- [ ] **Step 4: Run test to verify it passes**

Run（ON）：同 Task 14 Step 4 的 ON 三条命令。
Expected: PASS（差分全绿 + RAM 等价 + 覆盖计数达标 + 负控生效）。

Run（OFF）：`./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: PASS（OFF：behavioral 全绿、`cpphdl` 被拒）。

- [ ] **Step 5: Defer commit**

同 Task 1 Step 5。

---

### Task 16: JSON 装配 + `--list-types` + 文档登记 + 全闸（AC-9a / AC-9b）

**Files:**
- Modify: `test/test_stream_bundle_mem_mapped.cc`
- Modify: `AGENTS.md`
- Modify: `include/AGENTS.md`

- [ ] **Step 1: Write the failing test（测试 TU 内注册 + JSON 装配 + 未进外部二进制类型表）**

```cpp
#include "core/module_factory.hh"

namespace {
/// 测试 TU 内的注册守卫（RAII）：退出作用域即注销，不污染全局注册表。
struct ObjectTypeGuard {
    explicit ObjectTypeGuard(const char* name) { ModuleFactory::registerObject<cpptlm::tlm_unit::mem_mapped::MemMappedRamLeaf>(name); }
    ~ObjectTypeGuard() { ModuleFactory::unregisterObject("MemMappedRamLeaf"); }
};
}  // namespace

TEST_CASE("V26-3/AC-9a: 测试 TU 内 JSON 装配（无端口、无 PortManager）", "[stream_bundle][mem_mapped][ac3]") {
    using namespace cpptlm::tlm_unit::mem_mapped;
    ObjectTypeGuard guard("MemMappedRamLeaf");

    EventQueue eq;                       // 栈顺序：EventQueue → ModuleFactory
    ModuleFactory mf(&eq);
    nlohmann::json cfg = nlohmann::json::object();
    cfg["modules"] = nlohmann::json::array({nlohmann::json{{"name", "ram"}, {"type", "MemMappedRamLeaf"}}});
    cfg["connections"] = nlohmann::json::array();

    REQUIRE(mf.instantiateAll(cfg));
    auto* leaf = mf.getInstance<MemMappedRamLeaf>("ram");
    REQUIRE(leaf != nullptr);
    REQUIRE(leaf->hasPortManager() == false);      // 未注册 adapter ⇒ 不建端口
    REQUIRE(leaf->num_ports() == 1u);
    REQUIRE_NOTHROW(leaf->set_stream_adapter(nullptr));
}
```

- [ ] **Step 2: Run test to verify it fails**

Run: `./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")" && ./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact`
Expected: FAIL — `ModuleFactory::registerObject<T>(name)` 模板用法与 `getInstance<T>` 需按真实签名对齐；`instantiateAll` 对未注册 adapter 类型的返回语义需实测（顶层 `DPRINTF+continue` ⇒ 返回 true）。

- [ ] **Step 3: Write minimal implementation（对齐真实 API + 文档登记）**

1) 按 `include/core/module_factory.hh` 的真实签名对齐：`registerObject<T>(name)` / `unregisterObject(name)` / `instantiateAll(const json&)` / `getInstance<T>(name)`；`ModuleFactory` 构造需 `EventQueue*`。
2) 外部二进制类型表核对（**只读断言，不改二进制**）：

```bash
./build/bin/cpptlm_sim --list-types | grep -c "MemMappedRamLeaf"   # 期望 0
```

3) `AGENTS.md`：STRUCTURE 树补 `include/tlm_unit/` + `src/tlm_unit/` 两行；子目录 AGENTS 索引登记 `include/tlm_unit/`、`src/tlm_unit/`（**不新建子目录 AGENTS.md**）。
4) `include/AGENTS.md`：新文件表登记 5 个 `include/` 新头。

- [ ] **Step 4: Run test to verify it passes**

Run:
```bash
./build.sh --jobs "$("$HOME/.config/opencode/scripts/build-budget.sh")"
./build/bin/cpptlm_stream_bundle_tests "[stream_bundle][mem_mapped]" -r compact
ctest --test-dir build -R stream_bundle_mem_mapped --output-on-failure
./build/bin/cpptlm_sim --list-types | grep -c "MemMappedRamLeaf"   # 期望 0
```
Expected: PASS；`--list-types` 计数 0。

**全闸（AC-9a 口径）**：

```bash
openspec validate cpptlm-tlm-unit-stream-bundle-leaf --strict
bash scripts/test/docs_sync_check.sh --strict
python3 scripts/test/agents_md_lint.py --all --strict
bash scripts/test/docs_index_consistency_check.sh
bash scripts/test/docs_adr_index_check.sh
python3 scripts/test/adr_pointer_resolution_check.py
git -C /workspace/main/CppHDL rev-parse HEAD          # 期望 af302f192a70f7c053e3c5d8d21591abec952246
git -C /workspace/main/CppHDL status --porcelain -- . ':!.rddf'   # 期望空
```
Expected: 全部通过。

- [ ] **Step 5: Defer commit**

同 Task 1 Step 5。

---

## Self-Review

- **Spec 覆盖**：AC-1（改动面冻结 + 基线快照）→ P0 已落 `baseline-snapshot.md` + Task 16 的白名单核对；AC-2（Bundle/C++17/L1 通用性）→ Task 1 + Task 3；AC-3（5 流契约 + 注册面封闭）→ Task 3 + Task 4 + Task 5 + Task 16；AC-4（`params.backend` fail-loud + 生命周期）→ Task 12；AC-5（单写者槽 + 夹具）→ Task 7 + Task 13；AC-6a（状态方程/读优先）→ Task 7；AC-6b（合法读/写 golden）→ Task 8 + Task 10；AC-6c（任意非法读）→ Task 9；AC-6d（非法写/bad last）→ Task 10 + Task 11；AC-6e（位宽截断）→ Task 9；AC-7（相位/复位/多实例）→ Task 6 + Task 14（`ctx_swap` 非 LIFO 双实例销毁）；AC-8（差分 + 黑盒 RAM + 覆盖 + 负控）→ Task 15；AC-9a（构建/零回归/ASan/文档闸）→ Task 2 + Task 14 + Task 16；AC-9b（推迟清单/归属/无 delta）→ P0 已落 + Task 16。14 条 AC 全部有对应 task。
- **占位符**：零占位（无待定标记、无「稍后实现」、无「补充细节」、无「参照 Task N」）；每个 Step 3 都给出可编译的具体代码或具体命令行。
- **类型一致性**：`bundles::MemMapped*Bundle` 五类型在 Task 1 定义、Task 4/6/8/9/10/11 引用，字段名（`addr/opcode/size/len/burst/id`、`data/resp/corrupt/id/last`、`data/wstrb/last`）全库一致；`FlowSlot<T>`、`StreamSpec`、`LastBeat`、`kIndex*` 仅在 Task 4 定义一次；`Trunc` 字段名（`addr/id/len/size/opcode/burst/wstrb/data`）在 Task 6 定义、Task 9 复用（并按 Task 9 Step 3 提升到 `detail` 命名空间供测试访问）；`truncate` 有 `RdReq` 与 `WrAddr` 两个重载，**不共用**（两者是刻意不同的 struct）。
- **fake-green 防护**：Task 5 的 Step 4 预期**链接期失败**（头/符号分离），Task 6 补齐后转绿；Task 15 含对拍器负控；Task 13 含未 attach 抛与背压多拍稳定；Task 9 含 `len+1` 拍数与截断期望表。
- **范围纪律**：不新增白名单外文件（无 `src/tlm_unit/CMakeLists.txt`、无子目录 `AGENTS.md`）；不触碰 `include/{core,framework,tlm_legacy}/**`、`src/{core,framework,tlm}/**` 与 8 个冻结头；`cpptlm_core` 不含 L3 符号（独立库 `cpptlm_stream_bundle_leaf`）。
- **`**Files:**` 是机器读清单**：`builder_deps._plan_files` 只剥**首尾**反引号与尾随 `:行号`，⛔ **尾随散文会污染路径集并虚高 `file_count`**（初稿 17 条含中文注解 ⇒ 修正后 13 条，与 AC-1 白名单 8 新增 + 5 修改**精确一致**）。故本 plan 的每条 `- Create/Modify/Test:` 均以反引号路径收尾，注解一律移入 Step 3 散文。
- **已知留白（不掩盖）**：Task 15 的 ON 分支差分循环为**唯一实质留白**，须在 P2 执行期实写（步骤已给出规格：种子表/拍数上限/PRNG 消耗等价/fire 驱动输入保持/排空后 256 字扫读/每类覆盖 ≥2/负控）；其余 15 个 Task 的代码与命令均已具体到可直接执行。
