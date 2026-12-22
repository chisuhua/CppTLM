# design — cpptlm-tlm-unit-spec-doc-hygiene（hardening C4）

> **来源**：`.rddf/improvements/cpptlm-tlm-unit-spec-doc-hygiene.md`（母提案 `.rddf/improvements/cpptlm-tlm-unit-hardening.md` I8~I11；D1~D8 已由 user 2026-12-21 按推荐裁决，D2 = ADR-X.25 转 Accepted）· 拆分规格 `.rddf/roadmap/tlm-unit-hardening-change-split.md`。
> **契约真源**：`docs/architecture/20-tlm-unit-design-container-infrastructure.md` §8 · `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md` · `AGENTS.md` §DOC HYGIENE。

## 1. 目标与范围

- **I8**：`tlm-unit-packet-plane` 主 spec 收敛 —— 两条超长 requirement（`tlm-unit-packet-port` 966 字符、`tlm-unit-assembly-cycle-detection` 1082 字符）的细则/边界句移入 scenarios（保留全部 SHALL 语义，逐条比对不删减），requirement 正文 ≤ 500 字符。
- **I9**：`ADR-X.25` Status `Proposed` → `Accepted`（D2 已 user 裁决；核对 `.rddf/reviews/ADR-X.25.md` 指针齐全 + `## Status Update` 记录本次状态转换，`gen_adr_index.py --write` 重生成 `docs/adr/README.md`）；`docs/architecture/15-…:5`、`16-…:5` 状态行与归档现状同步（独立提交，只改状态词）。
- **I10**：13 个 TlmUnit 相关文件 `clang-format -style=file` 独立 format-only commit（`git show --name-only --format= <commit>` 恰为 13 文件）。
- **I11**：`docs/validation/2026-12-20-tlm-unit-v25-verification.md` 只做索引 + 单真源声明；`docs/validation/README.md` 与 `docs/README.md` 计数同步；`include/core/AGENTS.md` 加两份 guide 指针（保持 ≤ 10240 B）。

Out of Scope 见 proposal.md（不改生产代码/测试/冻结面/23 ABI/`TxnBlock`/codec 身份语义；不新增生产注册类型；不改已签批 ADR 决策正文；不清理其余 31 个既有格式债；I12 backlog）。

## 2. 设计决策（落地口径）

| # | 决策 | 落地 |
|---|---|---|
| I8 | change-local delta = 主 spec 收敛的载体 | `openspec/changes/cpptlm-tlm-unit-spec-doc-hygiene/specs/tlm-unit-packet-plane/spec.md` `## MODIFIED Requirements` 包含两条完整 requirement 块（requirement 正文缩短 + scenarios 展开承载被移出的细则；原 scenario 标题不改，仅 PPR-19 的 AND 增补、cycle-detection 新增 PPR-20 承载细则）。归档时 openspec merge 进主 spec ⇒ 归档后 `openspec validate tlm-unit-packet-plane --type spec --strict --json` → valid=true |
| I8 | SHALL 不删减判据 | 逐 requirement 比对 SHALL 子句：原句（去空白/标点后做子串）全部仍出现在新块（requirement 正文 + scenarios）内；允许句内标点/换行重排，不允许删除条款 |
| I8 | failed-spec 集合差集 | 修改前 `openspec validate --specs --strict --json` 得 failed 列表（57 项，含 `tlm-unit-packet-plane`）；归档后复跑，failed 集合应恰为原集合减 `{tlm-unit-packet-plane}`（无新增失败 spec） |
| I9 | ADR-X.25 状态转换 | `docs/adr/ADR-X.25-…` `## Status` 行尾词 `Proposed` → `Accepted` + 追加 `## Status Update`（2026-12-22 · D2 user 裁决；不改 D25-1~D25-7 正文/判据文本）；先核对 `.rddf/reviews/ADR-X.25.md` 存在且含审稿指针，再 `python3 scripts/docs/gen_adr_index.py --write` 重生成 `docs/adr/README.md` |
| I9 | doc15/16 状态行 | doc15 `:5`「P5~P6 规划中」→「P5 已实施并归档（2026-12-20）/ P6 规划中」；doc15 P5 表行状态 `⏸ 规划中（设计已审）` → `✅ 已实施并归档（2026-12-20）`；doc16 `:5` 的 `D6`/`P5/P6` 未完成表述同步为 D6 仅余 Legacy 清退部分、P5 已归档（P6 仍规划中）——只改状态词，不动设计正文；独立提交 |
| I10 | format-only commit | 对 13 个文件逐文件 `clang-format -style=file -i`（仅这 13 文件），`git add` 后独立 commit；判据 = `git show --name-only --format= <commit>` 恰为 13 文件；不改逻辑；不复用整仓 `format.sh --check` 作判据 |
| I11 | validation 索引单真源 | 新文件 `docs/validation/2026-12-20-tlm-unit-v25-verification.md` 只含索引 + 结论口径声明 + 证据真源声明（`.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` 与 doc20 §8），不复制判据/证据全文；`docs/validation/README.md` 加一行；`docs/README.md` validation 计数 18→19 |
| I11 | AGENTS.md 指针 | `include/core/AGENTS.md` 顶部加 `docs/guide/TLM_UNIT_DEVELOPER_GUIDE.md` / `TLM_UNIT_EXAMPLES.md` 指针一行；文件现 10238 B（上限 10240 B）⇒ 同步压缩同文件冗余措辞保持 ≤ 10240 B（不改语义） |

## 3. 具体改动

### 3.1 I8（delta spec；见 `openspec/changes/cpptlm-tlm-unit-spec-doc-hygiene/specs/tlm-unit-packet-plane/spec.md`）

- `tlm-unit-packet-port` 正文 966→389 字符：保留端口族/薄子类/只投递+所有权/唯一入口/标签规则；`send` clone + `check_send_result` + `recvReq/recvResp` 所有权细则移入 PPR-02 的 AND；固定顺序（含 `require_direction`/`handle != 0`/`validate_block` 与三类理由）、`payload_type` 注册集合判定（无哨兵、0..255）、错误消息约束、`TxnBlock` 身份先于 `payload_type` 移入 PPR-19 的 AND。
- `tlm-unit-assembly-cycle-detection` 正文 1082→182 字符：新增 scenario `PPR-20 —— 方向子图 / 节点 / 边 / 按代撤销细部判据` 承载被移出的 SHALL 条款（方向来源与未声明/双标硬错误、端口粒度节点、边来源与 ChStream 排除、hook 自建 pair 纳入、`(owner, generation)` 写入与按代整批撤销、层内提前失败与根级全树收口、边端类型判定与 `classify_endpoint` 复用、命中环输出节点序列与两桶各至多一 witness、纯函数与边表不可变）。

### 3.2 I9

- `docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md`：`## Status` 首行行尾 `Proposed` → `Accepted`（该行已有审稿指针 `.rddf/reviews/ADR-X.25.md`）；文末追加 `## Status Update`（2026-12-22）：触发 = user 2026-12-21 D2 裁决；不改 D25-1~D25-7 / V25-1~V25-18 正文。
- `python3 scripts/docs/gen_adr_index.py --write` → `docs/adr/README.md` X.25 行 `🟢 Proposed` → `✅ Accepted`。
- `docs/architecture/15-tlm-unit-architecture.md:5` 与 `:351`（P5 行状态列）、`docs/architecture/16-tlm-unit-subtopology-system-design.md:5` 状态词同步（只状态词）。

### 3.3 I10

13 文件（相对仓根）：
`src/core/module_factory.cc` · `src/core/tlm_unit_packet_shell.cc` · `test/isolated/tlm_unit_payload_type_probe.cc` ·
`test/test_tlm_unit_blueprint_contract.cc` · `test/test_tlm_unit_blueprint_registry.cc` · `test/test_tlm_unit_directional_cycle.cc` · `test/test_tlm_unit_json_assembly.cc` · `test/test_tlm_unit_kernel.cc` · `test/test_tlm_unit_leaf_shell_pilot.cc` · `test/test_tlm_unit_packet_plane.cc` · `test/test_tlm_unit_poc_topology.cc` · `test/test_tlm_unit_poc_verification.cc` · `test/test_tlm_unit_typical_modules.cc`

### 3.4 I11

- `docs/validation/2026-12-20-tlm-unit-v25-verification.md`：索引 + 单真源声明（证据真源 = `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md`；判据定义 = `docs/architecture/20-…` §8；结论口径：V25-1~V25-18 取证载体以映射表为准，本文不复述）。
- `docs/validation/README.md`：新增「TlmUnit V25 验证」行。
- `docs/README.md`：validation 计数 18 → 19。
- `include/core/AGENTS.md`：顶部加 guide 指针（并压缩冗余措辞保持 ≤ 10240 B）。

### 3.5 不变量

- 不改生产代码/测试逻辑（I10 仅空白/换行）；冻结面 4 头零 diff；`TxnBlock` 8 字段与 `tlm_unit_codec.hh` 身份语义不变；`--list-types` 65；`include/core/AGENTS.md` ≤ 10240 B。
