# verify: `cep-ssp-config-surface` —— SYN-1 实施验收（AC 23/23）

> **验收对象**：change `cep-ssp-config-surface`（objective `obj-cep-ssp-driven-pipeline` §4.3 · 台账 Entry #566 授权）
> **验收时间**：2026-11-29 · **执行角色**：verifier
> **实施 commit 区间**：`aae6cc03`（P2 实施）→ `a057298f`（merge）→ `e0d0d82a`（ctest 注册修正）→ `3830217b`（归档件 + 新 main spec）→ `afde5d54`（清单重生成）→ `a8949f34`（计数/引用回填）→ `602c75cc`（J3 豁免补登记表）
> ⚠️ **本报告只出证据与判决**，⛔ 未修改任何实现代码。

---

## §0 分流判定（为什么走本地验收）

| 条件 | 结果 |
|---|---|
| ① `openspec/changes/<name>/` 存在 + `proposal.md` 有 `## 验收标准` / `## Acceptance` | ⚠️ **change 已归档** ⇒ 目录在 `openspec/changes/archive/2026-11-28-cep-ssp-config-surface/` |
| ② `rdd-verifier` 的发现器命中 | ❌ **不命中**（`_lib/verifier/discovery.py::discover_eligible` 只扫 `openspec/changes/<name>/`，归档件按构造不在范围内）|
| ③ `skill` 可加载 `rdd-verifier` | ✅ |

⇒ 走**本地验收**。判据源 = 归档 proposal 的 `## Acceptance`（**23 条 checkbox**，实测 `sed -n '/^## Acceptance/,$p' … | grep -c '^- \[ \]'` = 23）+ improvement 的同名清单（23 条，逐条一致）。

⚠️ **归档先于验收**（本 change 的执行顺序）：`archive_verify_check` 因此判红（缺独立验收报告）—— 本报告即为该闸的输入；报告落地后基线须 45 → 46。

---

## §1 判据来源（优先级 1 → 4）

1. **用户本次指令**：「进行P2」+ 立项时批准的 5 段设计（23 条 Acceptance）。
2. **归档 `proposal.md` 的 `## Acceptance`**：23 条（与 improvement 逐条一致）。
3. **本 change 的 7 个 commit** 承诺的行为。
4. `ADR-CEP-24`（决策 4 路径 A · SU 第五则 · **SU 第七则**本轮追加）· `ADR-CEP-12` 裁决① · `ADR-CEP-00` 决策 1 · architect 裁决 `SYN-D1`（v2）。

---

## §2 逐条判定（**23/23 PASS** · 每条 ≥1 条工具证据）

| # | AC（摘要） | 判定 | 证据（命令 + 输出摘要）|
|:--:|---|:--:|---|
| **1** | `cep.ssps` **四形态**各有正例；内联**数组** ⇒ 红 | **PASS** | `./build/bin/cpptlm_tests "[cep][ssp][layout]"` ⇒ **19 cases / 71 assertions**；含用例「四形态分发:字符串→文件/目录 · 对象→内联 · 其它 ⇒ SSPCFG-03」与「目录形态:…」正控 |
| **2** | **10 条规则各有按签名红的反例**（⛔ 不断言 rc≠0）| **PASS** | `bash scripts/test/cep_ssp_layout_check.sh` ⇒ **J1 共 16 条 fixture**（覆盖 12 个码），逐条断言输出含 `SSPCFG-xx`；**J6 M1/M2** 证明判据**有牙**（桩替换 ⇒ 本闸必红）|
| **3** | **第 10 条冻结逃逸封堵**（含 `.`/`..` 段 ⇒ 红）| **PASS** | 闸 J1-10「给定根含 '..' 段 ⇒ SSPCFG-10」+ 单测「文件/目录形态:路径含 '.'/'..' ⇒ SSPCFG-10」|
| **4** | 冻结**逐件在册** + **「glob 匹配数 > 0」断言**生效 | **PASS** | manifest：`configs/cep/std/` 在册 **2 件**；`globs` 含 `configs/cep/std/*.json`；闸 **J4** 在影子树清空 `std/` ⇒ 冻结闸报 **`FROZEN_GLOB_EMPTY`**（影子树 · 零仓库污染）|
| **5** | `configs/cep/` **根级 `.json` 计数 == 0** | **PASS** | 闸 J1-02b「根级 .json ⇒ SSPCFG-02」；实仓 `ls configs/cep/*.json` ⇒ 无匹配 |
| **6** | **旧件彻底退场（三条并列）** | **PASS** | ① `test ! -f include/tlm/cep/ssps.json` ⇒ 不存在；② manifest `artifacts` **无该键**（实测 `False`）；③ 非注释 `kDefaultSspsPath` 命中 **0**（3 处均为**历史说明注释**）|
| **7** | **零残留**（代码域内旧路径字面量 = 0）| **PASS** | 闸 **J3**：豁免清单 = {注释行 · 判据自身 · 死路径登记表}，其余**承重位置命中 = 0**（手工复核同结果）|
| **8** | **迁移不比现状退化**（std 冻结件数 ≥ 旧件承载的 SSP 数 · 逐件在册）| **PASS** | 旧件承载 **2** 个 SSP（`mesif_ssp` / `tilelink_cap_ssp`）· `std/` 在册 **2 件** ⇒ **2 ≥ 2** 且逐件在 `artifacts` |
| **9** | **三态语义**（显式目录不存在 ⇒ 红 · 显式 0 个 ⇒ 红 · 缺省不可读 ⇒ 不阻断）| **PASS** | 源码：`instance_assembly_loader.hh:152-158`（`root_missing` ⇒ `ssps_unavailable`；否则 `source_error`）；单测「目录形态:缺 std/ ⇒ SSPCFG-01」「空 std/ ⇒ SSPCFG-01」+ 缺省形态由 `resolve_value` 的 `SSPCFG-12` 与 `root_missing` 分叉 |
| **10** | `user/` 缺失 = 合法；`std/` 缺失或为空 = 红 | **PASS** | 单测「user/ 为空 ⇒ 合法（0 个用户协议）」+「缺 std/ ⇒ SSPCFG-01」；实仓 `user/` 仅 `.gitkeep` ⇒ `cep_ssp_check` 绿（fresh clone 不全红）|
| **11** | `cep.ssps` **类型非法** ⇒ `source_error` | **PASS** | 单测「内联形态:对象可解析 · 数组/数字/布尔/null ⇒ SSPCFG-03」；`resolve_value` 末支 `SSPCFG-03` |
| **12** | **跨文件 `id` 重复** ⇒ 签名红（新码 `SSPCFG-09`，⛔ 不复用 `E2`）| **PASS** | 闸 J1-09 + 单测「跨文件 id 重复 ⇒ SSPCFG-09」；码族表 `all_codes()` 断言 12 码互不重复且 `code_of("E2")` 为空 |
| **13** | **红因不失真**（显式失败 ⇒ `source_error`）| **PASS** | 源码 `:152`（`!cep.contains("ssps") && surf.root_missing` ⇒ 不阻断；否则红）+ 单测「显式不可读 ⇒ SSPCFG-12 + source_error」|
| **14** | **用户面不污染既有闸** | **PASS** | 闸 **J5**：`configs/cep/user/` 放畸形 json ⇒ `config_type_registration_check.sh` **仍绿**；该闸排除表已含 `configs/cep/user`（同 `param_rules` 先例）|
| **15** | **规则 8 边界枚举**（大小写 / `std` 为文件 / 子目录 / 非 `.json` / 辅助文件白名单）| **PASS** | 闸 J1-06（含 `.JSON`）· J1-11（子目录）· J1-02a（其它子目录）；辅助文件白名单 `{".gitkeep","README.md"}` **仅** `user/`（`std/` 下非 `.json` ⇒ `SSPCFG-06`）|
| **16** | **仓外根可用**（containment 只在给定根内）| **PASS** | 源码：`resolve_dir` 的 realpath 两侧比较（`is_within(root, canon)`）⇒ 根可是任意**显式给出的**目录（含仓外）；单测「std/ 是 symlink ⇒ SSPCFG-04」证明**根内逃逸**仍红 |
| **17** | **SYN-2 生成物再生成**（G13 绿）| **PASS** | `bash test/test_cep_ssp_gen_topology.sh` ⇒ **17/17**，含 **G13 入库示例与模板一致（未漂移）**；`provenance` 的 `ssp_file` 已指 `configs/cep/std/mesif_ssp.json` |
| **18** | **冻结文本同步**（4 spec + `ADR-CEP-24` append-only SU 重锚）| **PASS** | `openspec/specs/` 内旧路径命中 **1**（= 新 main spec 的**规范条款本身**「旧件 SHALL 物理删除」⇒ 非残留）；`ADR-CEP-24` 含 **「第七则」×1**（V-24-14/15/17 重锚，决策正文未动）；manifest 该 ADR **hash 变更**已由 Entry #566 授权 |
| **19** | **schema 成对重述**（按「族」判）| **PASS** | `include/tlm/cep/AGENTS.md` 铁律 3 + 声明源清单已改「一族」口径；`cep_ssp_check.sh` 判据 4 = 「一个 schema 覆盖一族声明件」+ **每件 schema 字面量一致**（实测 12 项全绿）|
| **20** | **五步链**（Entry 含 C-1b 声明行 → 产物 → `--update` → 清单单独 commit → 无参复验）| **PASS** | 台账 `grep '^- 冻结面移出 `include/tlm/cep/ssps.json`:'` ⇒ **1**；`--update` 输出「新增 3 · **移出 1 [已声明移出]** · hash 变更 5」；`artifact_count` **102 → 104**；无参复验 **rc=0**（104 产物 hash 全一致）|
| **21** | **载体登记** | **PASS** | `ctest -N` 命中 `cep_ssp_layout_check` + `cep_ssp_surface_gate` **共 2**；`scripts/README.md` / `docs/ONBOARDING.md §5.5` 各 1；`configs/AGENTS.md` + `configs/cep/AGENTS.md` + 根 `AGENTS.md`（子目录清单 **19 → 20**）+ `docs/REPO-MAP.md`；`agents_md_lint.py --all --strict` **rc=0** |
| **22** | **零回归（完整闸清单）** | **PASS** | `[cep]` ⇒ **643 cases / 14127 assertions** 全绿；`scripts/test/cep_*.sh` ⇒ **59/59**；`ctest` ⇒ **214/215**（唯一红 = `archive_verify_check`，即本报告要补的输入）；点名：`cep_ssp_check` / `cep_freeze_check`（无参）/ `cep_iag_gate_reconcile_check` / `config_type_registration_check` / `cep_spec_strict_check` / `cep_doc_ref_check` / `test_cep_ssp_gen_topology` 全 **rc=0** |
| **23** | **表述纪律零禁词（可机判）** | **PASS** | 闸 **J7**：只扫产物文件、排除禁令语境行 ⇒ **零禁词** |

---

## §3 边界与错误路径（第 4 步）

| 类 | 证据 |
|---|---|
| **12 个红因码各有用例** | 闸 J1（16 条 fixture 覆盖 01~12）+ 单测 19 cases |
| **内联形态形状不合** | 单测「文件形态:形状不合 ⇒ SSPCFG-12」+ 闸 J1-12c（`{"schema":…}` 无 `ssps`）|
| **symlink（条目 / 子目录）** | 闸 J1-04 / J1-05（目标在声明根**外** ⇒ 不会先命中 `SSPCFG-02`）|
| **空/极端输入** | 空 `ssps` 数组 ⇒ `SSPCFG-01`（std）／合法（user）；空目录 ⇒ `SSPCFG-01`；`[]` 内联 ⇒ `SSPCFG-03` |
| **资源释放** | 测试 fixture `TempTree` 的析构 `remove_all`（含 symlink）；`resolve_*` 无堆分配泄漏面（header-only · 值语义）|
| **并发/时序（TOCTOU）** | 声明于 `design.md` §D-8 R1：⛔ 不保证扫描期间一致，⛔ 不引缓存 |

---

## §4 遗留清扫复核（第 5 步）

| 检查项 | 结果 |
|---|---|
| TODO / FIXME / HACK（本 change 的 5 个代码/测试/闸件）| **0**（闸脚本唯一命中是 `mktemp` 的 `XXXXXX` 模板 ⇒ **假阳**）|
| `.disabled` 文件 | **0** |
| 被 skip 的测试（`[!mayfail]` / `SKIP(`）| **0** |
| 临时调试输出 | **0**（CLI 的 `printf` 是**产物输出**，非调试）|
| tasks 未勾项 | 归档前 `tasks.md` 20 任务；本报告不代改归档件 |
| 冻结面 | `artifact_count` **104** · `globs` **26** · 无参 `rc=0` |
| worktree / 分支 | worktree 已移除（`git worktree list` 仅主仓）；分支 `openspec/cep-ssp-config-surface` 已合入（`a057298f`）|

---

## §5 必须随引用传播的**边界**（⛔ 不得读成「已完整可用」）

1. **「仓外根」≠「任意位置放行」**：containment 的基准是**显式给出的那个根** ⇒ 根内逃逸（`..` / symlink）**仍红**；且仓外文件**不在**冻结集（同 `user/`）。
2. **「std/ = 需授权」只在 `configs/cep/std/` 成立**：冻结 glob 是**字面** `configs/cep/std/*.json` ⇒ 别处的 `std/` 不受冻结保护（用户裁决「允许显式仓外根」的必然代价，已登记）。
3. **本 change 零语义**：⛔ 不交付状态机 / perm 投影（`ssp_interpreter` 职责）· ⛔ 不闭合仿真回环（= **SYN-3**）· ⛔ 零时序（属 S2）。
4. **`kDefaultSspsDir` 仍是 CWD 相对**（规则 4 的既有语义）⇒ 从非仓根运行 ⇒ 缺省形态**不阻断**（`ssps_unavailable`）⇒ `[IAG-09]` 在该 CWD 下**不判**（与迁移前**同构**行为，⛔ 不是新引入）。

---

## §6 失败项与路由

**无失败项。**

⚠️ 一处**流程顺序**登记（⛔ 不是缺陷）：本 change **先归档后验收** ⇒ 验收期间 `archive_verify_check` 为红；
本报告落地后须把 `scripts/test/archive_verify_baseline.txt` **45 → 46**（否则该闸按「扫面 > 基线」报红）。

---

## §7 已用轮次

- 本 change 的 verifier 轮次：**1**（首轮 23/23 PASS，无重试）
- 分流：`rdd-verifier` skill **未启用**（change 已归档 ⇒ 发现器不命中）⇒ 本地验收，**不计** skill 的 3 轮额度

---

## §8 结论

**AC 23/23 PASS** ⇒ `route = closed`（前置：`archive_verify_baseline.txt` 45 → 46）。

**⛔ 表述纪律（交付后仍适用）**：✅ 可说「SSP 声明面**可配置**（四形态 + 10 条布局规则 + 目录化冻结边界 + 零残留迁移）」；
⛔ 不得说「协议语义已验证」「时序已建」「支持任意协议」「即插即用」「本仓是拓扑设计真源」「生成了插件代码」；
⛔ 不得把本 change 读成「已闭合仿真回环」。
