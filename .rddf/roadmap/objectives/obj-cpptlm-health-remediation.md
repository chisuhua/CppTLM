---
id: objective-cpptlm-health-remediation
status: active
created: 2026-12-26
last_revised: 2026-12-26
review_by: 2027-03-26
owner: rdd-planner
priority: P0
manual_deps: []
supersedes: null
kind: objective
phase_refs:
  - phase-12
theme: CppTLM 工程健康度与技术债治理：同步面回归修复 → 机器层强制 → 测试债归位 → 基线归真 → 结构债收敛
---

# objective-cpptlm-health-remediation: CppTLM 工程健康度与技术债治理路径

> **写入权**：rdd-planner（唯一写入方，per ADR-0028 / ADR-0054 D5）。
> **schema**：`_lib/schemas/objective_schema.json` v1（六段骨架 `## 1./2./3./9./10./11.`）。
> **定位**：**修复顺序的唯一真源** —— 9 条 change 的波次归属、串行约束、完成判据与台账。
> **不替代**：诊断证据 = 2026-12-25 全量健康检查（构建 546/546 · ctest 230/237 · pytest 262/262）；
> 提案真源 = `.rddf/improvements/cpptlm-*.md`（9 份 5 段草稿）；执行真源 = `openspec/changes/<name>/`。
> **计数纪律**：ctest 条目数 / warning 数 / 覆盖缺口数一律以**下列取数命令**为准；本文件出现的数字是**快照**（附日期），⛔ 不作为常量引用。

---

## 1. 驱动诊断（Why now）

2026-12-25 全量健康检查的实测结论：**源码侧的代码债极低，债集中在「同步面」与「机器层无强制」**。

### 1.1 已经很好的部分（**不得在治理中被反向劣化**）

| 项 | 实测 | 说明 |
|---|---|---|
| TODO / FIXME / XXX / HACK | **0**（`include/` + `src/`） | 「零债务原则」是真的 |
| 注释掉的死代码块（≥3 行连续） | **0** | 四种代码形状全域扫描 |
| 条件编译密度 | `src/` 仅 2 处 · `include/` 实质分叉 11 处 | 无宏分叉地狱 |
| 编译 | 546/546 目标 · **0 error** | |
| pytest（CI 跑的那套） | **262 passed** | |
| ctest | 230/237（97%） | 7 失败中 5 项属同步面/基线漂移 |
| 评审文化 | 247 份 `.rddf/reviews/` 报告 · 含 oracle→critic 双审与 BLOCKER 闭合表 | |
| 契约闸 | 89 个 shell 闸 + 237 个 ctest 注册 | |
| openspec 提案 KPI | 0/3（226 已归档） | |

### 1.2 真正的债（9 条 change 的依据）

**A. 同步面失真（HEAD 引入 · 回归）**

1. `0de9f4c9`（HEAD）把 `ADR-X.1-transaction-id.md` / `ADR-X.7-transaction-handling.md` 移到 `docs-archived/adr/`，
   但 **8 个活文档共 11 处**引用仍指旧路径。`cep_doc_ref_check` 只抓到 1 处
   （`docs/architecture/07-coherence-exploration-platform.md:434`），其余 10 处漏网
   （`docs/architecture/01-hybrid-architecture-v2.1.md:603` · `docs/adr/ADR-CEP-00A-real-source-anchor-map.md:145` ·
   `docs/adr/ADR-CEP-00-platform-charter-and-governance.md:219` · `ADR-CEP-02:153/:188/:203` ·
   `ADR-CEP-05:160/:257` · `docs/architecture/02-transaction-architecture.md:493` · `docs/architecture/cep/stub-cache-core.md:41`）。
   ⇒ **文档引用语义断言只覆盖 227/769**，其余 537 处仅做存在性检查 ⇒ 这就是漏网的机制。
2. `scripts/test/docs_adr_index_check.sh:188` 硬编码 `docs/adr/ADR-DGPU-01-callback-worker-replaces-detached-threads.md`
   作变异目标，该文件已于 2026-12-24 归档 ⇒ `sed: can't read` ⇒ 自测报「**判据① 无牙**」⇒ **这个闸自己失去了牙齿**。
3. `cpptlm-tlm-unit-retire-poc`（2026-12-24 归档）**无独立验收报告** ⇒ `archive_verify_check` 红。

**B. 机器层无强制**

4. **3 处 `[[deprecated]]` 属性位置写错，被 GCC 静默忽略**（`warning: attribute ignored in declaration`）：
   `include/tlm_legacy/gpu/pcie_endpoint_tlm.h:57`（`PcieEndpointTLM`）· `include/core/coherence_domain.hh:30`
   （`CoherenceDomain`）· `:55`（`DomainRegistry`）。写法 `[[deprecated(...)]] class X` 必须是 `class [[deprecated(...)]] X`。
   ⇒ AGENTS.md 声称的「冻结面」在**语言层零强制**；且这 3 个类**仍在承重**（src 6 处 / test 27 处引用）。
5. **4235 条编译警告，零门禁**（`-Wall -Wextra -Wpedantic` 已开，**未接 `-Werror`**）。其中 **2735 条（65%）来自两处 10 行内的代码**：
   `include/core/stream_adapter_base.hh:70-76`（一个空实现函数的 5 个参数**写了名字没用**）⇒ 1575 条；
   `include/modules_cluster.hh` + `include/modules.hh:36-37` 的 `, true` 逗号表达式 idiom ⇒ 1160 条。
6. **`.rddf/commit-gate.json` 未声明** ⇒ 本仓**所有 commit 从未跑过任何验证命令**（工具层三判据全不设门禁）。

**C. 测试债**

7. **4 个被注释掉的 `TEST_CASE`**（`test/test_phase6_regression.cc:56/:77/:133/:223` —— transaction_id / 分片 /
   ErrorContextExt / 交易+错误集成）** + 1 个 `REQUIRE(true)` 永真占位**（`test/test_packet_pool.cc:167`）
   ⇒ 5 项回归保护已失守。
8. **9 个 SUCCEED-only 空壳测试**（含 `test/test_apu_soc_top.cc:57`「1000 cycles 不崩溃」·
   `test/test_gpu_mesh_noc_tlm.cc:119` 同型）· **6 个环境型 `SKIP()`**（CI 静默 SKIP）· 若干弱断言
   （`test/test_dgpu_board_shell_full_abi.cc:57` 接受 `0/-110/-22` 任一值）。
9. **`cpptlm/tests/` 整目录无人执行** —— `test.sh` 只跑 `cpptlm_config/tests/ test/python/`；该目录里有
   **2 个失败**（`cpptlm/config/topologies.py:44` 的 `from scripts.topology_generator import` 在
   `acda2078` 把脚本迁到 `scripts/topology/` 后失效）⇒ **失败从未被任何 CI/脚本发现**。
10. **3 个 `src/*.cc` 零测试覆盖**：`src/core/plugin_loader.cc`（81 行）· `src/utils/dynamic_loader.cc`（30 行）·
    `src/rtl/hybrid_cache_wrapper.cc`（169 行）。

**D. 基线与治理面**

11. **登记册 §0.1 计数漂移**（`.rddf/roadmap/objectives/obj-cep-platform-remaining.md`）：spec 总数 **152≠151** ·
    非 cep 数 **97≠96** · 已入库归档 change **103≠123** ⇒ `cep_registry_baseline_check` 红。
12. **`cep_spec_strict_check` 红了**：`cep-channel-dependency-gate` req[0] 与 `cep-core-contracts` req[15]
    正文 > 500 字符 ⇒ 基线已红 ⇒ 毒化反查不可归因 ⇒ 闸 exit 2。
13. **`cep_full_green_run_check` 红**：已入库 run 的 `config_sha256` 与磁盘 config 不一致。
14. **AGENTS.md KEY INVARIANTS 自相矛盾**：写「**23 ABI 冻结** · `cpptlm_emulator.h` 零修改」，但实际 ABI 已被
    `cpptlm-abi-secondary-slimming`（2026-09-17 已归档授权）精简到 **15 个函数**；AGENTS.md 自己的 D-AXI 段也写「15 ABI」。
15. **132 条 deferral 欠账没有汇总载体**：`rddf doctor` 只报数不落盘；其 hint 路径
    `docs/audit/deferral-registration-census-2026-12-24.md` 是**工具仓自己的**清单（rdd-workflow 的，108 条、另一个项目）⇒ 指向错位。

**E. 结构债与死代码**

16. **`ModuleFactory::instantiateAll` = 2706 行**（`src/core/module_factory.cc:246`），占所在文件（3055 行）的 **89%**，
    是第 2 名函数的 **6.9 倍**。
17. **2 个零引用头文件**：`include/bundles/dgpu_bundles_tlm.hh`（`Pm4DispatchBundle` / `CtaDescriptorBundle`）·
    `include/tlm_legacy/pcie/pcie_acs_extended_cap.hh`（`install_acs_extended_cap` / `set_acs_bit_enabled`）——
    **全仓 0 处 `#include`**。
18. **`PcieAxiBridgeIP` 未注册**（`include/modules_cluster.hh:74-81` 注释「REMOVED from REGISTER_MODULE」）⇒
    src=1 / test=0 ⇒ **不可实例化的孤儿实现**。
19. **`LwcBusHub`** src=0 / test=2 ⇒ 仅测试可达。
20. **AXI 转换文件名互换**：`src/framework/axi4_signal_to_bundle.cc` 里放的是 `bundle_to_signal()`，
    `src/framework/axi4_bundle_to_signal.cc` 里放的是 `signal_to_bundle()` ⇒ 26 行逐行镜像 + 易误改的命名陷阱。
21. **ns 当 cycle 用**：`src/tlm/gpu/pcie_bar_router_mvp.cc:83`
    `latency_cycles = Doorbell::MIN_LATENCY_NS` ⇒ 当前靠「`cycle_ns=1`」巧合成立，锚点一改就静默错。

### 1.3 为什么现在做

- **HEAD 带着一个红色提交**：`0de9f4c9` 已推前未推（main 领先 `origin/main` 11 commits）⇒ 同步面回归必须先收口，
  否则下一个 commit 就把断链扩散出去。
- **闸正在失去牙齿**：一个闸「无牙」比没有闸更危险（它给假绿）。
- **7 个 ctest 失败已构成 CI 噪音**：3 个是同步面、2 个是基线漂移、1 个是流程缺口、1 个是环境依赖。
- **产出结构失衡**：近 90 天 1733 次提交中 `docs` 772 + `chore` 328 = **63% 是流程/文档**，行数 churn 上
  `openspec/` + `.rddf/` + `docs/` 与 `src/` 之比 ≈ **34 : 1** ⇒ 继续加流程文档的边际收益低于把既有闸修绿。

---

## 2. 目标愿景 + 完成判据

**愿景**：让 CppTLM 的「工程质量」从**文档声明**变成**机器强制** —— 冻结面在语言层生效、警告在 CI 门禁、
回归保护归位、基线数字归真、死代码与结构债有裁决。同时**不劣化已有的好状态**（0 TODO / 0 死代码块 /
低条件编译密度 / 评审文化）。

**DoD（`- [ ]` 复选框；每条给判定者 / 判定证据 / 时点）**：

- [ ] **DoD-1（W1 · 判定者 = C1/C2 的 verifier · 时点 = W1 两 change 归档后）**
      ① `ctest -R 'cep_doc_ref_check|docs_adr_index_check_selftest|archive_verify_check'` **三条全绿**；
      ② 全仓 `docs/adr/ADR-X.1-transaction-id.md` 与 `docs/adr/ADR-X.7-transaction-handling.md` 的**活引用数 = 0**
      （取数：`grep -rn 'docs/adr/ADR-X\.\(1\|7\)' docs/ include/ src/ test/ openspec/specs/ | grep -v docs-archived`）；
      ③ `ctest -R docs_adr_index_check_selftest` 的**变异 3 变红**（即判据① 恢复有牙）；
      ④ `cpptlm-tlm-unit-retire-poc` 有独立验收报告（`.rddf/reviews/cpptlm-tlm-unit-retire-poc-verify.md`，
      含「判据来源」+「判定」+「遗留」三要素且去空白 ≥400 字符）；
      ⑤ **3 处 `[[deprecated]]` 属性生效** —— 取数：全量构建日志中 `-Wattributes` 的
      `attribute ignored in declaration` 命中数 = **0**；且 `PcieEndpointTLM` / `CoherenceDomain` /
      `DomainRegistry` 的**使用点**出现 `-Wdeprecated-declarations` 警告（证明属性真生效）。
- [ ] **DoD-2（W2 · 判定者 = C3/C4/C5/C6 的 verifier · 时点 = W2 四 change 归档后）**
      ① **编译警告总数 ≤ 500**（基线 4235；取数：全量构建日志 `grep -c 'warning:'`），
      且 `-Wunused-parameter` + `-Wunused-value` 两类合计 **≤ 100**（基线 3516）；
      ② CI 的 Release 腿接 `-Werror`（新增 `-Werror=unused-parameter -Werror=unused-value` 起步，逐步扩面），
      取数：`.github/workflows/ci.yml` 的 Build 步骤含 `-Werror` 标志；
      ③ **4 个被注释的 `TEST_CASE` 恢复执行**（`test/test_phase6_regression.cc:56/:77/:133/:223`）+
      `test/test_packet_pool.cc:167` 的 `REQUIRE(true)` 占位替换为**真实断言**；
      ④ **9 个 SUCCEED-only 空壳**中至少 7 个补上**行为断言**（状态 / 计数 / 输出值），其余 2 个经用户裁决改为
      **显式登记的 deferral**（⛔ 不得留 `SUCCEED` 空壳，也不得新建 `.disabled` 测试）；
      ⑤ **6 个环境型 `SKIP()`** 拆为独立标签 + 前置检查（区分「环境不可用」与「功能失败」）⇒ CI 不再静默 SKIP；
      ⑥ **`cpptlm/tests/` 处置落地** —— 或纳入 `test.sh` 的 pytest 调用（且 2 个失败转绿），
      或**整目录退役**（`cpptlm.config` 模块已于 2026-06-17 标记 deprecated）⇒ 二选一，⛔ 不允许「留着但不跑」；
      ⑦ **3 个零覆盖 `.cc` 各有测试**（`plugin_loader` / `dynamic_loader` / `hybrid_cache_wrapper`）；
      ⑧ **2 份超长 CEP Requirement 拆分** ⇒ `ctest -R cep_spec_strict_check` 绿。
- [ ] **DoD-3（W3 · 判定者 = C7/C8/C9 的 verifier · 时点 = W3 三 change 归档后）**
      ① **登记册 §0.1 三计数归真**（spec 151 / 非 cep 96 / 归档 change 123）⇒ `ctest -R cep_registry_baseline_check` 绿；
      ② **`cep_full_green_run_check` 绿**（已入库 run 的 `config_sha256` 与磁盘 config 一致）；
      ③ **`.rddf/commit-gate.json` 已声明且 tracked** ⇒ 后续 commit 触发工具层验证门（取数：文件存在 + `git ls-files` 命中）；
      ④ **AGENTS.md 的「23 ABI 冻结」已改为 15**，且与 D-AXI 段一致（同一文件内零矛盾）；
      ⑤ **132 条 deferral 欠账有汇总载体**（本仓 `docs/audit/` 下的清单，⛔ 不得指向工具仓的另一个项目的清单）；
      ⑥ **2 个零引用头文件已裁决**（删除 or 接线 + 补测，二选一并留判据）；
      ⑦ **`PcieAxiBridgeIP` / `LwcBusHub` 已裁决**（接线 or 标注「非工厂可实例化」+ 守护测试）；
      ⑧ **AXI 文件名与函数名对齐**（消除互换陷阱）；
      ⑨ **`pcie_bar_router_mvp.cc` 的 ns→cycle 换算走统一锚点**（`kSimCycleNs`）⇒ 不再依赖巧合；
      ⑩ **`ModuleFactory::instantiateAll` ≤ 800 行**（基线 2706）且拆分后**全部 ctest 条目仍绿**。
- [ ] **DoD-4（objective 收口 · 判定者 = planner）**
      ① 9 条 change 全部归档或经用户裁决登记 `deferral-rationale`（§11 追加行，含
      `{项, 接受理由, 被否掉的替代方案, 接受人, 到期复核点}` 五字段）；
      ② **残余 ctest 失败仅剩环境依赖项**（`cep_parity_trace_e2e` 需 gem5 `packet_pb2`），
      且该残余**已显式登记**（⛔ 不得靠「反正它要 gem5」沉默放过 ⇒ §11 须有对应行 + 复核点）；
      ③ 阶段状态 `status: completed`，`§11` 台账完整，`review_by` 顺延登记。

**DoD 之间的依赖**：DoD-1 → DoD-2 → DoD-3 → DoD-4 严格串行（W1 → W2 → W3）。
⛔ **不得跨波并行**：W2 的 C3（警告门禁）与 W3 的 C9（拆 `instantiateAll`）会同时改 `src/core/`，
且 C9 会**新增/移动大量符号** ⇒ 并行会让 C3 的 warning 基线失效。

---

## 3. 架构依据

### 3.1 本 objective 的架构定位

**不新增任何架构决策**。9 条 change 全部落在**既有架构的既有边界内**：

| change | 触及的既有真源 | 是否改决策 |
|---|---|---|
| C1 | `docs/adr/ADR-X-SUMMARY.md`（索引）+ `docs/architecture/**`（引用） | ⛔ 否（只改引用路径与闸的变异目标） |
| C2 | `ADR-DGPU-08 §2.3`（ABI 冻结）· `ADR-CEP-07A IC1`（coherence domain 退役） | ⛔ 否（**恢复**声明意图，非新增语义） |
| C3 | `CMakeLists.txt`（`-Wall -Wextra -Wpedantic`）+ `include/modules.hh`（注册宏体系） | ⛔ 否（宏体表达形式等价） |
| C4 | `ADR-X.18 / X.21 / X.22`（TlmUnit 契约）· `openspec/specs/tlm-unit-*` | ⛔ 否（恢复判据覆盖） |
| C5 | `include/core/plugin_loader.hh` · `include/utils/dynamic_loader.hh` · `include/rtl/hybrid_cache_wrapper.hh` | ⛔ 否（纯补测） |
| C6 | `openspec/specs/cep-channel-dependency-gate/spec.md` · `cep-core-contracts/spec.md` | ⛔ 否（**只拆载体形态**，判据口径零变更） |
| C7 | `ADR-commit-verification-gate D3:60` · `obj-cep-platform-remaining.md §0.1` · `AGENTS.md` | ⛔ 否 |
| C8 | `include/modules_cluster.hh`（注册面）· `include/framework/axi4_*.hh` · `include/tlm_legacy/vram_controller_tlm.hh`（`kSimCycleNs` 锚） | ⛔ 否 |
| C9 | `src/core/module_factory.cc`（`Step 0.25~9` 分步标记已存在） | ⛔ 否（按既有 Step 边界切函数） |

### 3.2 必须遵守的既有约束

- **冻结面**：`include/abi/cpptlm_emulator.h`（**15 个 ABI 函数**）· `include/tlm_legacy/gpu/pcie_endpoint_tlm.h`
  的 ABI 语义 ⇒ C2 只改**属性位置**，不改任何函数签名。
- **注册宏体系**（`include/AGENTS.md`）：`REGISTER_OBJECT` / `REGISTER_MODULE` / `REGISTER_CHSTREAM` /
  `REGISTER_ALL` 四套 + 双注册表（`SimObject` vs `SimModule`）⇒ C3 改 `REGISTER_MODULE` 的表达形式时
  **必须保持「`const bool _reg_X = ...` 全局作用域初始化」语义**（C++ 全局作用域禁 expression statement）。
- **零债务原则**（AGENTS.md）：「Phase 完成 = 编译通过 + 测试覆盖 + 文档同步；禁 TODO 残留 / 新建 `.disabled` 测试」
  ⇒ C4 明确 **⛔ 不得用 `.disabled` 处置被注释的测试**。
- **ADR 不可变**（AGENTS.md）：`docs/adr/ADR-X.*.md` 签发后不改 ⇒ C1 只改**引用它的地方**。
- **真源原则**（AGENTS.md）：真源 1 = `docs/architecture/` · 真源 2 = `docs/designs/` · 真源 3 = `docs/adr/`
  ⇒ C1 的引用修正改**引用方**，不改被引用的真源内容。
- **单写者**：`docs/adr/**` 归 architect · `openspec/changes/**` 归 rdd-builder P0 · `.rddf/improvements/**` 归 planner
  ⇒ C6 的 spec 拆分由 **builder change 承载**（走 delta carrier），planner 不手写 main spec。

### 3.3 明确不做的（backlog）

- ⛔ 拆 `include/tlm_legacy/cep/collective_plane_contract.hh` 的 392 / 365 行函数（`parse_canonical_flow_names` /
  `default_untested_registry`）⇒ backlog，登记于 §11。
- ⛔ 收敛 `sharer_tracker.hh` 内 3 份同型实现（EXACT / CONSERVATIVE / HIERARCHICAL）⇒ backlog（**ADR 判定缺失**，
  需先裁决「有意重复 vs 技术债」）。
- ⛔ 收敛 `PcieTlpSerializer` 与 `PcieTlpCodec` 双 TLP 编码器并存 ⇒ backlog（同上，缺 ADR 判定）。
- ⛔ 引入 gem5 checkout 进 CI 以解 `cep_parity_trace_e2e` ⇒ backlog（基础设施决策，超出本仓）。
- ⛔ 重构 `DGpuBoard` 的 4 条同形 MMIO / backdoor 路径 ⇒ 与 C9 同文件面 ⇒ **排在 C9 之后**，且需单独立项。

---

## 9. 目标依赖与 Decision Gate

### 9.1 前置 objective 依赖

`manual_deps: []` —— 本 objective **无前置 objective 依赖**。

⚠️ 与既有 objective 的关系：
- `objective-cep-platform`（已归档 · ⏸ 暂存归档）—— 本 objective 的 C1/C6/C7 会触及它登记的载体
  （`obj-cep-platform-remaining.md` §0.1 计数 · `openspec/specs/cep-*`）⇒ **只改计数与载体形态，不改其决策内容**。
- `objective-tlm-unit-audit-closeout`（completed）—— C4 恢复的 4 个注释回归属 TlmUnit 族
  ⇒ 恢复后须确认不与该 objective 的已归档判据冲突（⛔ 不改其判据，只恢复执行）。
- `objective-tlm-unit-assembly`（completed）—— 同上。

### 9.2 Go / No-Go Decision Gate

| Gate | 触发点 | 判据 | No-Go 处置 |
|---|---|---|---|
| **G1 · C1 立项** | C1 进 rdd-builder P0 | 11 处引用的**真实目标路径**逐条实测存在；`docs_adr_index_check.sh` 的变异目标改为**现存** ADR（不能是刚归档的） | 退回 planner 重算目标清单；⛔ 不得「按文件名猜路径」批量替换 |
| **G2 · C2 立项** | C2 进 rdd-builder P0 | 3 处属性改后**编译仍 0 error**，且 `-Wattributes` 忽略数 = 0；`PcieEndpointTLM` / `CoherenceDomain` / `DomainRegistry` 的**使用点确实产生弃用警告**（否则属性没生效） | 若使用点不产生警告 ⇒ 属性位置修法有误 ⇒ 退回；⛔ 不得「改完就算」 |
| **G3 · C3 立项** | C3 进 rdd-builder P0 | `REGISTER_MODULE` 新表达形式与旧形式**语义等价**（注册表条目数 + 名称集合逐条相等）；`ModuleFactory` 的 `getModuleRegistry()` 在进程内唯一 | 若注册表条目集合不等 ⇒ 形式改动有语义差异 ⇒ 退回 |
| **G4 · C4 立项** | C4 进 rdd-builder P0 | 4 个注释回归对应的**当前 API 契约**已确认（不是照抄注释里的旧签名） | 若 API 已变 ⇒ 该测试**不恢复**而是**按新契约重写** ⇒ 登记为 scope-change |
| **G5 · C5 立项** | C5 进 rdd-builder P0 | `hybrid_cache_wrapper.cc` 依赖 `BUILD_RTL` 宏 ⇒ 未开该宏时该文件不编译 ⇒ 补测须**在对应构建配置下**执行 | 若默认构建不编译该文件 ⇒ 该项**推迟到 PTX-EMU/RTL 腿**，登记 deferral |
| **G6 · C6 立项** | C6 进 rdd-builder P0 | 拆分后 **Requirement 语义逐字不变**（只把散文搬进 scenario）⇒ 有 delta carrier + `openspec validate --strict` 绿 | 若拆分需改判据 ⇒ ⛔ **停**，转 architect |
| **G7 · C7 立项** | C7 进 rdd-builder P0 | `.rddf/commit-gate.json` 的 `verify_commands` **手写**（`init` 生成的裸 `pytest` 会因 `cpptlm/tests/` 而红） | 若用 `init` 默认值 ⇒ 退回 |
| **G8 · C8 立项** | C8 进 rdd-builder P0 | 2 个零引用头的**裁决证据**（无引用 = 实测 `grep -c` = 0，不是推测） | 若任一头实际有引用 ⇒ 从删除清单移出 |
| **G9 · C9 立项** | C9 进 rdd-builder P0 | 拆分**严格按既有 `Step N` 分步标记**切分，不引入新语义；拆分后 `instantiateAll` ≤ 800 行 | 若拆分触及 `Step 7c`（隔离连接阶段）⇒ 该段**单独成 change**（风险最高） |
| **G10 · 本 objective 收口** | §2 的 DoD-4 | 9 条 change 全部归档或已登记 `deferral-rationale`；残余 ctest 失败**仅**环境依赖项且已显式登记 | 转 `deferred` 并登记 `deferral-rationale` |

---

## 10. next_sprint_candidates

**本 sprint 推荐主动作（唯一）**：

- **C1 立项**（`cpptlm-doc-ref-and-gate-repair`）—— 理由：HEAD 带着红色提交（main 领先 `origin/main` 11 commits），
  同步面回归每多留一天就多扩散一天的风险；且它是 G1，能让 3 个 ctest 条目转绿。

**候选（⛔ 不与主动作并进；每个立项前须在 §11 追加 `go-decision` 行，说明它分走的是哪份注意力预算）**：

- **C2 立项**（`cpptlm-deprecation-attribute-enforcement`）—— W1 的第二项，与 C1 文件面不交
  （C1 动 `docs/` + `scripts/test/`，C2 动 `include/`）⇒ 可与 C1 同期起草，但**实施串行**。
- **C3 起草**（`cpptlm-compiler-warning-gate`）—— 依赖 C2 归档（否则 warning 基线会被 C2 改动影响）。
- **C4 起草**（`cpptlm-test-regression-restoration`）—— 与 C3 文件面不交（`test/` vs `include/`+`src/`）。
- **C5 起草**（`cpptlm-src-coverage-gap`）—— 依赖 G5 的构建配置结论。
- **C6 起草**（`cpptlm-cep-spec-requirement-split`）—— 需先确认拆分不触判据（G6）。
- **C7 起草**（`cpptlm-baseline-and-governance-sync`）—— 与 C1 同动 `docs/` ⇒ 排在 C1 之后。
- **C8 起草**（`cpptlm-deadcode-and-naming-clarity`）—— 需先出 3 项裁决（孤儿头 / `PcieAxiBridgeIP` / `LwcBusHub`）。
- **C9 起草**（`cpptlm-module-factory-decomposition`）—— **工程量最大**（2706 行），排在 W3 末位；
  若 C3 已把 `src/core/module_factory.cc` 的 warning 清零，C9 的回归基线更干净。

---

## 11. 跟踪台账（append-only）

> `kind` 取值：`deferral-rationale` / `go-decision` / `sprint-review` / `scope-change` / `adr-amendment`。只追加，不改写旧行。
> 本表的「被否掉的替代方案」列是**强制**的（per ADR-0054 D5）—— 每个 `go-decision` / `deferral-rationale` 必须写清
> 「为什么不选另一条路」。

| Sprint | kind | 内容 | Decision/调整 | 原因 |
|--------|------|------|---------------|------|
| sprint-2026-12 | sprint-review | objective 创建（phase-12 新建，9 change / 3 波） | — | 2026-12-25 全量健康检查暴露：源码侧代码债极低（0 TODO / 0 死代码块），债集中在同步面与机器层无强制 |
| sprint-2026-12 | go-decision | **新建 phase-12「工程健康度与技术债治理」而非占用 phase-11** | 采纳 phase-12 | phase-11 是 **CEP 的保留 id**（`docs/guide/cep-usage.md:79` · `obj-cep-platform.md` §8.2 Replan · `docs/architecture/07-*.md:380` 三处活引用）⇒ 占用会破坏 CEP Replan 语义并使三处活文档失真 |
| sprint-2026-12 | go-decision | **执行序定为 W1 → W2 → W3 严格串行**（C1 → C2 → C3 → C4/C5/C6 → C7 → C8 → C9） | 采纳串行 | C3（`src/` 警告门禁）与 C9（拆 `src/core/module_factory.cc`）会同时改 `src/core/` ⇒ 并行会让 C3 的 warning 基线失效；否决「9 条全并行」 |
| sprint-2026-12 | go-decision | **C6（CEP spec 拆分）只拆载体形态，不改判据口径** | 采纳「形态拆分」 | 否决「放宽 500 字符阈值」与「改闸的判据」：前者把真问题藏起来，后者把机器面摘掉；阈值是 openspec 侧的硬约束 |
| sprint-2026-12 | go-decision | **C2 修属性位置而非删属性或改调用点** | 采纳「位置修正」 | 属性此前被编译器**忽略** ⇒ 修正是**恢复** AGENTS.md 已声明的意图；否决「删掉属性」与「迁移 27 处调用点」（后者工程量巨大且会动冻结面使用点） |
| sprint-2026-12 | deferral-rationale | `cep_parity_trace_e2e` 失败（缺 gem5 `packet_pb2`） | 接受残留，登记复核点 | **理由**：`external/gem5/` 是 gitignored 的外部依赖，本仓 CI 无 gem5 checkout；**被否掉的替代方案**：① 引入 gem5 checkout 进 CI（基础设施决策，超出本仓，否决）② 删该 ctest 条目（否决：会丢一条真判据）；**接受人**：user（待裁决）；**到期复核点**：2027-03-26 |
| sprint-2026-12 | deferral-rationale | 拆 `collective_plane_contract.hh` 的 392/365 行函数 · `sharer_tracker.hh` 3 份同型 · `PcieTlpSerializer`/`PcieTlpCodec` 双编码器并存 · `DGpuBoard` 4 条同形 MMIO 路径 | 全部登记为 backlog，本 objective 不做 | **理由**：前两项缺 ADR「有意重复 vs 技术债」的判定（裁决权不在本仓）；后两项与 C9 同文件面，须排在 C9 之后；**被否掉的替代方案**：并入 C9 一次做完（否决：C9 本身已是 2706 行拆分的独立工程量，叠加会失控）；**接受人**：user（待裁决）；**到期复核点**：2027-03-26 |
| sprint-2026-12 | scope-change | doctor 对 `obj-cep-*.md` 3 份文件报「缺 YAML frontmatter」+ `obj-cep-platform.md` 报「缺 `## 1.`~`## 11.`」 | 登记为**载体格式债**，本 objective **不修** | 这些文件用 `## §1 Background` 编号且无 frontmatter ⇒ 与工具 schema v1 不匹配；**修它们需要 architect/planner 决定「改文件还是改 schema」** ⇒ 属工具/载体决策，不在本 phase 的「不改既有真源」边界内；**被否掉的替代方案**：批量补 frontmatter（否决：会与 architect 正在进行的 ADR 回填撞车）；**到期复核点**：2027-03-26 |
| sprint-2026-12 | deferral-rationale | **`docs/adr/ADR-CEP-*` 的 7 处对已归档 ADR 的旧引用**（`ADR-CEP-00:219` · `ADR-CEP-00A:145` · `ADR-CEP-02:153/:188/:203` · `ADR-CEP-05:160/:257`） | 本仓**不可改** ⇒ 另案（architect / CEP「生成式有效视图」） | **理由**：per `ADR-GOV-01` D1「首版只适用于 `docs/adr/ADR-X*.md`」+「⛔ `ADR-CEP-*` 本版**不适用**：其在 CEP 冻结面 + CEP-00A/07 **行数不变**纪律 + `(file,line,symbol)` 机器锚点之下 ⇒ 继续『不可变 + SU』」+ F-7「`ADR-CEP-*` 全部在 CEP 冻结面 hash 管辖区」⇒ **改这 7 处会破坏 `cep_freeze_check` 的 hash 校验**；**被否掉的替代方案**：① 直接改正文（否决：破坏冻结面 hash ⇒ `cep_freeze_check` 变红）② 走 ADR-GOV-01 Tier 1 事实勘误（否决：该策略明文不适用 `ADR-CEP-*`）③ 在 C1 里一并改（否决：C1 的 AC-1b 要求 `cep_freeze_check` 绿 ⇒ 二者互斥）；**正确路径**：architect 走「生成式有效视图」另案（per ADR-GOV-01 D1 原文指引）或由 CEP 侧统一收敛；**接受人**：user（待裁决）；**到期复核点**：2027-03-26 |
| sprint-2026-12 | scope-change | **C1 的 AC-1 取数口径修正**：`ADR-X\.\(1\|7\)` 前缀式 ⇒ 误命中 `ADR-X.10`/`ADR-X.12`~`ADR-X.25` ⇒ 假命中 **110** 处（真实命中 **4** 处） | 改为**完整文件名**口径（`ADR-X\.1-transaction-id\.md` / `ADR-X\.7-transaction-handling\.md`）+ 拆出 AC-1b（CEP 冻结面）/ AC-1c（历史载体） | 实施前实测发现（2026-12-26）：前缀式把 `ADR-X.1` 当成 `ADR-X.10`+ 的前缀 ⇒ **判据本身会误报** ⇒ 若照原口径执行会把 106 处**正确**的活引用误判为债 ⇒ **判据修正先于实施**（正是 C1 自己 Out-Scope 里写的「⛔ 不得正则盲替换 —— `ADR-X.1` 不是 `ADR-X.10`+ 的前缀」）；同时实测确认 **闸的扫描面（`docs/architecture/**`）恰等于「可改面」** ⇒ `cep_doc_ref_check` 与 CEP 冻结面边界自洽 |
| sprint-2026-12 | deferral-rationale | **已登记 backlog** `cpptlm-arch-doc-proposal-adr-convergence`（2026-12-24 用户裁决：11 份 📋 提案 ADR 移入 `docs-archived/adr/` 后引用面未收敛 · 实测 **36 处** `docs/adr/ADR-DGPU-{01..10}` / `ADR-X.12` 旧路径） | 本 phase **不做**，理由与拆分如下 | **理由**：① 该项含**架构决策**（DGPU-05~09「签发复活 vs 退役」）⇒ 属 **architect** 域，不由 planner/builder 自行拍板；② 36 处跨**两类载体** ⇒ 需逐条分类（活文档 `docs/designs/` `docs/architecture/` `AGENTS.md` `docs/adr/` **应修** vs 历史快照 `docs/archive/` `docs/superpowers/plans/` `.rddf/reviews/` 历史留痕 `.rddf/state/trace/` **⛔ 不得改写**）⇒ 属独立工程量；③ **与 C1 不合并** —— C1 是 HEAD（`0de9f4c9`）引入的 ADR-X.1/X.7 回归（纯路径修正 · 无架构决策 · 可逐条实测），DGPU 批是 **2026-12-24** 另一批（含决策）⇒ 合并会让 C1 的 AC 边界失焦；**被否掉的替代方案**：并入 C1（否决：会把「签发复活 vs 退役」的架构决策偷渡进一个文档同步 change）；**接受人**：user（待裁决）；**到期复核点**：2027-03-26 |
| sprint-2026-12 | scope-change | **C2 的 AC-4 取数口径修正** —— 原口径附「`git diff` 改动行**≤ 6**」 | 改为「**方法签名/实现改动行 = 0**（核心判据，保留）+ 属性位置修正 = **3 行**（每类 1 行）+ 局部抑制包裹行数**另计**（由 AC-6 的逐点裁决记录覆盖）」 | **理由**：**AC-6** 要求**逐点处置** `CoherenceDomain` 的**内部**引用（`DomainRegistry` 的静态存储 / 形参 / 返回类型）⇒ 该类定义外围**必须**包裹 `#pragma GCC diagnostic push/ignored/pop` + 理由注释（+14 行）⇒ 「总 diff 行 ≤ 6」在**处置义务成立**的前提下**不可满足**（理由注释压到最短仍 ≥ 8 行）；而 AC-4 的**语义意图**（「方法签名与实现零 diff」）**完全未被触碰**（实测：`coherence_domain.cc` 整体零 diff · 3 个类的方法签名/实现改动行 = 0）；**被否掉的替代方案**：① 删掉理由注释压到 ≤ 6 行（否决：违反 AC-8「每处抑制必须带理由注释」+ 削弱可追溯性）② 不处置 `CoherenceDomain` 的内部引用（否决：违反 AC-6 + 属性生效后该文件仍产 20 条弃用诊断）③ 撤销属性位置修正（否决：与 go-decision「采纳位置修正」相反 ⇒ 声明意图继续失效）；**接受人**：user（待裁决）；**到期复核点**：2027-03-26 |
| sprint-2026-12 | scope-change | **C2 的冻结面「零 diff」判据形态归一化** —— `include/tlm_legacy/gpu/pcie_endpoint_tlm.h` 的 `[[deprecated]]` **属性位置**修正会使 4 处冻结面判据（`INV-CEP-07-IC5 §②` · `module-factory-seam`「3 个 PCIe frozen headers 零 diff」· `tlm_unit_kernel` 的 A-12 / A-13 / A-12b / X18-V12）误判红 | 冻结面内容比较前先做**形态归一化**（新增 `test/frozen_header_norm.hh`）：容忍「`[[deprecated(ARGS)]` 属性块与 `class`/`struct` 关键字的**相对位置**」这一种形态差异（双向重排 + 空白归一）；**其它任何**内容差异（属性文本 ARGS / 类名 / 签名 / 实现 / 注释 / 尾随空白）**仍逐字比较** ⇒ **判别力不降**（实测：内容改动 / 属性文本变化 / 尾随空格变化 **3 项仍判红**） | **理由**：C2 的 In-Scope 1（3 处属性位置修正 · 台账 go-decision「采纳位置修正」已裁定）**必然**改动该头的内容 ⇒ 若不归一化，4 处判据会把**语义零变更**的写法修正判红 ⇒ 与 ADR-DGPU-08 §2.3「该头不得有 ABI / 签名 / 实现变更」的**实质一致**（改的是属性写法位置，不是加属性）；⚠️ 归一化后「写法形态**回归**」在本判据里不可见 ⇒ 由专设闸 `scripts/test/deprecated_attribute_position_check.sh`（源码文本形态面）+ `scripts/test/deprecated_attribute_effect_check.sh`（编译器行为面）**两闸互补**兜底；**被否掉的替代方案**：① 把该文件移出冻结清单（否决：整个文件失去保护 ⇒ 判别力大幅下降）② 撤销属性位置修正（否决：与 go-decision「采纳位置修正」相反 ⇒ 声明意图继续失效）③ 改 ADR-DGPU-08 §2.3 正文（否决：ADR 不可变，且该条实质未被违反）；**接受人**：user（待裁决）；**到期复核点**：2027-03-26 |
| sprint-2026-12 | scope-change | **C2 的 AC-2 取数口径修正** —— 原口径「全量构建日志中 `-Wdeprecated-declarations` 命中 **> 0** 且覆盖 3 个符号的**使用点**」 | 改为**编译器行为闸**取证：`bash scripts/test/deprecated_attribute_effect_check.sh` rc=0（新增 `scripts/test/deprecated_attribute_effect_probe.cc` —— `-fsyntax-only`、**不进任何构建目标**）⇒ 断言 3 个符号**各自**产生 `-Wdeprecated-declarations` 诊断 且 **0 处** `attribute ignored in declaration` | **理由**：① 处置（**AC-6**）正是本 change 的目的 ⇒「处置后仍有使用点告警」不是判据而是**待消除项**（实测：处置后本次 3 符号诊断 = **0**）；② 原口径与 AC-6 **内在冲突、无法自证**；③ 位置闸（源码**文本形态**面）与行为闸（编译器**实际行为**面）**互补** ⇒ 后者正好覆盖「写法形态对但属性未被采纳」这一盲区（实测：造「属性位置错位」副本 ⇒ **3 条 `attribute ignored` + 0 条弃用诊断** ⇒ 闸判红 ✅）；④ 行为闸**可复现**（处置前的中间构建日志不可复现 ⇒ 仅作辅助留证）；**被否掉的替代方案**：① AC-2 判失败（否决：判据自相矛盾，非实现缺陷）② AC-2 只认处置前日志（否决：临时日志不可复现、CI 无法复跑）③ 撤销使用点处置（否决：直接违反 AC-6 + 团队会要求回退属性修正 ⇒ 声明意图继续失效）；**接受人**：user（待裁决）；**到期复核点**：2027-03-26 |
| sprint-2026-12 | scope-change | **（更正 294 行）C1「闸扫描面 = 可改面」失真表述** | 追加更正（⛔ 不改写旧行）：旧断言「闸扫描面（`docs/architecture/**`）恰等于『可改面』⇒ `cep_doc_ref_check` 与 CEP 冻结面边界自洽」**不成立** | **理由**：`scripts/test/cep_freeze_check.sh` 的 `FROZEN_GLOBS` 含 `docs/architecture/07-coherence-exploration-platform.md` 与 `docs/architecture/cep/*.md`（M1 manifest 同样登记）⇒ `docs/architecture/**` 中存在**同时位于冻结面**的文件，故「扫描面=可改面」为假；C1 当时的 AC-1b/1c 拆分仍正确（冻结面指针不可改正文），但该句自洽性论证错误；**被否掉的替代方案**：改写原行（否决：本表规则“只追加，不改写旧行”）；**接受人**：user（待裁决）；**到期复核点**：2027-03-26 |
| sprint-2026-12 | scope-change | **（更正 293 行）`ADR-CEP-*` 7 处旧引用的处置口径已定** | 由「生成式有效视图另案（ADR-GOV-01 D1 原文指引）」收敛为 **ADR-GOV-02 D5：文末 SU 登记解析**（已落盘） | **理由**：ADR-GOV-02 评估后否决生成式有效视图作主处置（对 7 处过度工程 / 对按名引用无效 / 会造第二套真源视图面）；已对 `ADR-CEP-00/00A/02/05` 追加 4 条 SU（纯指针解析，0 正文改动，0 SHALL 新增）+ 产出 `.rddf/reviews/adr-reference-registry-2026-12-27.tsv`；**冻结面刷新**：4 个 ADR-CEP 文件在 M1 冻结清单内 ⇒ 已以台账 **Entry #589** 授权 + `cep_freeze_check.sh --update --authorized-by "Entry #589"` 刷新 manifest（两步链，provenance 于提交后复核）；**被否掉的替代方案**：维持「另案待定」（否决：指针已实证为伪引）；**接受人**：user（已确认继续）；**到期复核点**：2027-03-26 |
| sprint-2026-12 | scope-change | **（更正 295 行）DGPU 旧引用实测口径** | 「36 处旧路径」修正为**活载体 379 处（by_name 355 + explicit_path 24）+ 历史快照 445 处 = 824 处** | **理由**：原计数仅扫 `docs/adr/ADR-DGPU-xx` 路径形式且漏了代码注释/现役 spec/脚本三类载体；逐条登记见 `.rddf/reviews/adr-reference-registry-2026-12-27.tsv`（含 carrier_kind/disposition/procedure/needs_human）；III 类 445 处按 ADR-GOV-02 D2 ⛔ 不改写；**被否掉的替代方案**：沿用 36 处口径（否决：会导致实施 change 漏收敛）；**接受人**：user（待裁决）；**到期复核点**：2027-03-26 |
| sprint-2026-12 | deferral-rationale | **优先级 3（C4 归档后复验仍红的 3 条 CEP 既存闸债）按台账排期** | 本 objective **不做**（跨 CEP 治理域）；逐条立项/排期如下 | **110 `cep_spec_strict_check`**（rc=2，前置不满足）：`cep-*` 有 2 份 `--strict` rc=1（`cep-channel-dependency-gate` Requirement 正文 > 500 字符）⇒ “毒化不可归因” exit 2；**排期**：随下一次 CEP spec 收敛 change 一并拆超长 Requirement（owner=architect/planner；不单独起 change，绑定 CEP spec 维护窗口）。**167 `cep_registry_baseline_check`**（rc=1）：归档目录计数口径漂移（文档 103 vs 实测 129）；**排期**：与 `cpptlm-worktree-archive-sync`（方案 A 若采纳）同窗处理——archive 纳入跟踪后统一重基线（owner=builder）。**197 `cep_full_green_run_check`**（rc=1）：`config_sha256 与磁盘不一致` ⇒ 基线不绿；**排期**：独立排查 config 漂移源后单条修复（owner=builder；先取证哪份 config sha 漂移）。**被否掉的替代方案**：并入 C4 顺手修（否决：均为 C4 之外既存债，且 110/197 根因未取证到可安全修复的粒度）；**接受人**：user（待裁决）；**到期复核点**：2027-03-26 |
| sprint-2026-12 | scope-change | **197 `cep_full_green_run_check` 根因取证** | 根因定位（不再算「未知漂移」）：`test/cep_e2e_runs.jsonl` 中 `run-20261113-151310-cep-full-green` 的 `config_sha256` 过期 —— 因 `fdad727f`（`include/tlm` → `include/tlm_legacy` 纯路径改名）改动了 `configs/cep_chi_rnf_e2e_a.json` 的 1 行路径（`protocol_instances`）；`simulation_config_sha256` / `metrics_sha256` 仍匹配 | 记：漂移 = **纯路径改名导致**（语义等价），其余两条 sha 仍一致；修复路径 = 重跑 `bash scripts/test/cep_experiment_run.sh --topology --out <新run>` 更新 run 产物 + JSONL 条目（并同步 07 号 / ADR-CEP-19 内对旧 run 路径的引用 —— 二者在 CEP 冻结面 ⇒ 需走层0授权链）⇒ **属独立 change 量级**，不并入本次 | **理由**：改 `config_sha256` 而不重跑 = 伪造证据记录（⛔）；重跑 + 冻结面引用同步 = 独立工程量；**被否掉的替代方案**：① 直接改 JSONL 的 `config_sha256` 为现值（否决：run 的 config 指纹是证据锚，手改即伪造）② 跳过该 ctest（否决：闸的判据有效，问题在样本过期）③ 从 JSONL 删掉该条目（否决：那是 7 处引用链的载体，且 07 号/ADR-CEP-19 仍引用）；**接受人**：user（待裁决）；**到期复核点**：2027-03-26 |
