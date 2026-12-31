## Tasks

> **配套**: `design.md`（delta 策略 + 逐 capability 覆盖）· `proposal.md`（AC-1~AC-8）
> **依据**: `docs/adr/ADR-GOV-02-adr-reference-validity-policy.md`（D2/D4/D7a）·
> `.rddf/reviews/adr-reference-registry-2026-12-27-v2.tsv`（`II_spec` 39 行）
> **纪律**: 每条 task 的完成以 AC 取数命令实测为准。

### T-1 · 立项与 delta 生成（2026-12-28）

- [x] **T-1.1** 读 `II_spec` 39 行 + 逐 requirement 块提取（15 capability / 28 MODIFIED 块 + 4 RENAMED；验收 F1 后修正 —— 原 no-op 块已删）；
      逐条按 D4 三分支定改指（映射见 `design.md` §2）。
- [x] **T-1.2** 生成 `specs/<capability>/spec.md` delta（15 个文件）—— **不触 main spec**（⛔ `openspec/specs` 零改动）。
- [x] **T-1.3** `openspec validate cpptlm-adr-ref-convergence-spec --strict` ⇒ `Change ... is valid` ✅（AC-1）。
- [x] **T-1.4** `git diff --name-only -- openspec/specs` ⇒ 空 ✅（AC-4）。
- [x] **T-1.5** 逐条处置记录落 `.rddf/reviews/adr-ref-convergence-2026-12-28.tsv`（B4 行，39 行）; v2 登记表同步重生成；
      台账 Entry 记一条。

### T-2 · archive 合并（下一阶段 — 本 change 尚未执行）

- [x] **T-2.1** `openspec archive cpptlm-adr-ref-convergence-spec -y` — 合并 15 capability delta 进 `openspec/specs/**`
- [x] **T-2.2** 同步 `test/spec_purpose_batch3_attribution.json:314/315` 的 requirement_titles（2 处 → 新标题）
      ⇒ `python3 scripts/test/cep_spec_purpose_batch3_check.py` 14/14 通过（AC-6）
- [x] **T-2.3** 复跑：`grep -rnE 'ADR-DGPU-(0[1-9]|10)|ADR-X\.12' openspec/specs/` ⇒ 命中 **2**
      （AC-5；均为已登记残余：`tlm-unit-kernel:9` 前言 + `driver-visible-minimal-soc:406` Status Update 行 — 见 T-3）
- [x] **T-2.4** 复跑：`bash scripts/test/cep_registry_baseline_check.py` · `bash scripts/test/rddf_stage_gate.sh`
      · `bash scripts/test/docs_sync_check.sh --strict` · `bash scripts/test/cep_doc_ref_check.sh --strict`
      · `bash scripts/test/docs_adr_index_check.sh`（AC-7）
- [x] **T-2.5** `openspec validate --specs --strict` 记录前后对比（既存 58 红**不因本 change 变绿** —— ⛔ 不宣称变绿）

### T-3 · 残余 2 处（另案）

- [ ] **T-3.1** `openspec/specs/tlm-unit-kernel/spec.md:9` 前言 blockquote 的 `ADR-DGPU-08 §2.4` 按名引用 —
      delta 不可表达（非 Requirement 文本）⇒ 登记另案（前言编辑 / 或随其他载体处理）
- [ ] **T-3.2** `openspec/specs/driver-visible-minimal-soc/spec.md:406` 的 `## Status Update` 段 `per ADR-DGPU-10` —
      同为 delta 不可表达（非 Requirement 文本）⇒ 登记另案（Status Update / 附带载体处理）
