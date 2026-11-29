#!/usr/bin/env bash
# scripts/cep/ssp_e2e_run.sh
#   —— **SSP 驱动的生成 + 拓扑级 E2E** 的唯一入口（change `cep-ssp-e2e-demo`）
#
# 三个模式（design §D-5 · ⛔ 禁止「先生成、再 --check 自己刚写的文件」的自证路径）:
#   --run                  生成到 scratch 并与入库件比对 → 洞检 → **仿真器**跑 → 4 件套 → 断言
#   --verify-committed     对**入库**产物重跑断言（⛔ 零写盘）
#   --reproduce            在 scratch 重跑，断言两件产物与入库件**字节相同**
#
# 以及一个工具子命令（供测试与人工排障）:
#   --hole-check <ssp-doc.json> <ssp-id>
#
# 前置（三模式共用，缺则给可执行修复命令后非零退出）:
#   · **仓根 CWD**（`_norm_rel` 与 `protocol_instances` 都按 CWD 解析）
#   · `build/bin/cpptlm_sim` 可执行
#   · `python3 -c "import h5py"`（`trace.h5` 由脚本补，⛔ 不让 C++ 承担 HDF5）
#
# ⚠️ 档 0 边界（⛔ 不得读成「协议语义已验证」）：本脚本只证「拓扑级通路活性（tick 数 +
#    协议路径消息计数）+ 声明面完整」；SSP 在**运行期零消费者**（只在生成期起作用）。
#
# 作者：CppTLM Team / 日期：2026-11-29
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT"

GEN="tools/ssp_gen_topology.py"
TPL="configs/cep_templates/ssp_e2e_mesh.template.json"
SSP="configs/cep/user/mesh_cap_ssp.json"
SSP_ID="mesh_cap_ssp"
INST="configs/cep_instances/e2e.json"
TOPO="configs/cep_ssp_e2e.json"
EVIDENCE="experimental/run-2026-11-29-ssp-e2e"
SIM="build/bin/cpptlm_sim"
IAG="build/bin/examples/cep_instance_assembly_gate"
HOLE="build/bin/examples/cep_ssp_hole_check"
CHECK="scripts/test/cep_ssp_e2e_check.sh"

MODE=""
OUT="$EVIDENCE"
CYCLES=300
case "${1:-}" in
    --run|--verify-committed|--reproduce) MODE="${1#--}"; shift ;;
    --hole-check)
        shift
        exec "$HOLE" "$@" ;;
    *)
        sed -n '2,20p' "$0"; exit 2 ;;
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
        echo "✗ [SSPE2E-03] 必须从**仓根**运行（产物路径与声明源都按 CWD 解析）" >&2
        exit 2
    fi
    [[ -x "$SIM" ]] || { echo "✗ [SSPE2E-03] 缺 $SIM ⇒ 先跑 ./build.sh" >&2; exit 2; }
    [[ -x "$IAG" ]] || { echo "✗ [SSPE2E-03] 缺 $IAG ⇒ 先跑 ./build.sh" >&2; exit 2; }
    [[ -x "$HOLE" ]] || { echo "✗ [SSPE2E-03] 缺 $HOLE ⇒ 先跑 ./build.sh" >&2; exit 2; }
    python3 -c 'import h5py' 2>/dev/null || {
        echo "✗ [SSPE2E-03] 缺 h5py（trace.h5 由脚本补）⇒ pip install h5py" >&2; exit 2; }
}

# 生成到 scratch 并与入库件比对 ⇒ **既证明可生成、又证明入库件未漂移**（且不写仓）
gen_and_compare() {
    local tmp; tmp="$(mktemp -d "${TMPDIR:-/tmp/opencode}/ssp-e2e-gen.XXXXXX")"
    python3 "$GEN" --template "$TPL" --ssp-file "$SSP" --instance "$INST" \
        --out "$tmp/topo.json" >/dev/null
    if ! cmp -s "$tmp/topo.json" "$TOPO"; then
        echo "✗ [SSPE2E-02] 生成结果与入库 $TOPO 不一致 ⇒ 重新生成并提交" >&2
        rm -rf "$tmp"; exit 1
    fi
    rm -rf "$tmp"
    echo "  ✓ 生成可重放且入库件未漂移（$TOPO）"
}

hole_check() {
    "$HOLE" "$SSP" "$SSP_ID" >/dev/null
    echo "  ✓ 洞检：全域逐格无洞（states × events 全定义）"
}

emit_trace() {  # $1 = 产物目录
    python3 - "$1" <<'PY'
import json, sys, h5py
d = sys.argv[1]
m = json.load(open(f"{d}/metrics.json", encoding="utf-8"))
with h5py.File(f"{d}/trace.h5", "w") as f:
    f.attrs["source"] = "ssp_e2e_run"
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
    "$IAG" "$TOPO" 2>&1 | grep -q '\[IAG\] PASS — mounted=' || {
        echo "✗ [SSPE2E-03] 装配闸未 PASS（⛔ SKIP 不算通过）" >&2; exit 1; }
    echo "  ✓ 装配闸 PASS（mounted=mesh_cap）"
    bash "$CHECK" "$OUT"
    echo "✓ --verify-committed 通过（零写盘）"
    ;;

  run)
    gen_and_compare
    hole_check
    mkdir -p "$OUT"
    rm -f "$OUT"/metrics.json "$OUT"/simulation_config.json "$OUT"/trace.h5 "$OUT"/report.html
    "$SIM" "$TOPO" --cycles "$CYCLES" --experiment-dir "$OUT" >/dev/null
    emit_trace "$OUT"
    python3 tools/render_report.py "$OUT" >/dev/null
    bash "$CHECK" "$OUT" --runtime
    echo "✓ --run 完成: $OUT（4 件套 + 断言全绿）"
    ;;

  reproduce)
    tmp="$(mktemp -d "${TMPDIR:-/tmp/opencode}/ssp-e2e-repro.XXXXXX")"
    trap 'rm -rf "$tmp"' EXIT
    "$SIM" "$TOPO" --cycles "$CYCLES" --experiment-dir "$tmp" >/dev/null
    for f in metrics.json simulation_config.json; do
        if ! cmp -s "$tmp/$f" "$OUT/$f"; then
            echo "✗ [SSPE2E-02] $f 与入库证据字节不同（可复现性失败）" >&2
            exit 1
        fi
    done
    bash "$CHECK" "$OUT"
    echo "✓ --reproduce 通过（两件产物字节相同）"
    ;;
esac
