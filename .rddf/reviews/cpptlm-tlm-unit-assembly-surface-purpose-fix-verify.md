# Verification: cpptlm-tlm-unit-assembly-surface-purpose-fix

- 日期: 2026-12-20
- **追溯补验**：是（该 change 于 2026-12-18 归档时未落独立验收报告；本报告为后续补验）
- **原归档未验**：归档目录 `openspec/changes/archive/2026-12-18-cpptlm-tlm-unit-assembly-surface-purpose-fix/` 无对应 `.rddf/reviews/cpptlm-tlm-unit-assembly-surface-purpose-fix-verify.md`（由 `scripts/test/archive_verify_check.sh` 检出）
- **角色**：verifier（12d 本地验收路径；`rddf rdd-verify --dry-run` 无 eligible change）
- 判定: **PASS**（AC-1 ~ AC-5 追溯判定通过）
- 已用轮次: 1

## 判据来源

1. 归档件 `openspec/changes/archive/2026-12-18-cpptlm-tlm-unit-assembly-surface-purpose-fix/proposal.md` 的 `## Acceptance`（AC-1 ~ AC-5）。
2. 归档件 `tasks.md` 与 `design.md`（同目录）。
3. 当前工作树：`openspec/specs/tlm-unit-assembly-surface/spec.md`、`scripts/test/spec_su_anchor_check.sh`、`.rddf/improvements/cpptlm-tlm-unit-v22-residual-governance.md`。

## 逐条判定与证据

### AC-1（Purpose 非占位）— PASS

- `openspec validate tlm-unit-assembly-surface --type spec --strict --json` → `valid: true`、`issues: []`（rc=0）。
- `openspec/specs/tlm-unit-assembly-surface/spec.md:3-4`：`## Purpose` 紧接实质句（单物理行「本能力定义在用户自写拓扑中装配 TlmUnit 容器时的对外契约：…」），无 `TBD`/`TODO`。

### AC-2（SU 日期锚点）— PASS

- `openspec/specs/tlm-unit-assembly-surface/spec.md:181` 为 `tlm-unit-cross-layer-name-uniqueness` 正文行，尾部含 `（口径见 ADR-X.22 2026-12-13 SU）`；`python3` 实测该物理行 `len == 482`（< 500；UTF-8 字节数 936）。
- `grep -n "ADR-X.22" openspec/specs/tlm-unit-assembly-surface/spec.md` → 命中 `:181` 等 3 处。

### AC-3（常驻闸）— PASS

- `bash scripts/test/spec_su_anchor_check.sh` → `✅ G1 SU 锚点在册：2026-12-13 ×1 · ADR-X.22 ×3` / `G2 0 命中` / `G3 0 命中` / `通过 3 / 失败 0`（rc=0）。
- `test/CMakeLists.txt:456-458` 注册 `spec_su_anchor_check` ctest（`add_test` + properties）。

### AC-4（全仓不回归）— PASS（带当前态说明）

- 当前 `openspec validate --specs --strict --json` summary：`items=152, passed=95, failed=57`（与提案当时 `failed 58→57` 口径同为 57；其余 56 为既有其他 spec 债，非本 change）。
- 目标 spec strict valid（见 AC-1）；未新增 >500 issue 由 `spec_su_anchor_check.sh` G1~G3 与 `openspec validate` 无新 issue 共同支持。

### AC-5（`.rddf` 收口）— PASS

- `.rddf/improvements/cpptlm-tlm-unit-v22-residual-governance.md:11` 状态行已注明「✅ 已完成 · 已闭合（… AC-5 由 2026-12-18 change `cpptlm-tlm-unit-assembly-surface-purpose-fix` 闭合 …）」；`:66` AC-5 checkbox 已勾 `[x]`；`:163` 责任人表行已同步。
- 归档件 `tasks.md` 6 项全 `[x]`。

## 遗留清扫

- 本条为追溯补验：归档时未落报告，本轮按当前工作树与归档件核对，证据以当前态为准。
- AC-2 复核：`:181` 字符数 482 < 500（与归档 propose 记录一致）；`openspec validate --specs --strict` 当前 failed=57，本 spec strict valid（0 issue）。
- 无 TODO / 临时文件 / skip 测试。

## 失败项与路由建议

- 无失败项（追溯核对以当前工作树证据为准；`archive_verify_check` 仅要求此报告形态成立）。
