# Design: cpptlm-tlm-unit-nested-port-error-path

## 1. 目的、依据与边界

修复 D1：嵌套 `TlmUnit` 的**端口层**边界错误（`TlmUnitPacketPortInitiator` / `TlmUnitPacketPortTarget` 的 `send(nullptr)` 与发送失败）在构造期缓存 `unit_name_` 快照（父链尚未建立）⇒ 只报局部名、丢父链，与 `tlm_unit_error.hh:18-19` 参数契约（`@param unit_name 违例单元名（装配路径）`）及 `tlm-unit-kernel` spec 的同一消息模板不一致。修复使端口层错误名**动态**取装配路径（`owner_->getStableId()`），`owner_ == nullptr` 时保留 `unit_name_` fallback。

- 需求真源：`.rddf/improvements/cpptlm-tlm-unit-nested-port-error-path.md`（5 段 + AC-1~AC-5；metis 1 轮已回填）。
- 跟踪：`objective-tlm-unit-audit-closeout`（`.rddf/roadmap/objectives/obj-tlm-unit-audit-closeout.md` §5 row 2 / §9.2 G1）。
- 契约真源：`include/core/tlm_unit_error.hh:18-22`（参数契约 + 模板）· `openspec/specs/tlm-unit-kernel/spec.md:49-53`（`Requirement: tlm-unit-boundary-fail-loud`）· `docs/adr/ADR-X.20`（D2 fail-loud）· `ADR-X.21`（D6 发送失败 fail-loud）。
- 语义定位：**既有契约的回归对齐**，不改任何 capability 语义（`.openspec.yaml::skip_specs: true`）；⛔ 非 `design_drift`。

**变更面**：

| 类型 | 路径 | 说明 |
|---|---|---|
| change 载体 | `openspec/changes/cpptlm-tlm-unit-nested-port-error-path/{proposal.md,design.md,tasks.md,.openspec.yaml}` | P0/P1 生成/撰写 |
| 生产头 | `include/core/tlm_unit_packet_port.hh` | 两端口类私有 `errorUnitName()` + 4 处错误取名点 + 头注释 |
| 生产头（仅注释） | `include/poc/poc_unit.hh:187-188` | 失效偏差注释同步（不改 ctor / 成员） |
| 测试 | `test/test_tlm_unit_packet_plane.cc` | 新增嵌套端口错误负例（`[tlm_unit][packet-plane]`；选此文件因端口层用例同族且当前 format 已绿） |

**Out of Scope（⛔ 不碰）**：`openspec/specs/**` · `docs/**` · `include/core/tlm_unit.hh`（不改 `unitName()`）· `tlm_unit_error.hh` · `tlm_unit_codec.hh` 身份语义 · 冻结面 4 头 / 23 ABI / `TxnBlock` 8 字段 / `--list-types` 65 · 其它测试文件 · `send()` 去重（backlog）。

---

## 2. D1 修复方案

### 2.1 名称解析（私有 helper，⛔ 不改公共 API）

两个端口类各自新增**私有**成员函数（不引入共享基类 / 新 header / `std::function`；`public:` / `protected:` 段零改动）：

```cpp
std::string errorUnitName() const {
    return owner_ != nullptr ? owner_->getStableId() : unit_name_;
}
```

- `SimObject::getStableId()`（`include/core/sim_object.hh:247-256`）是既有 const 成员：根→叶以 `.` 连接，与 `TlmUnit::unitName()`（`tlm_unit.hh:65-71`）当前同口径。**本 change 不统一两处实现**，只在端口头注释写明同口径关系（留待后续另案）。
- `owner_ != nullptr` ⇒ 以 `owner_->getStableId()` 为准（`unit_name_` 被忽略）；`unit_name_` **仅** `owner_ == nullptr` 时 fallback。
- `owner_` 语义：端口所属装配对象（生产/夹具点均传 `this`）；`owner_` 只允许在 `send()` 错误分支被解引用（`clearPending()` / `do_reset()` / 析构路径不解析）。
- **不缓存解析结果**（不得新增成员缓存 —— re-parent 后会过期）；只在抛错时刻临时取值。
- 头注释写明上述优先级与「`unit_name_` 仅 fallback」。

### 2.2 四处错误取名点 + 仅失败分支解析

`tlm_unit_packet_port.hh` 端口层 `TlmUnitBoundaryError` 取名点（两端口类各 2 处）：

| 位置（旧行号） | 旧写法 | 新写法 |
|---|---|---|
| Initiator `send()` 入口 | `throw TlmUnitBoundaryError(unit_name_, "send(nullptr)")` | `throw TlmUnitBoundaryError(errorUnitName(), "send(nullptr)")` |
| Initiator `send()` 失败 | `tlm_unit::check_send_result(ok, unit_name_)`（成功路径也会调） | `if (!ok) tlm_unit::check_send_result(false, errorUnitName());`（成功路径零解析/零分配） |
| Target `send()` 入口 | 同上 | 同上 |
| Target `send()` 失败 | 同上 | 同上 |

- `check_send_result` 签名不变（仍是 `(bool, const std::string&)`）；失败文案不变（`send 失败（事务不得在链路上静默消失）`）。
- ⛔ 不改 `TlmUnitBoundaryError` 构造/字段、不改 `tlm_unit_error.hh`、不改 codec。

### 2.3 「无第二处」grep 核对（证据）

- `grep -n 'unit_name_' include/core/tlm_unit_packet_port.hh` → 仅构造参数/成员声明/`errorUnitName()` 的 fallback 分支；
- `grep -rn 'TlmUnitBoundaryError(' include/core/tlm_unit.hh` → 全部调 `unitName()`（动态，`:65-71`）；
- `include/core/tlm_unit_codec.hh` 由调用方传名，生产调用点（`tlm_unit.hh` / `tlm_unit_packet_port.hh`）均动态取名；
- `include/poc/poc_unit.hh` 端口构造传 `unitName()` 作 fallback，`owner = this` ⇒ 经动态解析收敛。

### 2.4 偏差注释同步（`include/poc/poc_unit.hh:187-188`）

旧注释称「`unit_name` 构造期冻结 ⇒ 嵌套单元的边界错误消息丢父链（已登记偏差，见 handoff §11#3）」——本修复后为假。改为说明：端口 `owner = this` ⇒ 端口层错误名动态取 owner 装配路径，**不丢父链**；`unit_name` 仅为 `owner == nullptr` fallback。⛔ 不改 ctor 参数 / 成员 / 行为。历史记录（handoff §11#3 / `.rddf/reviews/cpptlm-tlm-unit-core-consolidation-verify.md:150`）不改写。

---

## 3. 测试设计（`test/test_tlm_unit_packet_plane.cc`）

新增夹具（测试文件内匿名命名空间，沿用既有最小写法，不新建框架）：

```cpp
class NestedPortProbeUnit : public TlmUnit {
    // ctor 直接构造 out_(Initiator, PacketDirection::Request) / in_(Target)
    // owner = this，unit_name 参数 = unitName()（装配期快照 —— 即被修复对象）
};
```

| 用例 | 覆盖 |
|---|---|
| `NESTED-PORT-01`（AC-1） | `box.add_child(&inner)` 前后断言 `inner.unitName() == "inner"` / `"box.inner"`（夹具前提）；两端口类 × `send(nullptr)`（精确 `what() == "[TlmUnit:box.inner] send(nullptr)"` + `unitName() == "box.inner"`）× 发送失败（未绑定 ⇒ `what()` 含 `send 失败（事务不得在链路上静默消失）` + `unitName() == "box.inner"`）；`PacketPool` 基线归位；顶层无父单元（正向配套）错误名 == 本地名 |
| `NESTED-PORT-02`（AC-2） | 同名嵌套 `dup` 挂 `p1` / `p2` ⇒ 端口错误名 `p1.dup` / `p2.dup` 不等；`owner == nullptr` fallback 精确 `"[TlmUnit:u] send(nullptr)"` / `unitName() == "u"`（Initiator + Target）；深度 ≥2 `r.a.b` 断言 |

---

## 4. 红 → 绿证据（AC-3；builder 记录，verify 报告复核）

**TDD 顺序**：先加测试（Task 1）→ 构建并实跑（**必红**，记录命令 + 失败断言原文）→ 改 `tlm_unit_packet_port.hh`（Task 2）→ 构建并实跑（绿）。

- **修复前（红）**：`./build/bin/cpptlm_tests "[nested-port-error]" -r compact`（2026-12-23，worktree，修复前代码）：
  ```
  test/test_tlm_unit_packet_plane.cc:913: failed: e1.unitName() == "box.inner" for: "inner" == "box.inner"
  test/test_tlm_unit_packet_plane.cc:972: failed: ea.unitName() == "p1.dup" for: "dup" == "p1.dup"
  test cases: 2 | 2 failed
  assertions: 6 | 4 passed | 2 failed
  ```
  （实得 `[TlmUnit:inner]` / `unitName()=="inner"`、`"dup"` —— 证明负例在旧实现下必红）
- **修复后（绿）**：`./build/bin/cpptlm_tests "[nested-port-error]" -r compact` → `All tests passed (29 assertions in 2 test cases)`；`./build/bin/cpptlm_tests "[tlm_unit]" -r compact` → `All tests passed (2771 assertions in 274 test cases)`。

**builder 门禁实跑摘要**（2026-12-23，worktree，Release）：

- `[pcie]` → `36777 assertions / 453 cases` 全绿；`[cep]` → `14414 assertions / 666 cases` 全绿（先补 gitignored `openspec/changes/archive/` 副本 —— worktree 缺该忽略目录，非本次引入）；`[dgpu_soc_timing]` → `12024 / 37` 全绿；`[simmodule],[chstream],[phase6]` → `443 / 102` 全绿。
- `--list-types --json` count = 65；冻结面 4 头 / 23 ABI / `TxnBlock` 8 字段 / codec 身份语义零 diff（diff 仅本 change 白名单文件）。
- 文档三闸（`docs_index_consistency_check.sh` / `docs_sync_check.sh --strict` / `markdown_link_check.sh --strict`）rc=0。
- format：`./scripts/build/format.sh --check 2>&1 | grep '✗' | grep tlm_unit` 仅剩 CL-3 既有的 3 红（`consistency.cc` / `port_helper.cc` / `poc_verification.cc`）；本次新增代码已 `clang-format -style=file -i`，`test/test_tlm_unit_packet_plane.cc` 无新红。
- Debug+ASan（按 CL-1 先例：主仓 `build-asan` 临时同步本次 3 文件 → 增量构建 → 跑 → 已恢复主仓文件）：
  `ASAN_OPTIONS=detect_leaks=1 ./build-asan/bin/cpptlm_tests "~[vram_ctrl]" -r compact` →
  `All tests passed (889069 assertions in 2851 test cases)`；`ERROR: AddressSanitizer` = 0；`port_manager.hh` 帧 = 0；`SUMMARY: AddressSanitizer: 261066 byte(s) leaked in 1667 allocation(s)` = 既有基线（rc=1 仅基线 LSan 汇总）。
- diff 白名单核对：`git diff --name-status <base>..HEAD` 仅 change 载体 + `include/core/tlm_unit_packet_port.hh` + `include/poc/poc_unit.hh`（token 比对代码零变）+ `test/test_tlm_unit_packet_plane.cc`；`public:`/`protected:` 声明行零增删（diff 审查）。
- 遗留清扫：新增代码无 TODO / 注释掉代码 / 临时日志 / skip 测试 / 未替换 mock（`grep` 核对）。
- G1 探针（2026-12-23）命令/输出（`box.inner` 旧报 `[TlmUnit:inner]`）与本次红→绿记录一并留档 verify 报告。

---

## 5. 风险与回滚

- 风险：低。`owner_->getStableId()` 仅错误分支调用；`owner_ == nullptr` fallback 保证既有测试（`packet_plane.cc:791/805` 等 owner=nullptr 构造）行为不变；顶层无父单元 `getStableId() == getName() == unitName()`。
- 回滚：单文件（`tlm_unit_packet_port.hh`）diff 回退 + 注释回退；无状态/格式迁移。
