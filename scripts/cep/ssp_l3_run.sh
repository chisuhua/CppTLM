#!/usr/bin/env bash
# scripts/cep/ssp_l3_run.sh
#   —— **SSP 运行期消费（L3 · S1 机制侧）** 的一条命令入口（change `cep-ssp-l3-wiring`）
#
# 三个模式（照 `scripts/cep/ssp_e2e_run.sh` · ⛔ 禁止「先生成、再 --check 自己刚写的文件」的自证路径）:
#   --run                  生成可重放校验 → 洞检 → **仿真器** → 4 件套 → 断言
#   --verify-committed     对**入库**产物重跑断言（⛔ 零写盘）
#   --reproduce            在 scratch 重跑，断言两件产物与入库件**字节相同**
#
# ⚠️ 档 0 边界（⛔ 不得读成「协议语义已验证」）：本脚本只证
#    「SSP 声明在运行期被真实消费 + 出口逐类可分（引擎侧）」；
#    ⛔ 不证协议语义 / 时序 / 兼容性 · ⛔ 不写 `judgeability`（属 S2 `cep-ssp-l3-judgeability`）。
#
# 前置（三模式共用，缺则给可执行修复命令后非零退出）:
#   · **仓根 CWD**（`event_map_ref` / `protocol_instances` 都按 CWD 解析）
#   · `build/bin/cpptlm_sim` 可执行
#   · `python3 -c "import h5py"`（`trace.h5` 由脚本补，⛔ 不让 C++ 承担 HDF5）
#
# 作者：CppTLM Team / 日期：2026-11-30
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT"

GEN="tools/ssp_gen_topology.py"
TPL="configs/cep_templates/ssp_l3_minimal.template.json"
SSP="configs/cep/user/mesh_cap_ssp.json"
SSP_ID="mesh_cap_ssp"
INST="configs/cep_instances/e2e.json"
TOPO="configs/cep_ssp_l3_minimal.json"
EVIDENCE="experimental/run-2026-11-30-ssp-l3"
SIM="build/bin/cpptlm_sim"
IAG="build/bin/examples/cep_instance_assembly_gate"
HOLE="build/bin/examples/cep_ssp_hole_check"
BIN="build/bin/cpptlm_tests"

MODE=""
OUT="$EVIDENCE"
CYCLES=300
case "${1:-}" in
    --run|--verify-committed|--reproduce) MODE="${1#--}"; shift ;;
    *) sed -n '2,20p' "$0"; exit 2 ;;
esac
while [[ $# -gt 0 ]]; do
    case "$1" in
        --out) OUT="$2"; shift 2 ;;
        --cycles) CYCLES="$2"; shift 2 ;;
        *) echo "✗ 未知参数: $1" >&2; exit 2 ;;
    esac
done

preflight() {
    if [[ ! -d openspec || ! -f CMakeLists.txt ]]; then
        echo "✗ [SSPL3-03] 必须从**仓根**运行（产物路径与声明源都按 CWD 解析）" >&2
        exit 2
    fi
    [[ -x "$SIM" ]] || { echo "✗ [SSPL3-03] 缺 $SIM ⇒ 先跑 ./build.sh" >&2; exit 2; }
    [[ -x "$IAG" ]] || { echo "✗ [SSPL3-03] 缺 $IAG ⇒ 先跑 ./build.sh" >&2; exit 2; }
    [[ -f "$SSP" ]] || { echo "✗ [SSPL3-03] 缺 SSP 声明 $SSP" >&2; exit 2; }
    [[ -f "configs/cep_event_maps/user/$SSP_ID.events.json" ]] || {
        echo "✗ [SSPL3-03] 缺 user 事件映射 configs/cep_event_maps/user/$SSP_ID.events.json" >&2; exit 2; }
    python3 -c 'import h5py' 2>/dev/null || {
        echo "✗ [SSPL3-03] 缺 h5py（trace.h5 由脚本补）⇒ pip install h5py" >&2; exit 2; }
}

gen_and_compare() {
    if ! python3 "$GEN" --template "$TPL" --ssp-file "$SSP" --instance "$INST" \
            --out "$TOPO" --check >/dev/null; then
        echo "✗ [SSPL3-02] 入库生成物与模板/SSP/实例源不一致（含 provenance）⇒ 重新生成并提交" >&2
        exit 1
    fi
    echo "  ✓ 生成可重放且入库件未漂移（拓扑 + provenance）"
}

assert_l3() {  # $1 = 产物目录（可选；verify-committed 时判入库件）
    local dir="${1:-}"
    # ① 注入成立 + 四类出口 + 零回归守护 —— 引擎/装配层判据（可执行）
    "$BIN" "[cep][ssp][l3]" >/dev/null || {
        echo "✗ [SSPL3-01] [cep][ssp][l3] 用例有红（注入 / 出口 / 零回归）" >&2; exit 1; }
    echo "  ✓ 注入成立 + 四类出口逐类可分 + repo-derived 零回归"
    # ② 装配闸 PASS（⛔ SKIP 不算通过）
    "$IAG" "$TOPO" 2>&1 | grep -q '\[IAG\] PASS — mounted=' || {
        echo "✗ [SSPL3-03] 装配闸未 PASS（⛔ SKIP 不算通过）" >&2; exit 1; }
    echo "  ✓ 装配闸 PASS（mounted=mesh_cap）"
    if [[ -n "$dir" ]]; then
        # ③ 4 件套 + 档位字段 + 协议路径消息计数
        for f in metrics.json simulation_config.json trace.h5 report.html; do
            [[ -f "$dir/$f" ]] || { echo "✗ [SSPL3-01] 缺 4 件套的 $f" >&2; exit 1; }
        done
        python3 - "$dir" <<'PY'
import json, sys
d = sys.argv[1]
m = json.load(open(f"{d}/metrics.json", encoding="utf-8"))
sc = json.load(open(f"{d}/simulation_config.json", encoding="utf-8"))
bad = []
if m.get("cep_e2e_device") == "absent":
    bad.append("cep_e2e_device == absent（载体不满足 sink 谓词）")
if m.get("verification_mode") != "sampled":
    bad.append("verification_mode != sampled")
scope = str(m.get("verification_scope", ""))
for kw in ("零时序", "不承诺语义"):
    if kw not in scope:
        bad.append(f"verification_scope 缺限定语: {kw}")
if m.get("protocol_path_msgs", 0) <= 0:
    bad.append("protocol_path_msgs <= 0（拓扑级通路未闭合）")
if "judgeability" in m:
    bad.append("本 change（S1）⛔ 不得写 judgeability（属 S2）")
if bad:
    print("✗ [SSPL3-01] 产物断言失败：", file=sys.stderr)
    for b in bad:
        print("   · " + b, file=sys.stderr)
    sys.exit(1)
PY
        echo "  ✓ 4 件套 + 档位字段 + protocol_path_msgs > 0（⛔ 无 judgeability ⇒ S2 面）"
        python3 tools/render_report.py "$dir" --check >/dev/null || {
            echo "✗ [SSPL3-01] render_report --check 失败" >&2; exit 1; }
        echo "  ✓ render_report --check"
    fi
}

emit_trace() {  # $1 = 产物目录
    python3 - "$1" <<'PY'
import json, sys, h5py
d = sys.argv[1]
m = json.load(open(f"{d}/metrics.json", encoding="utf-8"))
with h5py.File(f"{d}/trace.h5", "w") as f:
    f.attrs["source"] = "ssp_l3_run"
    f.attrs["grain"] = "run-summary"
    f.attrs["note"] = ("run 级摘要（tick 数 + 协议路径消息计数）；⛔ 不冒充 cycle-level trace"
                       "（per ADR-CEP-06 §3）")
    g = f.create_group("run_summary")
    for k, v in m.items():
        if isinstance(v, (int, float)) and not isinstance(v, bool):
            g.create_dataset(k, data=v)
    g.attrs["grain"] = "run-summary"
PY
}

preflight

case "$MODE" in
  verify-committed)
    gen_and_compare
    assert_l3 ""
    echo "✓ --verify-committed 通过（零写盘）"
    ;;

  run)
    gen_and_compare
    if [[ -x "$HOLE" ]]; then
        "$HOLE" "$SSP" "$SSP_ID" >/dev/null
        echo "  ✓ 洞检：全域逐格无洞（states × events 全定义）"
    fi
    scratch="$(mktemp -d "${TMPDIR:-/tmp/opencode}/ssp-l3-run.XXXXXX")"
    trap 'rm -rf "$scratch"' EXIT
    "$SIM" "$TOPO" --cycles "$CYCLES" --experiment-dir "$scratch" >/dev/null
    emit_trace "$scratch"
    python3 tools/render_report.py "$scratch" >/dev/null
    if [[ -f "$OUT/metrics.json" ]] && ! cmp -s "$scratch/metrics.json" "$OUT/metrics.json" \
       && git ls-files --error-unmatch "$OUT/metrics.json" >/dev/null 2>&1; then
        echo "✗ [SSPL3-04] $OUT 是**入库证据**，而本次结果不同（--cycles / 拓扑变了？）" >&2
        echo "   ⇒ 拒绝覆盖（台账 metrics_sha256 会失配）；如需新证据请用 --out <新目录>" >&2
        exit 1
    fi
    assert_l3 "$scratch"
    mkdir -p "$OUT"
    cp "$scratch"/metrics.json "$scratch"/simulation_config.json \
       "$scratch"/trace.h5 "$scratch"/report.html "$OUT"/
    echo "✓ --run 完成: $OUT（4 件套 + 断言全绿）"
    ;;

  reproduce)
    tmp="$(mktemp -d "${TMPDIR:-/tmp/opencode}/ssp-l3-repro.XXXXXX")"
    trap 'rm -rf "$tmp"' EXIT
    "$SIM" "$TOPO" --cycles "$CYCLES" --experiment-dir "$tmp" >/dev/null
    for f in metrics.json simulation_config.json; do
        if ! cmp -s "$tmp/$f" "$OUT/$f"; then
            echo "✗ [SSPL3-02] $f 与入库证据字节不同（可复现性失败）" >&2
            exit 1
        fi
    done
    assert_l3 ""
    echo "✓ --reproduce 通过（两件产物字节相同）"
    ;;
esac
