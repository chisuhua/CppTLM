#!/usr/bin/env bash
# test/test_cep_ssp_hole_check.sh
#   —— SSP 声明的**全域静态洞检**（change `cep-ssp-e2e-demo` · design §D-4）
#
# 判据（每条可机器判 · ⛔ 不以「rc≠0」当唯一信号 ⇒ 断言**红因签名命中**）:
#   H1 正控：user SSP 全格有定义 ⇒ `checked_cells == declared_cells == states×events > 0` 且 rc=0
#   H2 反向 fixture：临时副本把一格改 `null` ⇒ rc≠0 **且** 输出含 `SSPE2E-01`
#   H3 声明不可解析（畸形 JSON）⇒ 按签名 `SSPE2E-02`
#   H4 参数误用（缺参）⇒ 按签名 `SSPE2E-03`
#
# 作者：CppTLM Team / 日期：2026-11-29
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT" || exit 2

CLI="${BUILD_DIR:-build}/bin/examples/cep_ssp_hole_check"
SSP="configs/cep/user/mesh_cap_ssp.json"
ID="mesh_cap_ssp"

TMP="$(mktemp -d "${TMPDIR:-/tmp/opencode}/cep-hole-check.XXXXXX")" || exit 2
trap 'rm -rf "$TMP"' EXIT

pass=0; fail=0
ok() { echo "  ✅ $1"; pass=$((pass + 1)); }
ng() { echo "  ❌ $1"; fail=$((fail + 1)); }

if [ ! -x "$CLI" ]; then
    echo "  ⚠ 跳过（未构建: $CLI）—— 先 ./build.sh"
    exit 0
fi

# ── H1 正控 ─────────────────────────────────────────────────────────────
"$CLI" "$SSP" "$ID" > "$TMP/pos.json" 2>/dev/null; rc=$?
if [ "$rc" -eq 0 ] && python3 - "$SSP" "$TMP/pos.json" <<'PY'
import json, sys
doc = json.load(open(sys.argv[1], encoding="utf-8"))
s = doc["ssps"][0]
want = len(s["states"]) * len(s["events"])
got = json.load(open(sys.argv[2], encoding="utf-8"))
assert got["declared_cells"] == want, (got, want)
assert got["checked_cells"] == want, (got, want)
assert want > 0 and got["holes"] == [], got
PY
then ok "H1 正控：全格有定义 ⇒ checked == declared == states×events > 0"
else ng "H1 正控失败（rc=$rc）"; fi

# ── H2 反向 fixture：注入一个洞 ⇒ SSPE2E-01 ──────────────────────────────
python3 - "$SSP" "$TMP/holed.json" <<'PY'
import json, sys
d = json.load(open(sys.argv[1], encoding="utf-8"))
d["ssps"][0]["transition"][0][0] = None          # 第一格改空洞
json.dump(d, open(sys.argv[2], "w", encoding="utf-8"), ensure_ascii=False)
PY
out="$("$CLI" "$TMP/holed.json" "$ID" 2>&1)"; rc=$?
if [ "$rc" -ne 0 ] && printf '%s' "$out" | grep -q 'SSPE2E-01'; then
    ok "H2 反向 fixture：注入洞 ⇒ 按签名 SSPE2E-01 红"
else
    ng "H2 未按 SSPE2E-01 红（rc=$rc）"
fi

# ── H3 畸形 JSON ⇒ SSPE2E-02 ────────────────────────────────────────────
printf '{ not json' > "$TMP/bad.json"
out="$("$CLI" "$TMP/bad.json" "$ID" 2>&1)"; rc=$?
if [ "$rc" -ne 0 ] && printf '%s' "$out" | grep -q 'SSPE2E-02'; then
    ok "H3 声明不可解析 ⇒ 按签名 SSPE2E-02"
else
    ng "H3 未按 SSPE2E-02（rc=$rc）"
fi

# ── H4 参数误用 ⇒ SSPE2E-03（且它与 H3 不混码）───────────────────────────
out="$("$CLI" 2>&1)"; rc=$?
if [ "$rc" -ne 0 ] && printf '%s' "$out" | grep -q 'SSPE2E-03'; then
    ok "H4 缺参 ⇒ 按签名 SSPE2E-03"
else
    ng "H4 未按 SSPE2E-03（rc=$rc）"
fi

echo "── 通过 $pass · 失败 $fail ──"
[ "$fail" -eq 0 ]
