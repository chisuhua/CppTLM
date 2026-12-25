#!/usr/bin/env bash
# test/test_cep_ssp_gen_topology.sh
#   —— `SSP × 模板 → 拓扑 JSON` 生成器 + 模板 + 生成物可用性（change `cep-topology-synthesis` · T2c/T2d/T2e）
#
# 判据（每条可机器判 · ⛔ 不以「rc≠0」当唯一信号 ⇒ 断言**红因签名命中**）：
#   G1  正控：生成成功 + 产物三处填充正确（`params.ssp_id` / `params.event_map_ref` / `bridge_id=1`）
#   G2  幂等：同输入两次 ⇒ **字节相同**
#   G3  `--check` 通过且**零写盘**（前后目录指纹一致）
#   G4  换 SSP ⇒ `ssp` 来源字段**必变**（幂等 ≠ 正确）
#   G5  `[GEN-01]` 模板缺块
#   G6  `[GEN-02]` `ssp_id` 未在 SSP 声明面
#   G7  `[GEN-03]` 槽 `instance` 未在实例声明源
#   G8  `[GEN-04]` 模板**预填**生成器字段（越权）
#   G9  `[GEN-05]` `fillable` 删一条 / 空对象 / 来源非法
#   G10 `[GEN-06]` `--check` 输出缺失 / 内容不一致
#   G11 provenance：`writes` 键集 == `fillable` 键集（双向相等）
#   G12 生成物过**装配闸**（离线 CLI）
#   G13 **入库示例未漂移**：`--check` 对 `configs/cep_ssp_soc_minimal.json` ⇒ 与模板一致
#   G15 未声明 `ssp_capable_modules` ⇒ 产物**零** `ssp_id` + provenance `applied=false`/`targets=[]`
#   G16 `[GEN-07]` `ssp_capable_modules` 非法（骨架外 / 重名）
#   G17 `[GEN-08]` 模板未知顶层键（拼错即静默零写 ⇒ 拒绝）
#   G18 装配冒烟：`cpptlm_sim <生成物> --cycles 0` rc=0（无 unknown-parameter 失败面）
#   G19 入库 `configs/cep_ssp_e2e.json` 未漂移（`--check` 零写盘）
#
# 作者：CppTLM Team / 日期：2026-11-27
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT" || exit 2

GEN="tools/ssp_gen_topology.py"
TPL="configs/cep_templates/minimal_ssp_soc.template.json"
SSPS="configs/cep/std/mesif_ssp.json"   # 目录形态:逐件内置声明(change `cep-ssp-config-surface`)
INST="include/tlm_legacy/cep/protocol_instances.json"
EXAMPLE="configs/cep_ssp_soc_minimal.json"
CLI="${BUILD_DIR:-build}/bin/examples/cep_instance_assembly_gate"

TMP="$(mktemp -d "${TMPDIR:-/tmp/opencode}/cep-gen-topo.XXXXXX")" || exit 2
trap 'rm -rf "$TMP"' EXIT

pass=0; fail=0
ok() { echo "  ✅ $1"; pass=$((pass + 1)); }
ng() { echo "  ❌ $1"; fail=$((fail + 1)); }

# 红因签名断言：命令必须失败 **且** stderr 含期望码
expect_code() {  # $1 = 期望码 · 其余 = 命令
    local want="$1"; shift
    local out; out="$("$@" 2>&1)"; local rc=$?
    if [ "$rc" -ne 0 ] && printf '%s' "$out" | grep -qF "[$want]"; then
        return 0
    fi
    echo "      · 期望 [$want] 且 rc≠0；实得 rc=$rc · 输出: $(printf '%s' "$out" | tail -2 | tr '\n' ' ')" >&2
    return 1
}

# ── G1 正控 ─────────────────────────────────────────────────────────────
OUT="$TMP/topo.json"
if python3 "$GEN" --template "$TPL" --ssp-file "$SSPS" --out "$OUT" >/dev/null 2>&1; then
    python3 - "$OUT" "$TPL" <<'PY' && ok "G1 正控：声明模块有值 · 非声明模块无键 + 桥/实例源正确" || ng "G1 关系不符"
import json, sys
d = json.load(open(sys.argv[1], encoding="utf-8"))
t = json.load(open(sys.argv[2], encoding="utf-8"))
declared = set(t.get("ssp_capable_modules") or [])
assert declared, "本模板未声明 ssp_capable_modules ⇒ G1 无判别对象"
for m in d["modules"]:
    p = m.get("params") or {}
    if m["name"] in declared:
        assert p.get("ssp_id") == "mesif_ssp", m
        assert p.get("event_map_ref") == "include/tlm_legacy/cep/ssp_event_maps.json", m
    else:
        assert "ssp_id" not in p and "event_map_ref" not in p, m
assert d["cep"]["bridges"][0]["bridge_id"] == 1, d["cep"]["bridges"][0]
assert d["cep"]["bridges"][0]["protocol_instance"] == "mesif"
assert d["cep"]["protocol_instances"] == "include/tlm_legacy/cep/protocol_instances.json"
PY
else
    ng "G1 生成失败"
fi

# ── G2 幂等 ─────────────────────────────────────────────────────────────
cp "$OUT" "$TMP/first.json"
python3 "$GEN" --template "$TPL" --ssp-file "$SSPS" --out "$OUT" >/dev/null 2>&1
if cmp -s "$OUT" "$TMP/first.json"; then ok "G2 幂等：两次生成字节相同"; else ng "G2 幂等失败"; fi

# ── G3 --check 通过且零写盘 ─────────────────────────────────────────────
_fp() { find "$TMP" -type f -print0 | sort -z | xargs -0 md5sum 2>/dev/null | md5sum; }
BEFORE="$(_fp)"
if python3 "$GEN" --template "$TPL" --ssp-file "$SSPS" --out "$OUT" --check >/dev/null 2>&1 \
   && [ "$BEFORE" = "$(_fp)" ]; then
    ok "G3 --check 通过且零写盘"
else
    ng "G3 --check 失败或发生写盘"
fi

# ── G4 换 SSP ⇒ 字段必变 ────────────────────────────────────────────────
python3 - "$SSPS" "$TMP/ssps2.json" <<'PY'
import json, sys
d = json.load(open(sys.argv[1], encoding="utf-8"))
# 追加一个**新 id**（只加 id 字段即可满足生成器的「已登记」判据）
d["ssps"].append({"id": "demo_alt_ssp"})
json.dump(d, open(sys.argv[2], "w", encoding="utf-8"), ensure_ascii=False, indent=2)
PY
python3 - "$TPL" "$TMP/t2.template.json" <<'PY'
import json, sys
d = json.load(open(sys.argv[1], encoding="utf-8"))
d["ssp_id"] = "demo_alt_ssp"
json.dump(d, open(sys.argv[2], "w", encoding="utf-8"), ensure_ascii=False, indent=2)
PY
python3 "$GEN" --template "$TMP/t2.template.json" --ssp-file "$TMP/ssps2.json" --out "$TMP/topo2.json" >/dev/null 2>&1
if python3 - "$OUT" "$TMP/topo2.json" <<'PY'
import json, sys
a = json.load(open(sys.argv[1], encoding="utf-8"))
b = json.load(open(sys.argv[2], encoding="utf-8"))
assert a["modules"][0]["params"]["ssp_id"] != b["modules"][0]["params"]["ssp_id"]
PY
then ok "G4 换 SSP ⇒ ssp 来源字段必变"; else ng "G4 换 SSP 后字段未变"; fi

# ── G5~G10 负控（六个固定码）────────────────────────────────────────────
mk_tpl() {  # $1 = 目标文件 · $2 = python 变异代码
    python3 - "$TPL" "$1" "$2" <<'PY'
import json, sys
d = json.load(open(sys.argv[1], encoding="utf-8"))
exec(sys.argv[3])
json.dump(d, open(sys.argv[2], "w", encoding="utf-8"), ensure_ascii=False, indent=2)
PY
}

mk_tpl "$TMP/bad1.json" 'd.pop("fillable")'
expect_code "GEN-01" python3 "$GEN" --template "$TMP/bad1.json" --ssp-file "$SSPS" --out "$TMP/x1.json" \
    && ok "G5 [GEN-01] 缺块" || ng "G5 未按 [GEN-01] 报错"

mk_tpl "$TMP/bad2.json" 'd["ssp_id"]="no_such_ssp"'
expect_code "GEN-02" python3 "$GEN" --template "$TMP/bad2.json" --ssp-file "$SSPS" --out "$TMP/x2.json" \
    && ok "G6 [GEN-02] ssp_id 未登记" || ng "G6 未按 [GEN-02] 报错"

mk_tpl "$TMP/bad3.json" 'd["protocol_slots"][0]["instance"]="no_such_instance"'
expect_code "GEN-03" python3 "$GEN" --template "$TMP/bad3.json" --ssp-file "$SSPS" --out "$TMP/x3.json" \
    && ok "G7 [GEN-03] instance 未登记" || ng "G7 未按 [GEN-03] 报错"

mk_tpl "$TMP/bad4.json" 'd["skeleton"]["modules"][0]["params"]["ssp_id"]="mesif_ssp"'
expect_code "GEN-04" python3 "$GEN" --template "$TMP/bad4.json" --ssp-file "$SSPS" --out "$TMP/x4.json" \
    && ok "G8 [GEN-04] 模板预填生成器字段（越权）" || ng "G8 未按 [GEN-04] 报错"

mk_tpl "$TMP/bad5.json" 'd["fillable"].pop("cep.protocol_instances")'
expect_code "GEN-05" python3 "$GEN" --template "$TMP/bad5.json" --ssp-file "$SSPS" --out "$TMP/x5.json" \
    && ok "G9a [GEN-05] fillable 删一条（⇒ 该字段生成失败）" || ng "G9a 未按 [GEN-05] 报错"

mk_tpl "$TMP/bad6.json" 'd["fillable"]={}'
expect_code "GEN-05" python3 "$GEN" --template "$TMP/bad6.json" --ssp-file "$SSPS" --out "$TMP/x6.json" \
    && ok "G9b [GEN-05] fillable 空对象" || ng "G9b 未按 [GEN-05] 报错"

mk_tpl "$TMP/bad7.json" 'd["fillable"]["cep.protocol_instances"]="ssp"'
expect_code "GEN-05" python3 "$GEN" --template "$TMP/bad7.json" --ssp-file "$SSPS" --out "$TMP/x7.json" \
    && ok "G9c [GEN-05] fillable 来源非法" || ng "G9c 未按 [GEN-05] 报错"

expect_code "GEN-06" python3 "$GEN" --template "$TPL" --ssp-file "$SSPS" --out "$TMP/not-there.json" --check \
    && ok "G10a [GEN-06] --check 输出缺失" || ng "G10a 未按 [GEN-06] 报错"

cp "$OUT" "$TMP/tampered.json"
printf '\n' >> "$TMP/tampered.json"
expect_code "GEN-06" python3 "$GEN" --template "$TPL" --ssp-file "$SSPS" --out "$TMP/tampered.json" --check \
    && ok "G10b [GEN-06] --check 内容不一致" || ng "G10b 未按 [GEN-06] 报错"

# ── G11 provenance：writes 键集 == fillable 键集 ────────────────────────
if python3 - "$OUT.provenance.json" "$TPL" <<'PY'
import json, sys
p = json.load(open(sys.argv[1], encoding="utf-8"))
t = json.load(open(sys.argv[2], encoding="utf-8"))
assert set(p["writes"].keys()) == set(t["fillable"].keys()), (p["writes"], t["fillable"])
assert p["schema"] == "cep-ssp-topology-provenance/v1"
# 「声明」↔「事实」关系式（change `cep-ssp-e2e-demo`）
targets = t.get("ssp_capable_modules") or []
assert p["targets"] == targets, (p["targets"], targets)
assert p["applied"] is bool(targets), (p["applied"], targets)
PY
then ok "G11 provenance：writes==fillable ∧ applied/targets==声明"; else ng "G11 provenance 关系不符"; fi

# ── G12 生成物过装配闸 ──────────────────────────────────────────────────
if [ -x "$CLI" ]; then
    if "$CLI" "$OUT" >/dev/null 2>&1; then ok "G12 生成物通过装配闸（离线 CLI）"; else ng "G12 装配闸判红"; fi
else
    echo "  ⚠ G12 跳过（CLI 未构建: $CLI）"
fi

# ── G13 入库示例未漂移 ──────────────────────────────────────────────────
if python3 "$GEN" --template "$TPL" --ssp-file "$SSPS" --out "$EXAMPLE" --check >/dev/null 2>&1; then
    ok "G13 入库示例与模板一致（未漂移）"
else
    ng "G13 入库示例已漂移 —— 跑 tools/ssp_gen_topology.py 重新生成"
fi

# ── G15 未声明 ⇒ 零写入（6 模块骨架：ssp_capable_modules 为空）──────────
TPL_E2E="configs/cep_templates/ssp_e2e_mesh.template.json"
SSP_E2E="configs/cep/user/mesh_cap_ssp.json"
INST_E2E="configs/cep_instances/e2e.json"
E2E_OUT="$TMP/e2e.json"
if python3 "$GEN" --template "$TPL_E2E" --ssp-file "$SSP_E2E" --instance "$INST_E2E" \
        --out "$E2E_OUT" >/dev/null 2>&1; then
    if [ "$(grep -c '"ssp_id"' "$E2E_OUT" || true)" = "0" ] \
       && python3 - "$E2E_OUT.provenance.json" <<'PY'
import json, sys
d = json.load(open(sys.argv[1], encoding="utf-8"))
assert d["applied"] is False, d
assert d["targets"] == [], d
PY
    then ok "G15 未声明 ssp_capable_modules ⇒ 产物零 ssp_id + applied=false/targets=[]"
    else ng "G15 零写入口径不符（仍有 ssp_id 或 provenance 不符）"; fi
else
    ng "G15 6 模块模板生成失败"
fi

# ── G16 [GEN-07] ssp_capable_modules 非法 ──────────────────────────────
mk_tpl_e2e() {  # $1 = 目标文件 · $2 = 变异表达式（对变量 d 赋值/删除）
    python3 - "$TPL_E2E" "$1" "$2" <<'PY'
import json, sys
d = json.load(open(sys.argv[1], encoding="utf-8"))
_ops = {
    "missing_module": lambda: d.__setitem__("ssp_capable_modules", ["no_such_module"]),
    "duplicate": lambda: d.__setitem__("ssp_capable_modules", ["w", "w"]),
    "typo_key": lambda: d.__setitem__("ssp_capable_module", d.pop("ssp_capable_modules")),
}
_ops[sys.argv[3]]()
json.dump(d, open(sys.argv[2], "w", encoding="utf-8"), ensure_ascii=False, indent=2)
PY
}
mk_tpl_e2e "$TMP/cap_missing.json" missing_module
expect_code "GEN-07" python3 "$GEN" --template "$TMP/cap_missing.json" --ssp-file "$SSP_E2E" \
    --instance "$INST_E2E" --out "$TMP/x_cap.json" \
    && ok "G16 [GEN-07] 骨架外模块" || ng "G16 未按 [GEN-07] 红"
mk_tpl_e2e "$TMP/cap_dup.json" duplicate
expect_code "GEN-07" python3 "$GEN" --template "$TMP/cap_dup.json" --ssp-file "$SSP_E2E" \
    --instance "$INST_E2E" --out "$TMP/x_cap2.json" \
    && ok "G16b [GEN-07] 重名" || ng "G16b 重名未按 [GEN-07] 红"

# ── G17 [GEN-08] 模板未知顶层键（拼错的单数形式）────────────────────────
mk_tpl_e2e "$TMP/typo.json" typo_key
expect_code "GEN-08" python3 "$GEN" --template "$TMP/typo.json" --ssp-file "$SSP_E2E" \
    --instance "$INST_E2E" --out "$TMP/x_typo.json" \
    && ok "G17 [GEN-08] 未知模板键（拼错即拒绝）" || ng "G17 未按 [GEN-08] 红"

# ── G18 装配冒烟：生成物必须能真的装配（无 unknown-parameter 失败面）──────
SIM="${BUILD_DIR:-build}/bin/cpptlm_sim"
if [ -x "$SIM" ]; then
    if "$SIM" "$E2E_OUT" --cycles 0 >/dev/null 2>&1; then
        ok "G18 装配冒烟：cpptlm_sim --cycles 0 rc=0"
    else
        ng "G18 装配冒烟失败（生成物装不上）"
    fi
else
    echo "  ⚠ G18 跳过（未构建: $SIM）"
fi

# ── G19 入库 e2e 生成物未漂移（--check 零写盘）──────────────────────────
if python3 "$GEN" --template "$TPL_E2E" --ssp-file "$SSP_E2E" --instance "$INST_E2E" \
        --out configs/cep_ssp_e2e.json --check >/dev/null 2>&1; then
    ok "G19 入库 e2e 生成物与模板/SSP/实例源一致（--check 零写盘）"
else
    ng "G19 configs/cep_ssp_e2e.json 已漂移 —— 重新生成"
fi

# ── G14 AC-9 表述纪律**字面扫描**（⚠️ 只扫**产物文件**；⛔ 不扫 change 文档 —— 它们引用禁令原文）──
#   禁令（任一出现即红）：生成了插件代码 · 可替代 6 个手写引擎 · 协议语义已验证 · 时序已建 ·
#                        拓扑设计真源 · 闭合了仿真回环
#   ⚠️ 排除**禁令语境的同一行**（含 `⛔` / `不得` / `SHALL NOT`）—— 那是「禁止表述」而不是「作出了该表述」
PRODUCTS=(
    "include/tlm_legacy/cep/ssp_driven_protocol_engine.hh"
    "include/tlm_legacy/cep/ssp_event_maps.json"
    "include/tlm_legacy/cep/ssp_event_maps.schema.json"
    "tools/ssp_gen_topology.py"
    "configs/cep_templates/minimal_ssp_soc.template.json"
    "configs/cep_ssp_soc_minimal.json"
    "configs/cep_ssp_soc_minimal.json.provenance.json"
    "$OUT"
    "$OUT.provenance.json"
)
_hits=""
for f in "${PRODUCTS[@]}"; do
    [ -f "$f" ] || continue
    h="$(grep -nE '生成了插件代码|可替代 *6 *个手写引擎|可替代手写引擎|协议语义已验证|时序已建|拓扑设计真源|闭合了仿真回环' "$f" \
         | grep -vE '⛔|不得|SHALL NOT' || true)"
    [ -n "$h" ] && _hits="${_hits}${f}: ${h}"
done
if [ -z "$_hits" ]; then
    ok "G14 AC-9 表述纪律：产物文件零禁词（禁令语境已排除）"
else
    ng "G14 AC-9 出现禁表述: ${_hits}"
fi

echo
echo "  ── 通过 $pass · 失败 $fail ──"
[ "$fail" -eq 0 ] || exit 1
exit 0
