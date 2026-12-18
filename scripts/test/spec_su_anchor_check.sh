#!/usr/bin/env bash
# scripts/test/spec_su_anchor_check.sh
#   —— `tlm-unit-assembly-surface` 契约正文与 SU 的常驻锚点闸（G1~G3）
#
# 判据来源：`.rddf/reviews/cpptlm-tlm-unit-b7-ambiguity-candidate-set-handoff.md` §4
#   （原「G1~G3 落测」交办单列于该包 §6 #2，归 builder）
#   G1: spec 可 grep 到 `2026-12-13` 与 `ADR-X.22`（SU 日期锚在册）
#   G2: 旧死指针 `ADR-X.23.*F-14` 0 命中
#   G3: 旧全称句「同一装配内跨层同名实例 SHALL 为硬错误」0 命中
#
# 退出码：0 全绿 / 1 判据失败 / 2 取证不可用（spec 缺失，⛔ 不得当 pass）
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT" || exit 2

SPEC="openspec/specs/tlm-unit-assembly-surface/spec.md"
if [ ! -f "$SPEC" ]; then
    echo "  ✗ 环境错误: 找不到 $SPEC —— 无法取证（exit 2，⛔ 不计作 pass）" >&2
    exit 2
fi

pass=0
fail=0
ok() { echo "  ✅ $1"; pass=$((pass + 1)); }
ng() { echo "  ❌ $1"; fail=$((fail + 1)); }

echo "═══ spec SU 锚点闸（G1~G3）: $SPEC ═══"

# G1: SU 日期 + ADR 锚点同时在册
c_date="$(grep -c '2026-12-13' "$SPEC" || true)"
c_adr="$(grep -c 'ADR-X\.22' "$SPEC" || true)"
if [ "${c_date:-0}" -ge 1 ] && [ "${c_adr:-0}" -ge 1 ]; then
    ok "G1 SU 锚点在册：2026-12-13 ×$c_date · ADR-X.22 ×$c_adr"
else
    ng "G1 SU 锚点缺失：2026-12-13 ×${c_date:-0} · ADR-X.22 ×${c_adr:-0}（需均 ≥ 1）"
fi

# G2: 旧死指针 0 命中
g2="$(grep -n 'ADR-X\.23.*F-14' "$SPEC" || true)"
if [ -z "$g2" ]; then
    ok "G2 旧死指针 ADR-X.23.*F-14：0 命中"
else
    ng "G2 旧死指针仍存在：$(printf '%s\n' "$g2" | head -3 | tr '\n' ' ')"
fi

# G3: 旧全称句 0 命中
c_old="$(grep -c '同一装配内跨层同名实例 SHALL 为硬错误' "$SPEC" || true)"
if [ "${c_old:-0}" -eq 0 ]; then
    ok "G3 旧全称句：0 命中"
else
    ng "G3 旧全称句仍存在：×${c_old:-0}"
fi

echo "  ⇒ 通过 $pass / 失败 $fail"
[ "$fail" -eq 0 ] || exit 1
exit 0
