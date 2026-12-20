# cpptlm-tlm-unit-assembly-surface-purpose-fix

**source_improvement**: cpptlm-tlm-unit-v22-residual-governance（AC-5）· cpptlm-tlm-unit-b7-ambiguity-candidate-set（handoff §4 常驻闸 G1~G3）

## Why

`openspec/specs/tlm-unit-assembly-surface/spec.md` 的 `## Purpose` 仍是 `openspec archive` 自动写入的占位句（`TBD - created by archiving change cpptlm-tlm-unit-json-assembly. Update Purpose after archive.`）⇒ `openspec validate tlm-unit-assembly-surface --type spec --strict --json` 失败（唯一 issue = Purpose 占位 WARNING）。

这是 `cpptlm-tlm-unit-v22-residual-governance` 的**唯一未闭项（AC-5）**（`ADR-X.22` 已于 2026-12-14 Accepted ⇒ 本项已非其门槛，属纯规范面卫生）。

另：`cpptlm-tlm-unit-b7-ambiguity-candidate-set` 的 handoff §4 要求 G1~G3 常驻 grep 闸（`:181` 须能 grep 到对应 SU 日期），该闸尚未落测；实测当前 spec 无 SU 日期锚（G1 会红）⇒ 同批在 `:181` 补锚点（`ADR-X.22` 2026-12-13 SU）并落闸。

## What Changes

- **W1**：`## Purpose` 占位 → 实质 Purpose（**主 spec 直改，0 份 delta**；依 `cpptlm-spec-purpose-batch1/3` 既有语义，`.openspec.yaml` `skip_specs: true`）。
- **W2**：`tlm-unit-cross-layer-name-uniqueness` 正文 `:181` 末尾追加 SU 日期锚点（`（口径见 ADR-X.22 2026-12-13 SU）`），保持该 requirement 正文 < 500 字符。
- **W3**：新增 `scripts/test/spec_su_anchor_check.sh`（G1~G3 三条 grep 闸）并在 `test/CMakeLists.txt` 注册 ctest。
- **W4**：收口 `.rddf/`：③ 的 AC-5 勾闭 + 状态 → `✅ 已闭合`；① handoff §6 #1 追加口径更正块（纯新增）；`.rddf/improvement-suggestions.md` 两行同步。

**Out of Scope**：

- ⛔ 不改 `## Requirements` 任何语义（仅 `:181` 追加日期锚）。
- ⛔ 不清其余 45 份 Purpose 占位 / 72 条正文 >500（独立治理债）。
- ⛔ 不改 ADR 正文 / 实现代码 / 已归档 change 历史正文。

## Acceptance

- [ ] **AC-1（Purpose 非占位）**：`openspec/specs/tlm-unit-assembly-surface/spec.md` 的 `## Purpose` 无 `TBD`/`TODO`，长度 50~160 字符且单物理行；`openspec validate tlm-unit-assembly-surface --type spec --strict --json` 输出 `valid: true`（0 issue）。
- [ ] **AC-2（SU 日期锚点）**：`tlm-unit-cross-layer-name-uniqueness` 正文（`:181` 所在行）含 `ADR-X.22` 与 `2026-12-13`，且该行字符数 < 500。
- [ ] **AC-3（常驻闸）**：`bash scripts/test/spec_su_anchor_check.sh` exit 0（G1/G2/G3 全过）；`ctest --test-dir build -R spec_su_anchor_check` 绿。
- [ ] **AC-4（全仓不回归）**：`openspec validate --specs --strict --json` 的 failed spec 数由 58 → 57（issue 118 → 117），且无新增 issue（尤其无「正文 >500」）。
- [ ] **AC-5（`.rddf` 收口）**：`cpptlm-tlm-unit-v22-residual-governance` 的 AC-5 勾闭、状态改 `✅ 已闭合`；① 的 handoff §6 #1 追加更正块（纯新增）；`improvement-suggestions.md` 两行同步。
