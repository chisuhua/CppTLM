# `cep-ssp-config-surface` —— 设计（SYN-1）

> **change**：`cep-ssp-config-surface`（objective `obj-cep-ssp-driven-pipeline` §4.3）
> **上游**：`openspec/changes/cep-ssp-config-surface/proposal.md`（P0 从 `.rddf/improvements/cep-ssp-config-surface.md` 派生）· **权威设计输入** = `.rddf/reviews/cep-ssp-pipeline-rulings.md` §① `SYN-D1`（v2）
> **台账**：Entry **#566**（立项授权 · 含 C-1b 移出声明行）· **用户裁决 3 项**（2026-11-28）
> ⛔ 本文件只写**决策与可判形态**；⛔ 不复述 proposal 的 Why / Acceptance（避免双真源）。

---

## §D-1 解析面落点与职责分离

| 面 | 落点 | 职责 | ⛔ 不做 |
|---|---|---|---|
| **文件系统面** | **新增** `include/tlm/cep/ssp_config_surface.hh`（header-only）| 四形态分发 · 10 条规则 · 合并 · 每件来源 provenance · 固定红因码 | ⛔ 不做 SSP **语义**校验（那是 `ssp_loader.hh`）|
| **装配接线面** | 改 `include/tlm/cep/instance_assembly_loader.hh` | 把 `config["cep"]["ssps"]` 接到上面那张面；产出 `source_error` / `ssps_unavailable` 二选一 | ⛔ 不重复实现规则 |
| **语义面** | `include/tlm/cep/ssp_loader.hh`（**不动**）| 文档内 `id` 合法性 / `source` 值域 / `registered_ssp_ids` | ⛔ 不引入 realpath / symlink 依赖 |

**理由**：19 处消费者要的是「**合并后文档**」；把它放在**独立头**里 ⇒ 消费者只依赖一个窄接口，且 `instance_assembly_loader.hh`（"实例装配"）不因 SSP 配置面而职责膨胀。

## §D-2 四形态与三态语义

| 形态 | `cep.ssps` 的取值 | 语义 |
|---|---|---|
| 文件 | 字符串 → **文件** | 单文档 |
| **目录** | 字符串 → **目录** | ⭐ 第四形态：扫 `<dir>/std/*.json` + `<dir>/user/*.json` 并**合并** |
| 内联 | **对象** | 声明文档对象（`{schema, ssps:[...]}`）|
| 缺省 | 键**不存在** | 落默认目录 `configs/cep/` |

⛔ **内联数组 ⇒ 红**（`SSPCFG-03`）：`ssp_loader.hh` 要求 `schema == "cep-ssp-declaration/v1"` 且 `ssps` 非空数组 ⇒ 裸数组无 `schema` 字面量 ⇒ 必红。**四形态的「内联」只指对象**。

**三态语义**（裁定，⛔ 不得混用）：

| 情形 | 判据 | 结果 |
|---|---|---|
| **显式**给路径 / 内联，但**不可读 / 畸形 / 0 个 SSP** | 「显式给了却 0」口径（对齐 `protocol_instances`）| ⛔ **红**（`source_error`，码 `SSPCFG-12`）|
| **缺省**形态且默认目录**不可读 / 不存在** | 对齐 `instance_assembly_loader.hh:88-94` 的 `protocol_instances` 缺省口径 | ⛔ **不阻断**（`ssps_unavailable`，沿用现状 `:139-143`）|
| **缺省**形态但默认目录**可读却 0 个 SSP** | = 「显式给空」语义（`std/` 必非空）| ⛔ **红**（`SSPCFG-01`）|

⚠️ **红因不失真**：显式形态失败**必须**走 `source_error`；若误走 `ssps_unavailable` ⇒ `[IAG-09]` 会以「ssp not declared」归因（`instance_assembly_gate.hh:238-240`）⇒ 红因失真。**已列为 AC。**

## §D-3 10 条规则的可判形态 + 红因码分配

> 码族 `SSPCFG-01..12`（⛔ **不复用** 已占满的 `E1~E16`；前缀化先例 = `SSPENG-01..05`）。**每条规则 ≥1 条「按签名红」的反例 fixture**（⛔ 不断言 rc≠0）。

| 规则 | 可判形态（机器判） | 码 |
|:--:|---|:--:|
| **1** 只认 `std`/`user`、**不递归** | `std/` 下出现**子目录** ⇒ 红（⛔ 不静默忽略）| `SSPCFG-11` |
| **1** | 出现 `std`/`user` **之外**的子目录 ⇒ 红 | `SSPCFG-02` |
| **1** | `<dir>/` **根级 `.json`** ⇒ 红 | `SSPCFG-02` |
| **2** 逃逸 | 条目的 `realpath` **不在给定根内** ⇒ 红（两侧都 realpath 后比较，⛔ 不用字面前缀 ⇒ 容器/CI 的 `/workspace`→`/mnt` symlink 不得造成假红）| `SSPCFG-04` |
| **3** symlink | 条目是符号链接 ⇒ 红（⛔ 冻结按路径匹配、内容却指向外部 ⇒ 冻结可被绕过）| `SSPCFG-05` |
| **4** 相对路径相对 CWD | 基准约定（不产生码）⇒ 与现状 `kDefaultSspsPath` 语义**一致** | — |
| **5** 路径规范化 | 判等前规范化（`./std/a.json` ≡ `std/a.json`）| — |
| **6** 空目录 / 0 个 SSP | `std/` 缺失或解析出 **0** 个 SSP ⇒ 红（`user/` **可以**为空 ⇒ 合法）| `SSPCFG-01` |
| **7** `source` 规则 | `std/` 条目带 `source: user_defined` ⇒ 红 | `SSPCFG-07` |
| **7** | `user/` 条目**缺** `source: user_defined` ⇒ 红（⛔ 其它字面量由既有 **E15** 兜底 ⇒ 本码只管「缺失」与「std 误带」）| `SSPCFG-08` |
| **8** 其它子目录 / 根级 `.json` | 与规则 1 同码（⛔ 规则 8 是规则 1 的**兜底**表述，不另开码）| `SSPCFG-02` |
| **9** 合并后文档 + 跨文件冲突 | 合并后 **跨文件 `id` 重复** ⇒ 红（⛔ **不是** `E2` —— `E2` 是「同文档内重复」）| `SSPCFG-09` |
| **10** ⭐ **冻结逃逸封堵**（metis 组合洞）| 匹配路径含 `.` / `..` 段 ⇒ 红（`std/../std/a.json` 的 realpath 在内但**字面不匹配 glob** ⇒ 会逃出冻结展开集）| `SSPCFG-10` |
| 形态 | `cep.ssps` 类型非法（数组 / 数字 / 布尔 / null）⇒ 红 | `SSPCFG-03` |
| 形态 | 显式路径**不可读 / 解析失败** ⇒ 红（⇒ `source_error`）| `SSPCFG-12` |
| 形态 | 声明件**形状不合**（缺 `ssps` 数组 / `ssps` 非数组）⇒ 红（⛔ 不得静默跳过 —— 否则该件条目**不进合并文档** ⇒「已登记集合」静默少一份 ⇒ `[IAG-09]` 误归因）| `SSPCFG-12` |
| 扩展名 | 条目**非 `.json`**（含 `.JSON` 大小写变体）⇒ 红（⛔ 大写扩展名会被 `*.json` glob 漏掉 ⇒「用户以为放进去了」）| `SSPCFG-06` |

**辅助文件白名单**：`.gitkeep` 类**非 `.json`** 文件在 `user/` 下**合法**（git 不保存空目录 ⇒ 必须有它）⇒ 判据：白名单**仅** `{".gitkeep", "README.md"}`，且**仅**在 `user/` 下；`std/` 下出现非 `.json` ⇒ 红。

## §D-4 文件形状与合并契约

| 项 | 裁定 | 理由 |
|---|---|---|
| 每件形状 | **完整声明文档**：`{schema:"cep-ssp-declaration/v1", ssps:[...]}` | 冻结 `ssp.schema.json` 顶层 `required:[schema,ssps]` ⇒ **零 schema 变更**；且 `ssp_event_map_loader.hh:149` 只吃同形 |
| 每件 SSP 条数 | **1 或多**（不强制 1）| 「同名按 `id`」⇒ 同名判定在**条目级**，不依赖「一文件一条」|
| 合并输出 | **一个文档**：`{schema, ssps:[全部条目]}` | 规则 9：所有消费者吃**整份 doc**（⛔ 不能只合并 id 列表）|
| 来源 provenance | 每条目记录**来源文件**（相对路径）+ 所属子目录（`std`/`user`）| 供「按来源」的判定（规则 7）与冻结逐件对账 |
| 重复 `id` | 跨文件 ⇒ 红（`SSPCFG-09`）| ⛔ 不按文件名判同名 |

## §D-5 冻结边界与五步链

| 项 | 值 |
|---|---|
| 新增 glob | `configs/cep/std/*.json`（⛔ **不得**用 `configs/cep/**`）⇒ 逐件入 manifest |
| **空 glob 断言** | `configs/cep/std/*.json` 的展开匹配数 **== 0** ⇒ 报红（码固定）—— ⛔ **显式白名单**（仅此一条 glob 必须非空；⛔ **不做**「所有 glob 必须非空」⇒ 会误伤条件性 glob）|
| `user/` | **不在**任何 glob（免授权）|
| 根级 | `configs/cep/` 根级 `.json` 计数 **== 0** |
| 移出 | `include/tlm/cep/ssps.json` ⇒ **物理删除**（⛔ 不留双真源）|
| 计数 | `artifact_count` 102 → **103**（+1 新 glob 件 −1 移出 +2 新件 = +2 ⇒ 104？⇒ **以 `--update` 实测为准**）· `globs` 26 → 27 |
| 授权 | 台账 Entry **#566**（含 C-1b 声明行 `- 冻结面移出 \`include/tlm/cep/ssps.json\`:…`）|
| 链条 | ① Entry → ② 产物 commit → ③ `--update --authorized-by "Entry #566"` → ④ 清单**单独** commit → ⑤ 无参复验 `rc=0`（⛔ 不得合并提交）|

## §D-6 消费者迁移（零残留判据）

**判据**：代码域 `include/ src/ test/ scripts/ tools/ configs/ examples/` 内字面量 `include/tlm/cep/ssps.json` **命中数 == 0**（豁免清单**仅含**冻结 ADR/spec 引用，逐条列出）。⛔ **不用**「N 处都改了」（计数口径不可判）。

| 组 | 位置 | 迁移要点 |
|:--:|---|---|
| 头/文档（5）| `ssp_interpreter.hh` · `ssp_loader.hh` · `instance_assembly_gate.hh` · `instance_assembly_loader.hh` · `include/tlm/cep/AGENTS.md` | 注释与声明源清单改指 `configs/cep/std/` + 新头 |
| 测试（9）| `test/cep_adr_parser.hh` ⭐ · `test_cep_instance_assembly.cc` · `test_cep_schema.cc` · `test_cep_ssp_contract.cc` · `test_cep_ssp_declaration.cc` · `test_cep_ssp_driven_engine.cc` · `test_cep_ssp_experiment_emit.cc` · `test_cep_ssp_gen_topology.sh` · `test_cep_ssp_runtime.cc` | ⭐ `parse_registered_ssp_ids()` **必须改调 loader API**（⛔ 不得继续纯文本扫描 —— 目录形态下必然失效）|
| 闸（3）| `cep_ssp_check.sh`（`DATA=` + D-2/D-3/A-9）· `cep_freeze_check.sh`（枚举行）· `scripts/README.md`（表行）| `DATA=` 改目录面；D-2/D-3/A-9 的判定对象改「逐件」|
| 生成物 | `configs/cep_ssp_soc_minimal.json.provenance.json`（`ssp_file` 记旧路径）| **再生成**（新路径）⇒ `test_cep_ssp_gen_topology.sh` 的 **G13** 绿 |

## §D-7 闸与载体登记

| 载体 | 内容 |
|---|---|
| **新闸** `scripts/test/cep_ssp_layout_check.sh` | 10 条规则 × **红因签名断言** + 第 10 条 + 空 glob + 零残留 + 决定性变异 ≥2 |
| `cep_freeze_check.sh` | 新增 glob + **「该 glob 匹配数 > 0」断言**（显式白名单）+ C-1b 移出声明行 |
| `config_type_registration_check.sh` | **排除** `configs/cep/user/`（同 `param_rules` 先例）⇒ 畸形 user 文件只红本 change 的布局闸 |
| `cep_ssp_check.sh` | D-1 成对判据重述为「**一个 schema 覆盖一族声明件**」+ `DATA=` 改目录面 |
| ctest | `test/CMakeLists.txt` 注册 `cep_ssp_layout_check`（先例 `cep_iag_gate_reconcile_check`）|
| 文档 | `scripts/README.md` 闸表 · `docs/ONBOARDING.md §5.5` 脚本表 · `configs/AGENTS.md` 子目录表 · 根 `AGENTS.md` STRUCTURE · `docs/REPO-MAP.md` 逐文件清单（⛔ 过程日志不进 AGENTS.md）|
| 冻结文本 | 4 份冻结 spec（`cep-core-contracts:340` · `cep-ssp-declaration:21,60,65,71` · `cep-ssp-runtime:27` · `cep-topology-synthesis:15`）+ `ADR-CEP-24` **append-only `## Status Update`** 重锚 V-24-14/15/17（⛔ 决策正文不动）|

## §D-8 风险与已知边界

| # | 风险 | 处置 |
|:--:|---|---|
| R1 | **TOCTOU**：装配臂与离线 CLI 臂各扫一次 ⇒ 两次扫描之间目录被改 ⇒ 结论可能不一致 | 声明「**不保证扫描期间一致**」；⛔ 本 change 不引缓存/指纹 |
| R2 | **红因失真**：显式形态失败误走 `ssps_unavailable` | 显式 ⇒ `source_error`（AC 一条）|
| R3 | **用户首次放置即红**：用户把文件放进 `std/` ⇒ 冻结漂移闸立即红 | **期望行为**（内置进 `std/` 需授权）⇒ 须写进用户可见文档 |
| R4 | **规模**：SSP 条数 / 文档字节数**不设上限** | 明确写「不设上限」；`states ≤ 64` 由既有 **E16** 兜底 |
| R5 | **假红**：仓路径本身含 symlink（容器 `/workspace`→`/mnt`、CI `/home/runner/work`、macOS `/tmp`→`/private/tmp`）| 规则 2 两侧都 realpath 后比较（⛔ 不用字面前缀）|
| R6 | **公共接口面新增**（`cep.ssps` + 新公开头）⇒ 跨模块契约变更 | 实施期按「何时调 critic」判 **critic 审**（`build` 档）；⛔ 同一 change 最多 2 轮 |

## §D-9 metis 1 轮处置索引

23 条逐条处置表见 `.rddf/improvements/cep-ssp-config-surface.md` 的「**metis 结论**」段（planner 产出 · append-only 事实源）⇒ 本文件**不复制**该表（⛔ 双真源）。
