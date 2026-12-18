# cpptlm-tlm-unit-p5-leaf-shell-pilot Implementation Plan

> **For agentic workers:** Implement this plan task-by-task, following the TDD 5-step structure below. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 让真实 `CacheTLM` 经生产 `TlmUnitPacketShell` 完成 Packet 边界业务往返（payload 映射 + `Packet::cmd` 还原），并把「Bundle 不越壳」落实为装配期两落点硬错误（声明期 + Step 7c 兜底）。

**Architecture:** 映射/校验 helper 全部落在 `src/core/tlm_unit_packet_shell.cc` 匿名命名空间（`tlm_unit_codec.hh` 零 diff）；`ModuleFactory::instantiateAll` 在 Step 4.5 后、Step 5/6 前扫本层 `TlmUnit` 的 `outputs`/`inputs`（角色无关解析，非 `TlmUnitPacketPort*` 或 `nullptr` ⇒ `fail_hard`），Step 7c 以 `exposed_owner_is_tlm` 兜底；配置删示例 `outputs`（不换叶）+ 新增独立试点配置；测试夹具仅测试内注册（`ChStreamModuleBase` + adapter）。

**Tech Stack:** C++17 · Catch2 v3 · CMake (test GLOB) · OpenSpec delta (`tlm-unit-assembly-surface`)

---

## File Structure

### Production Code

| File | Responsibility |
|---|---|
| `include/core/tlm_unit_packet_shell.hh` | 壳声明；仅最小私有注释/必要 helper 声明（保持公开面不变、零参数准入） |
| `src/core/tlm_unit_packet_shell.cc` | 请求/响应 payload ↔ Cache Bundle 映射、业务校验（`cmd → 1≤L≤8 → L≤capacity`）、`begin(3 参)`、3 参 `encode_external_response`、响应 RAII；单在途预检前移至 decode 前 |
| `src/core/module_factory.cc` | 装配期「Bundle 不越壳」两落点守卫：声明期（Step 4.5 后 / Step 5/6 前，角色无关解析）+ Step 7c 兜底（`exposed_owner_is_tlm`） |

### Configs

| File | Responsibility |
|---|---|
| `configs/tlm_unit_packet_shell.json` | 删 `outputs` 行（`:15-17` 区段）+ 改 `description`；**保留 `MemoryTLM` 叶**（不换叶） |
| `configs/tlm_unit_leaf_shell_pilot.json` | 新增：生产壳 + 单 `CacheTLM` 叶、无 `outputs`、`connections: []`、不写 `params` |

### Tests

| File | Responsibility |
|---|---|
| `test/test_tlm_unit_leaf_shell_pilot.cc` | 新增 `[tlm_unit][leaf-shell]`：AC-1~AC-7 用例 + spy/延迟/报错叶 + Step 7c 载体夹具 + E2E + 配置/冻结面校验 |
| `test/test_tlm_unit_json_assembly.cc` | 仅既有夹具补 `Packet::cmd`：`make_external_request`（约 `:883-892`）与 M4-AC3 手造请求（约 `:1769-1774`） |
| `test/isolated/tlm_unit_payload_type_probe.cc` | 扩展现有隔离探针：新增「经 `TlmUnitPacketShell` 发未注册 `payload_type` 请求」负例（隔离进程避开 A-7 填满 0..255 的顺序依赖） |

### Change Docs

| File | Responsibility |
|---|---|
| `openspec/changes/cpptlm-tlm-unit-p5-leaf-shell-pilot/{design.md,tasks.md,.openspec.yaml,specs/tlm-unit-assembly-surface/spec.md}` | 设计 / 任务 / 配置 / `tlm-unit-leaf-shell` delta（P1 已落 design.md + spec delta + .openspec.yaml） |

---

### Task 1: 配置与既有夹具准备（AC-6 配置面 / 契约收紧夹具）

**Files:**
- Modify: `configs/tlm_unit_packet_shell.json:15-17`（`outputs` 行）与 `description`
- Create: `configs/tlm_unit_leaf_shell_pilot.json`
- Modify: `test/test_tlm_unit_json_assembly.cc:883-892`（`make_external_request`）、`:1769-1774`（M4-AC3 手造请求）
- Test: `test/test_tlm_unit_leaf_shell_pilot.cc`（新建，配置加载的最小用例）

- [x] **Step 1: Write the failing test（试点配置存在 + 可被生产加载器解析）**

在 `test/test_tlm_unit_leaf_shell_pilot.cc` 建文件头部与首个用例：

```cpp
#include <catch2/catch_test_macros.hpp>
#include <fstream>
#include <nlohmann/json.hpp>
#include <string>
#include "core/module_factory.hh"
#include "core/tlm_unit_packet_shell.hh"
#include "bundles/cache_bundles_tlm.hh"
#include "core/tlm_unit_error.hh"
#include "core/ext/packet_pool.hh"

using json = nlohmann::json;
namespace {
json load_json_file(const std::string& rel) {
    std::ifstream f(std::string(CPPTLM_SOURCE_DIR) + "/" + rel);
    REQUIRE(f.good());
    json j;
    f >> j;
    return j;
}
}  // namespace

TEST_CASE("P5 AC-6: 试点配置结构与示例配置去 outputs", "[tlm_unit][leaf-shell][ac6]") {
    json pilot = load_json_file("configs/tlm_unit_leaf_shell_pilot.json");
    REQUIRE(pilot.contains("modules"));
    REQUIRE(pilot["modules"].size() == 1);
    REQUIRE(pilot["modules"][0]["type"] == "TlmUnitPacketShell");
    REQUIRE(pilot["modules"][0].value("outputs", json::array()).empty());
    REQUIRE(pilot["modules"][0]["modules"].size() == 1);
    REQUIRE(pilot["modules"][0]["modules"][0]["type"] == "CacheTLM");
    REQUIRE(pilot.value("connections", json::array()).empty());

    json example = load_json_file("configs/tlm_unit_packet_shell.json");
    REQUIRE(example["modules"][0].value("outputs", json::array()).empty());
    REQUIRE(example["modules"][0]["modules"][0]["type"] == "MemoryTLM");  // 不换叶
    REQUIRE(example["modules"][0]["modules"][0]["params"]["capacity_gb"] == 1);
}
```

- [x] **Step 2: Run test to verify it fails**

Run: `./build.sh --jobs 4 && ./build/bin/cpptlm_tests "[tlm_unit][leaf-shell][ac6]" -r compact`
Expected: FAIL — 试点配置不存在（`REQUIRE(f.good())` 失败）。

- [x] **Step 3: Write minimal implementation（配置变更 + 夹具补 cmd）**

`configs/tlm_unit_leaf_shell_pilot.json`：

```json
{
  "version": "1.0",
  "description": "TlmUnitPacketShell 叶子壳化试点：生产壳 + 单 CacheTLM 叶（无 outputs；connections 空）",
  "modules": [
    {
      "name": "shell",
      "type": "TlmUnitPacketShell",
      "modules": [
        { "name": "cache", "type": "CacheTLM" }
      ]
    }
  ],
  "connections": []
}
```

`configs/tlm_unit_packet_shell.json`：删除 `outputs` 数组块，`description` 改为
`"TlmUnitPacketShell 示例拓扑：生产壳 + ChStream leaf（Packet 外部平面）"`（保留 `MemoryTLM` 与 `capacity_gb`）。

`test/test_tlm_unit_json_assembly.cc`：
- `make_external_request` 内（`set_data_length(8)` 之后）加 `pkt->cmd = tlm_unit::CMD_WRITE;`
- M4-AC3 手动构造请求处（`req->payload->set_data_length(8);` 之后）加 `req->cmd = tlm_unit::CMD_WRITE;`

- [x] **Step 4: Run tests to verify pass（新增配置用例 + 既有 json-assembly 仍绿）**

Run: `./build/bin/cpptlm_tests "[tlm_unit][leaf-shell][ac6]" -r compact && ./build/bin/cpptlm_tests "[tlm_unit][json-assembly]" -r compact`
Expected: PASS（此时壳还不校验 cmd，补 cmd 不破坏既有；配置校验先过）。

- [x] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。如需在 execute 阶段逐任务 commit（不推荐），可设置 `COMMIT_IN_EXECUTE=yes`。

---

### Task 2: 壳侧 payload 映射 + 业务校验 + `Packet::cmd` 还原（AC-1 / AC-2 业务面 / 响应码）

**Files:**
- Modify: `src/core/tlm_unit_packet_shell.cc`（匿名命名空间 helper + `tick()` 请求/响应段）
- Modify: `include/core/tlm_unit_packet_shell.hh`（仅注释；如 helper 需声明放私有）
- Test: `test/test_tlm_unit_leaf_shell_pilot.cc`

- [x] **Step 1: Write the failing test（真实 CacheTLM 往返 + spy 逐字段 / 256B 正控 + 边界负例 + 报错叶）**

在 `test/test_tlm_unit_leaf_shell_pilot.cc` 增加夹具与用例（夹具仅测试内注册）：

```cpp
// spy 叶：记录请求字段，按请求回写响应 data（不依赖 CacheTLM 的 size/error 行为）
class SpyCacheLeaf : public ChStreamModuleBase {
public:
    explicit SpyCacheLeaf(const std::string& n, EventQueue* eq) : ChStreamModuleBase(n, eq) {}
    std::string get_module_type() const override { return "SpyCacheLeaf"; }
    void set_stream_adapter(cpptlm::StreamAdapterBase* a) override { adapter_ = a; }
    void on_config_loaded() override {}
    void tick() override {
        if (req_in_.valid() && req_in_.ready()) {
            const auto& r = req_in_.data();
            last_address = r.address.read();
            last_size = r.size.read();
            last_is_write = r.is_write.read();
            last_data = r.data.read();
            last_payload_len = r.payload_len.read();
            saw_request = true;
            bundles::CacheRespBundle resp;
            tlm_unit::from_block(tlm_unit::to_block(r), resp);
            resp.data.write(last_data);
            resp.is_hit.write(1);
            resp.error_code.write(error_code_to_return);
            resp_out_.write(resp);
            req_in_.consume();
        }
        if (adapter_) adapter_->tick();
    }
    void do_reset(const ResetConfig&) override { req_in_.reset(); resp_out_.reset(); }
    cpptlm::InputStreamAdapter<bundles::CacheReqBundle>& req_in() { return req_in_; }
    cpptlm::OutputStreamAdapter<bundles::CacheRespBundle>& resp_out() { return resp_out_; }
    cpptlm::OutputStreamAdapter<bundles::CacheReqBundle>& req_out() {
        static cpptlm::OutputStreamAdapter<bundles::CacheReqBundle> dummy; return dummy;
    }
    cpptlm::InputStreamAdapter<bundles::CacheRespBundle>& resp_in() {
        static cpptlm::InputStreamAdapter<bundles::CacheRespBundle> dummy; return dummy;
    }
    cpptlm::StreamAdapterBase* get_adapter() const { return adapter_; }
    cpptlm::InputStreamAdapter<bundles::CacheReqBundle> req_in_;
    cpptlm::OutputStreamAdapter<bundles::CacheRespBundle> resp_out_;
    cpptlm::StreamAdapterBase* adapter_ = nullptr;
    uint64_t last_address = 0, last_data = 0;
    uint32_t last_size = 0, last_payload_len = 0;
    bool last_is_write = false, saw_request = false;
    uint8_t error_code_to_return = 0;
};
```

注册（幂等 `static`）：`ModuleFactory::registerModule<SpyCacheLeaf>("SpyCacheLeaf");` 与
`ChStreamAdapterFactory::get().registerAdapter<SpyCacheLeaf, bundles::CacheReqBundle, bundles::CacheRespBundle>("SpyCacheLeaf");`（若 `registerModule` 对 SimObject 不可用，按 `REGISTER_CHSTREAM` 惯例用 `registerObject` + `registerAdapter`；另一夹具同此）。

用例要点（逐条断言）：

1. `P5 AC-1: CacheTLM 经壳写→读 + cmd 还原`：inline JSON `{shell: TlmUnitPacketShell, modules:[{cache: CacheTLM}]}`（或读试点配置）装配；外部 `TlmUnitPacketPortInitiator peer_req_out` / `peer_rsp_in` 经 `PortPair` 对接 `shell->externalRequestIn()/externalResponseOut()`；请求构造：`Packet* pkt = PacketPool::get().acquire(); pkt->type = PKT_REQ; pkt->cmd = tlm_unit::CMD_WRITE; pkt->payload->set_data_length(8);` 写 `TxnBlock`（`handle = 77; sibling_total = 1; type_id = TlmUnitPacketShell::payload_type_id(); len = 8`，`set_address(0x1000)`，写 8 字节 `0x1122334455667788ULL` 小端）。`REQUIRE(shell->submitExternalRequest(pkt))`；`shell->tick()` 一次；断言 `peer_rsp_in.hasResponse()`、`drainResponse()` 后 `rsp->cmd == CMD_WRITE`、`get_response_status() == TLM_OK_RESPONSE`、`payload->get_data_length() == 8`、读回 8 字节等于写入值；`release(rsp)`。再做多地址写（`0x1000` / `0x2000` 不同值）、交叉读（`CMD_READ`）、未写地址读 0；`L=4` 请求（`block.len = 4`, `set_data_length` 可保持 256）断言 `payload->get_data_length() == 4` 与 `rsp->cmd == CMD_READ`（或 `CMD_WRITE`）。
2. `P5 AC-1: spy 逐字段 + 256B 正控`：装配 `SpyCacheLeaf` 经壳，分别以 `len=8 / len=4`、`CMD_WRITE / CMD_READ` 发请求，断言 `last_address`、`last_size == len`、`last_is_write`、`last_data`（`L=4` 时高 4 字节 0）、`last_payload_len == len`；测试注释列明 4 个变异（删 address / 删 size / `is_write` 恒 true / 删 data）各令哪条断言红。
3. `P5 AC-2: 业务校验负例`：用 `submitExternalRequest` 发 `cmd` invalid / `static_cast<CmdType>(99)` / `len=0` / `len=9` / `len=6, cap=4`（`pkt->payload->set_data_length(4)`）；`REQUIRE_THROWS_AS(shell->tick(), TlmUnitBoundaryError)`；`catch (const TlmUnitBoundaryError& e)` 断言 `e.what()` 含 `cmd`/`len`/`capacity` 对应 needle 与 `shell->unitName()`；记录 `TransactionTracker::instance().next_issued()` 前后相等；随后投一笔合法请求仍能收到响应。
4. `P5 AC-2: 既有结构错误优先级`：用 `TlmUnitPacketShell` 发 `pkt->type = PKT_CREDIT_RETURN`、错误方向（`PKT_RESP`）、strict `handle==0`、`flags != 0` 等（若构造需要）断言异常消息为既有文案且不含 `cmd`/`len`/`capacity`；响应状态：`SpyCacheLeaf` 设 `error_code_to_return = 1` 断言响应 `get_response_status() == TLM_GENERIC_ERROR_RESPONSE`，`CacheTLM` 断言 `TLM_OK_RESPONSE`。

- [x] **Step 2: Run test to verify it fails**

Run: `./build.sh --jobs 4` → `./build/bin/cpptlm_tests "[tlm_unit][leaf-shell][ac1]" -r compact` 与 `... "[ac2]" -r compact`
Expected: FAIL — 壳未映射 payload（地址/数据为 0）；`cmd` 未还原；`len=0` 不抛。

- [x] **Step 3: Write minimal implementation（壳侧 helper + `tick()` 改动）**

在 `src/core/tlm_unit_packet_shell.cc` 匿名命名空间加（小端读写显式移位）：

```cpp
uint64_t read_le_bytes(const uint8_t* p, uint16_t n) {
    uint64_t v = 0;
    for (uint16_t i = 0; i < n; ++i) v |= static_cast<uint64_t>(p[i]) << (8u * i);
    return v;
}
void write_le_bytes(uint8_t* p, uint16_t n, uint64_t v) {
    for (uint16_t i = 0; i < n; ++i) p[i] = static_cast<uint8_t>((v >> (8u * i)) & 0xFFu);
}

void validate_shell_business(const Packet& pkt, const tlm_unit::TxnBlock& block,
                             const std::string& unit_name) {
    using tlm_unit::CmdType;
    const CmdType cmd = pkt.cmd;
    if (cmd != tlm_unit::CMD_READ && cmd != tlm_unit::CMD_WRITE) {
        throw TlmUnitBoundaryError(unit_name, "请求解码：cmd 非法（仅支持 CMD_READ/CMD_WRITE）");
    }
    const uint16_t len = block.len;
    if (len == 0 || len > 8) {
        throw TlmUnitBoundaryError(unit_name, "请求解码：len 越界（要求 1 <= len <= 8）");
    }
    if (len > pkt.payload->get_data_length()) {
        throw TlmUnitBoundaryError(unit_name, "请求解码：len 超过 payload capacity");
    }
}

void fill_cache_req_bundle(const Packet& pkt, const tlm_unit::TxnBlock& block,
                           bundles::CacheReqBundle& bundle) {
    bundle.address.write(pkt.payload->get_address());
    bundle.size.write(block.len);
    bundle.is_write.write(pkt.cmd == tlm_unit::CMD_WRITE);
    bundle.data.write(read_le_bytes(pkt.payload->get_data_ptr(), block.len));
}
```

`encode_shell_request(block, bundle, unitName())` 后调用 `fill_cache_req_bundle(pkt, block, bundle)`；
`fill_cache_resp_packet(rsp, bundle, len, unit_name)`：`rsp.payload->set_data_length(len)` 后 `write_le_bytes(rsp.payload->get_data_ptr(), len, bundle.data.read())`、`rsp.payload->set_response_status(bundle.error_code.read() == 0 ? TLM_OK_RESPONSE : TLM_GENERIC_ERROR_RESPONSE)`。

`tick()` 第①段按 design §2.2 顺序改写：结构守卫（`is_transaction_type(pkt->type) && pkt->isRequest() && pkt->payload != nullptr` + `get_txn_block` 的 `handle`/`type_id` 条件）→ 结构不成立直接 `decode_external_request` → `outstanding_.request_awaiting()` 预检（放在 decode 前）→ `validate_shell_business` → `decode_external_request` → `encode_shell_request` + `fill_cache_req_bundle` → `outstanding_.begin(block, pkt->cmd, unitName())` → `req_out_ad_.write(bundle)` + `send`（失败 `abort_request()` + throw）。响应第③段按 design §2.4：局部 `PacketReleaseGuard`，`complete_from_leaf` 后取 `cmd = outstanding_.last_completed_cmd()`，`fill_cache_resp_packet`，`encode_external_response(*rsp, block, cmd)`，`rsp_guard.p = nullptr` 后 `rsp_out_->send(rsp)`。

- [x] **Step 4: Run test to verify it passes**

Run: `./build.sh --jobs 4 && ./build/bin/cpptlm_tests "[tlm_unit][leaf-shell]" -r compact`
Expected: PASS（AC-1 / AC-2 业务面通过；后续 AC 任务用例可继续加）。

- [x] **Step 5: Defer commit**

同 Task 1 Step 5。

---

### Task 3: 单在途预检（decode 前）+ 延迟叶 + 拍数显式断言（AC-5）

**Files:**
- Modify: `src/core/tlm_unit_packet_shell.cc`（预检顺序已在 Task 2 写死；本任务确保不残留账本）
- Test: `test/test_tlm_unit_leaf_shell_pilot.cc`（延迟响应叶 + `DelayedRespLeaf` 用例）

- [x] **Step 1: Write the failing test（同拍 `ticks == 1` + 跨拍第二笔在途被拒）**

加 `DelayedRespLeaf` 夹具（首拍只记录请求不写 `resp_out_`；第二拍才写响应；同上 `ChStreamModuleBase` + `req_in`/`resp_out` + 注册 adapter）。用例：
- 同拍：真实 `CacheTLM` 经壳，`submitExternalRequest` 后循环 `shell->tick()` 直到 `peer_rsp_in.hasResponse()` 或上限，统计 `ticks`，断言 `REQUIRE(ticks == 1)`。
- 跨拍：延迟叶装配壳；发第一笔 `pkt1`，`shell->tick()` 一次（进入 REQ awaiting）；记录 `const uint64_t wm = TransactionTracker::instance().next_issued();` 与池 `usage_before = PacketPool::get().current_usage()`；发第二笔 `pkt2`，`REQUIRE_THROWS_AS(shell->tick(), TlmUnitBoundaryError)` 且 `what()` 含 `"单 outstanding"`；断言 `TransactionTracker::instance().next_issued() == wm`、池 `current_usage()` 未增加（`pkt2` 已释放）；再 `shell->tick()` 让延迟叶回响应，断言 `peer_rsp_in.hasResponse()` 为 true（第一笔未丢）。

- [x] **Step 2: Run test to verify it fails**

Run: `./build/bin/cpptlm_tests "[tlm_unit][leaf-shell][ac5]" -r compact`
Expected: FAIL（若 Task 2 已放预检在 decode 前，可能仅延迟叶夹具/拍数断言未过；若预检尚未前移则 `next_issued()` 推进导致红）。

- [x] **Step 3: Write minimal implementation**

若 Task 2 尚未按 design §2.2 第 3 步前移，则移动 `outstanding_.request_awaiting()` 预检至 `decode_external_request` 前（`what()` 保持「单 outstanding 违例：同一配对通道（REQ）上多笔在途（ADR-X.18 D5）」）；确认 `pkt` 由 `PacketReleaseGuard` 释放。无需改 header 公共 API。

- [x] **Step 4: Run test to verify it passes**

Run: `./build/bin/cpptlm_tests "[tlm_unit][leaf-shell][ac5]" -r compact`
Expected: PASS。

- [x] **Step 5: Defer commit**

同 Task 1 Step 5。

---

### Task 4: 声明期「Bundle 不越壳」守卫（AC-3）

**Files:**
- Modify: `src/core/module_factory.cc`（Step 4.5 后、Step 5/6 前：扫描本层 `TlmUnit` 的 `outputs`/`inputs`，角色无关解析）
- Test: `test/test_tlm_unit_leaf_shell_pilot.cc`（负例：`mem.req_out` + 未引用 `connections: []`；`nullptr` 未解析路径；正控：`ExposeShellUnit` 等既有用例回归）

- [x] **Step 1: Write the failing test（声明期负例 + 空 `connections` 也拒 + 正控）**

用例：
- 内联 JSON：`{shell:{type:"TlmUnitPacketShell", modules:[{name:"mem", type:"MemoryTLM", params:{capacity_gb:1}}], outputs:[{internal:"mem.req_out", external:"req_out"}]}}`，`connections: []`；`run_factory(cfg)` 断言 `!ok`，stderr 含 `TlmUnit`、`ChStream`、`mem.req_out`。
- `nullptr` 路径：`TlmUnit` 夹具（可用 `ExposeShellUnit` 或新夹具）`outputs: [{internal:"ghost.req_out", external:"X"}]`，`connections: []`；断言 `!ok` 且 stderr 含 `TlmUnit`、`ChStream`、`ghost.req_out`。
- 正控：既有 AC-6 `ExposeShellUnit` `outputs`→`leaf2.pkt_in`（Target）装配成功；`PktShellUnit` / `v22_14` 形态成功（回归直接跑既有 `[tlm_unit][json-assembly]` 标签）。

- [x] **Step 2: Run test to verify it fails**

Run: `./build/bin/cpptlm_tests "[tlm_unit][leaf-shell][ac3]" -r compact`
Expected: FAIL — 当前装配对 `outputs: mem.req_out` 不拒绝（`ok == true`）或错误消息不含新 needle。

- [x] **Step 3: Write minimal implementation**

在 `src/core/module_factory.cc` 的 `instantiateAll` 中 `is_tlm_pkt_port` / `fail_hard` 定义之后、Step 5 之前（约 `:820`–`:1008` 之间，具体锚文以源码为准），**先在函数作用域**定义 `resolve_exposed_any_role` lambda（供声明期与 Step 7c 复用，避免 lambda 局部作用域过期），随后插入声明期扫描：

```cpp
auto resolve_exposed_any_role = [](SimModule* container, const std::string& internal_path) -> SimplePort* {
    if (!container) return nullptr;
    auto* mp = container->getInternalOutputPort(internal_path);
    if (mp) return static_cast<SimplePort*>(mp);
    auto* sp = container->getInternalInputPort(internal_path);
    return sp ? static_cast<SimplePort*>(sp) : nullptr;
};
for (const auto& kv : module_instances) {
    auto* unit = dynamic_cast<TlmUnit*>(kv.second.get());
    if (!unit) continue;
    auto check_exposed = [&](const std::vector<ExposedPortConfig>& cfgs, const char* dir) {
        for (const auto& cfg : cfgs) {
            SimplePort* port = resolve_exposed_any_role(unit, cfg.internal_path);
            if (!port || !is_tlm_pkt_port(port)) {
                fail_hard(std::string("TlmUnit '") + kv.first + "' 的 " + dir +
                          " 不得暴露内部 ChStream 端口（Bundle 不越壳）: internal='" +
                          cfg.internal_path + "' external='" + cfg.external_label + "'");
            }
        }
    };
    check_exposed(unit->getOutputConfigs(), "outputs");
    check_exposed(unit->getInputConfigs(), "inputs");
}
if (connection_failed) return false;
```

（注：`is_tlm_pkt_port` 目前定义在 `fail_hard` 之前，可直接复用；若作用域顺序调整，保持两者位于本段之前。`unit->getInternalOutputPort` 走 `unit` 自身 `internal_factory` 子实例；`ExposeShellUnit` 的 `leaf2.pkt_in` 经 `getInternalInputPort` 命中 `TlmUnitPacketPortTarget` 放行。）

- [x] **Step 4: Run test to verify it passes**

Run: `./build.sh --jobs 4 && ./build/bin/cpptlm_tests "[tlm_unit][leaf-shell][ac3]" -r compact && ./build/bin/cpptlm_tests "[tlm_unit][json-assembly]" -r compact`
Expected: PASS（新负例硬错误、消息含 needle；既有 AC-6 / V22-10 / AC-14 正控全绿）。

- [x] **Step 5: Defer commit**

同 Task 1 Step 5。

---

### Task 5: 连接期 Step 7c 兜底（独立载体 · AC-4）

**Files:**
- Modify: `src/core/module_factory.cc`（Step 7c：`exposed_owner_is_tlm` 判定后，对 owner 为 TlmUnit 且解析端口非 `TlmUnitPacketPort*` 的 exposed 端点 `fail_hard`）
- Test: `test/test_tlm_unit_leaf_shell_pilot.cc`（新夹具：TlmUnit 自身 mirror ChStream + 非 TlmUnit 外层容器 `outputs` + `connections[]`；零误伤正控）

- [x] **Step 1: Write the failing test（非 TlmUnit 外层暴露子 TlmUnit PortManager 的 ChStream 端口）**

夹具（测试内注册）：
- `ChOwnPortTlmUnit : public TlmUnit`：构造时建 `std::make_unique<cpptlm::ChStreamInitiatorPort>(n + ".req_out", eq)` 并 `getPortManager().mirrorExistingDownstreamPort("req_out", ch_out_.get())`；`get_module_type() { return "ChOwnPortTlmUnit"; }`。
- 外层非 TlmUnit 容器（如 `OuterProbe : public SimModule`）以 JSON 配置提供 `modules: [{name:"sub", type:"ChOwnPortTlmUnit"}]` + `outputs: [{internal:"sub.req_out", external:"CO"}]`；顶层 `connections: [{src:"outer.CO", dst:"peer.1"}]`（`peer` 为顶层 ChStream 模块，如 `RouterTLM` + 合法 params，端口索引用数字，参考 Test V22-10 通用拓扑 `peer.1` 形态；必要时改用既有可用顶层 ChStream 类型）。

用例断言 `run_factory(cfg).ok == false`，stderr 含 `TlmUnit` + `CO` / `sub.req_out`（新专属消息），且 **不含** `端口已被绑定`；另加非 TlmUnit 容器 exposed ChStream 正控（既有 `CepMeshInterconnect` 或 V22-10 通用平面用例）仍成功。

- [x] **Step 2: Run test to verify it fails**

Run: `./build/bin/cpptlm_tests "[tlm_unit][leaf-shell][ac4]" -r compact`
Expected: FAIL（当前无新守卫 ⇒ 可能装配成功/走既有通用分支，非新专属消息）。

- [x] **Step 3: Write minimal implementation**

在 Step 7c 连接循环中，`exposed_owner_is_tlm` 定义与 `depth_of` 检查之后、`tlm_pkt_port` / 通用 exposed 分流之前，对 `src_kind`/`dst_kind` 任一 exposed 且 `exposed_owner_is_tlm(...)` 的端点执行：

```cpp
auto check_exposed_owner_ch = [&](int kind, SimModule* container, const std::string& internal_path,
                                  const std::string& exposed_full) -> bool {
    if (kind != 1 || !container || !exposed_owner_is_tlm(kind, container, internal_path)) return true;
    SimplePort* port = nullptr;
    if (auto* mp = container->getInternalOutputPort(internal_path))
        port = static_cast<SimplePort*>(mp);
    else if (auto* sp = container->getInternalInputPort(internal_path))
        port = static_cast<SimplePort*>(sp);
    if (port && !is_tlm_pkt_port(port)) {
        fail_hard("TlmUnit 暴露点不得越壳为 ChStream（Bundle 不越壳）: " + exposed_full +
                  " -> " + internal_path);
        return false;
    }
    return true;
};
if (!check_exposed_owner_ch(src_kind, src_container, src_internal, src_full)) continue;
if (!check_exposed_owner_ch(dst_kind, dst_container, dst_internal, dst_full)) continue;
```

（复用 Task 4 的 `resolve_exposed_any_role`（若定义在函数更早处）或内联同一角色无关解析；⛔ 不支持 `nullptr` 时让既有硬错误 ② 保持原样，仅当 `port != nullptr && !is_tlm_pkt_port(port)` 触发新守卫；`exposed_owner_is_tlm` 不判 container 类型。）

- [x] **Step 4: Run test to verify it passes**

Run: `./build.sh --jobs 4 && ./build/bin/cpptlm_tests "[tlm_unit][leaf-shell][ac4]" -r compact && ./build/bin/cpptlm_tests "[tlm_unit][json-assembly]" -r compact`
Expected: PASS。

- [x] **Step 5: Defer commit**

同 Task 1 Step 5。

---

### Task 6: 试点 E2E、隔离探针与零回归/冻结面检查（AC-6 / AC-7）

**Files:**
- Test: `test/test_tlm_unit_leaf_shell_pilot.cc`（`connections[]` E2E）
- Modify: `test/isolated/tlm_unit_payload_type_probe.cc`（扩展现有隔离探针，已注册 ctest `tlm_unit_payload_type_probe`，无需改 `test/CMakeLists.txt`）
- Verify: 既有夹具 AC-14 / M4-AC3 全绿

- [x] **Step 1: Write the failing test（试点配置 E2E + 隔离未注册 payload_type 负例）**

E2E：读 `configs/tlm_unit_leaf_shell_pilot.json`，在测试内注册一个带 `pkt_out` + `pkt_in` 的 `TlmUnit` 对端夹具（可仿 `PktLeafUnit` 双端口；测试内注册），在内存中向 `cfg["modules"]` 追加 `{"name":"peer","type":"<fixture>"}`，并加 `connections: [{"src":"peer.pkt_out","dst":"shell.req_in"}, {"src":"shell.rsp_out","dst":"peer.pkt_in"}]`；`instantiateAll(cfg)` 成功，经 `peer` 发包 → `shell.tick()` → 响应回到 `peer.pkt_in`（或等价可观测端口；用 `externalRequestIn/Out` 同型端口观测）。
隔离探针：在现有 `test/isolated/tlm_unit_payload_type_probe.cc` 追加一个 shell 路径用例（该探针已只 link `cpptlm_core` 且 ctest 已注册）：构造 `TlmUnitPacketShell shell("shell", &eq)`（构造期注册的 type id 之外取一个未注册 id，如 `0xFF`；断言 `!payload_type_registry::instance().contains_id(0xFF)`），造请求 `PKT_REQ` + `TxnBlock{handle=1, sibling_total=1, type_id=0xFF, len=8}` + `pkt->cmd = tlm_unit::CMD_WRITE`（strict 模式；若用 ingress 子类则 `handle=0` 并接受既有「水位先动」行为），`submitExternalRequest` 后 `shell.tick()` 断言抛 `TlmUnitBoundaryError` 且消息为既有 `payload_type 未注册`（含 `payload_type`）专属消息、不含 `cmd`/`len`/`capacity` 抢报文案；`check(g_fail==0)` 沿用探针既有汇总。

- [x] **Step 2: Run test to verify it fails**

Run: `./build.sh --jobs 4 && ./build/bin/cpptlm_tests "[tlm_unit][leaf-shell][e2e]" -r compact && ./build/bin/cpptlm_tests "[tlm_unit][leaf-shell][ac6]" -r compact`
Expected: FAIL（若 E2E 尚未接入/隔离探针缺失；已有 Task 2-5 实现则 E2E 拼装配可能已通过——此时确认断言不恒真）。

- [x] **Step 3: Write minimal implementation**

补 E2E 用例与隔离探针（扩展既有 `test/isolated/tlm_unit_payload_type_probe.cc`，不改 `test/CMakeLists.txt`）；测试夹具类型不得写进磁盘配置，不污染 `cpptlm_sim --list-types` 取证。

- [x] **Step 4: Run full targeted+regression verification**

Run（逐条）：
```bash
./build.sh --jobs 4
./build/bin/cpptlm_tests "[tlm_unit][leaf-shell]" -r compact
./build/bin/cpptlm_tests "[tlm_unit][json-assembly]" -r compact
./build/bin/cpptlm_tests "[tlm_unit]" -r compact
./build/bin/cpptlm_tests "[pcie]" -r compact
./build/bin/cpptlm_tests "[cep]" -r compact
./build/bin/cpptlm_tests "[dgpu_soc_timing]" -r compact
./build/bin/cpptlm_tests "[simmodule]" -r compact
./build/bin/cpptlm_tests "[chstream]" -r compact
./build/bin/cpptlm_tests "[phase6]" -r compact
./build/bin/cpptlm_sim --list-types --json > /tmp/opencode/list-types.after.json
git diff --exit-code -- <4 frozen headers per ADR-X.22 tlm-unit-frozen-surface> include/abi/cpptlm_emulator.h include/core/tlm_unit_codec.hh
git diff --name-only -- configs/ | sort
```
Expected: 全部 PASS；`list-types` 差集为空（改前先取基线 `.../list-types.before.json`，比较 types 集合）；冻结面与 codec 零 diff；`configs/` 仅两处变更。

- [x] **Step 5: Defer commit**

同 Task 1 Step 5。

---

### Task 7: 契约与文档同步（AC-8）

**Files:**
- Modify: `include/core/AGENTS.md`（`TlmUnitPacketShell` 能力边界「Cache 族 · 单入向 · 单出口 · 非通用壳」）
- Modify: `docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md`（仅头部 `关联 change` / 状态行）
- Modify: `docs/architecture/README.md`（19 行状态）
- Modify: `docs/adr/ADR-X.22*.md`（仅追加 `## Status Update` 段，不改既有决策正文）
- Verify: `openspec/changes/.../specs/tlm-unit-assembly-surface/spec.md`（P1 已落）与 `.openspec.yaml` 在位

- [x] **Step 1: Write the failing check（文档同步断言）**

先用命令确认缺口：
```bash
grep -n "关联 change" docs/architecture/19-tlm-unit-leaf-shell-pilot-design.md || true
grep -n "tlm-unit-leaf-shell" openspec/specs/tlm-unit-assembly-surface/spec.md || true
openspec validate cpptlm-tlm-unit-p5-leaf-shell-pilot --strict
```
Expected: 现状 `openspec validate` valid（P1 已落 delta）；`grep` 显示文档头/ADR-X.22 尚未含本次同步（失败可用人工断言脚本，或在测试中以轻量文档检查断言 needle）。

- [x] **Step 2: Run check to verify it fails（文档缺失项可见）**

人工核对上一步输出（`include/core/AGENTS.md` 未见壳能力边界段；`ADR-X.22` 无 2026-12-18 SU；doc19 头无关联 change；README 19 行仍为「待 planner 立项」）。可以在 `test/test_tlm_unit_leaf_shell_pilot.cc` 添加一个轻量 `TEST_CASE("[tlm_unit][leaf-shell][docs]")` 读 ABS 路径断言字符串在位（可选但推荐）。

- [x] **Step 3: Write minimal implementation（同步文档）**

按 design §5 写入：
- `include/core/AGENTS.md`：能力边界段（Cache 族 · 单入向 · 单出口 · 非通用壳；pilot 约束；`tlm_unit_codec.hh` 零 diff 事实）。
- `docs/architecture/19-...` 头：`> **关联 change**: cpptlm-tlm-unit-p5-leaf-shell-pilot` + 状态（已立项）。
- `docs/architecture/README.md` 19 行：状态同步（已立项 / 待实施）。
- `docs/adr/ADR-X.22*.md`：仅追加 `## Status Update`（日期 2026-12-18；exposed 收窄仅 `TlmUnitPacketPort*`（含未引用声明）+ 两落点；`size == len` 试点口径；`type_id` 仅查注册不辨布局；引用 change / doc19 / review 记录）。**不改既有决策正文**。

- [x] **Step 4: Run verification**

```bash
openspec validate cpptlm-tlm-unit-p5-leaf-shell-pilot --strict
bash scripts/test/docs_sync_check.sh --strict
python3 scripts/test/agents_md_lint.py
./scripts/build/format.sh --check
```
Expected: 全部通过（若 `format.sh --check` 仅因我方文件导致失败则格式化对应文件后复跑）。

- [x] **Step 5: Defer commit**

按仓库约定，execute 阶段不逐任务 commit；所有变更将在 archive 阶段统一提交。如需在 execute 阶段逐任务 commit（不推荐），可设置 `COMMIT_IN_EXECUTE=yes`。

---

## Self-Review

- **Spec 覆盖**：AC-1→Task 2；AC-2→Task 2/3/6（隔离探针）；AC-3→Task 4；AC-4→Task 5；AC-5→Task 3；AC-6→Task 1/6；AC-7→Task 6；AC-8→Task 7。`tlm-unit-leaf-shell` 8 个 scenario 均有对应 task。
- **占位符**：无 TBD/TODO；所有测试/实现步骤给出具体断言/shape 或明确命令。
- **类型一致性**：`TxnBlock.len` 为 `uint16_t`、`CacheReqBundle.size` 为 `ch_uint<8>`（`L≤8` 在写入 `size` 前已校验）；`Packet::cmd` 为 `CmdType`；`CacheRespBundle.data` 低字节小端写回；`Resolve exposed` 使用 `getInternalOutputPort`/`getInternalInputPort` 两路。
- **假绿防护**：Task 2 spy 逐字段变异 + 256B 正控；Task 4 空 `connections` 负例 + `nullptr`；Task 5 非 TlmUnit 外层载体避开声明期短路；Task 6 隔离探针避开 A-7 顺序依赖；Task 7 文档 needle 可机判。
