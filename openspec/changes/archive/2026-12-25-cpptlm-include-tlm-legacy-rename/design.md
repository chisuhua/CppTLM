# Design: include/tlm → include/tlm_legacy 目录改名（补登记追认）

## 1. 背景

- `include/tlm/` 原路径为后加的旁支；仓库已有 canonical 路径 `include/tlm_legacy/`（`AGENTS.md` ANTI-PATTERNS、`openspec/specs/legacy-modules-removal/spec.md`）。
- 用户裁决执行全量改名；实施已完成并提交（`fdad727f`），但未事先登记 OpenSpec change。
- 本 change 为**追溯登记**：只记录事实与判据，不重做实施。

## 2. 方案

1. **目录改名**：`git mv include/tlm include/tlm_legacy` 等价操作 → 177 件 rename。
2. **路径同步**：把活跃文件中的 `include/tlm/`、`#include "tlm/...` 等前缀改写为 `include/tlm_legacy/`（648 件 modified）。规则刻意保留三类裸 `tlm/`：
   - `src/tlm/` 目录（不在改名范围）；
   - `docs/REPO-MAP.md` 中 `src/tlm/` 树（应保留）；
   - 历史文档/归档（不可改）。
3. **闸脚本适配（纯路径等价）**：
   - 影子/临时 include 目录仍写 `tlm/cep` 的 3 个脚本 ⇒ 改为 `tlm_legacy/cep`，否则 probe 变异写到错误目录、判据失去判别力；
   - `cep_invariant_batch{1,2}_ledger_check.py`：台账 append-only 仍含旧路径 ⇒ 匹配前归一化 `include/tlm/` → `include/tlm_legacy/`；
   - `cep_doc_ref_check.sh`：历史文档（ADR/台账/归档 tasks）旧路径引用 ⇒ 加「旧路径→新树」别名回落（新树也不存在仍判红）+ 4 条历史豁免。
4. **冻结面**：37 件冻结产物因路径字面量改写 hash 变化 ⇒ 追加 Entry #584 授权后 `--update`；范围字段不动。

## 3. 零语义变更的证明

- 3020 tracked 文件的**逐字节归一化比对**（HEAD 旧树应用同一替换规则 vs 工作树）：2812 等价；差异 27 条 = 3 个 `.rddf/state/*`（运行时）+ 24 条前两轮规则缺陷修正；1 条假阳性 = `docs/REPO-MAP.md` 的 `src/tlm/` 保留。
- 37 件冻结产物逐件 diff：28 份 spec +64/−64 与 9 件 +24/−24，非路径变更行 0。

## 4. 替代方案

- **不改名，仅新增别名头**：留下两套路径，违背 canonical 唯一命名空间目标 ⇒ 否决。
- **只改头文件、不改配置/测试**：运行时路径仍指旧树 ⇒ 构建/配置失效 ⇒ 否决。
- **改名但不走冻结面授权**：冻结闸会以未授权 hash 漂移判红，且失去授权留痕 ⇒ 否决。

## 5. 验证与残余

- `./test.sh --mode off` 21/0；`ctest` 相关闸绿（详见 verify 报告）。
- 既有遗留（本次不改，另案）：`cep_spec_strict_check`（openspec 1.14.3 口径）· `cep_registry_baseline_check`（文档计数漂移）· `archive_verify_check`（`retire-poc` 缺报告）· `cep_full_green_run_check`（append-only `test/cep_e2e_runs.jsonl` 的 config_sha256 失配）· `docs_adr_index_check_selftest`（硬编码已归档 ADR）。
- `docs/adr/ADR-*.md` 正文历史路径保留（ADR 不可变），如需同步须 architect 以 Status Update 追加。
