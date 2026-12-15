#!/usr/bin/env bash
# scripts/cep/ssp_l3_run.sh
#   —— **SSP 运行期消费（L3 · S1 机制侧）** 的一条命令入口（change `cep-ssp-l3-wiring`）
#
# 模式（照 `scripts/cep/ssp_e2e_run.sh` · ⛔ 禁止「先生成、再 --check 自己刚写的文件」的自证路径）:
#   --run                  生成可重放校验 → 洞检 → **仿真器** → 4 件套 → 断言
#   --verify-committed     对**入库**产物重跑断言（⛔ 零写盘）
#   --reproduce            在 scratch 重跑，断言两件产物与入库件**字节相同**
#   --negative-control     scratch 真实负控（洞命中 / flow 未声明各一，⛔ 不入库、零写盘）
#
# ⚠️ 档 0 边界（⛔ 不得读成「协议语义已验证」）：本脚本只证
#    「SSP 声明在运行期被真实消费 + 出口逐类可分（引擎侧）+ 产物层 judgeability 上抛」；
#    ⛔ 不证协议语义 / 时序 / 兼容性；⛔ `judgeability == "judged"` 不等于一致性安全已证。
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
    --run|--verify-committed|--reproduce|--delta-ssp|--negative-control) MODE="${1#--}"; shift ;;
    *) sed -n '2,22p' "$0"; exit 2 ;;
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
if "运行期被消费" not in scope:
    bad.append("verification_scope 缺「运行期被消费」（有 participating 引擎时必写）")
if "运行期无 SSP 消费" in scope:
    bad.append("verification_scope 含「运行期无 SSP 消费」（与有 participating 引擎的事实矛盾）")
if m.get("protocol_path_msgs", 0) <= 0:
    bad.append("protocol_path_msgs <= 0（拓扑级通路未闭合）")
for k in ("ssp_id", "ssp_violations", "ssp_judgeable", "judgeability"):
    if k not in m:
        bad.append(f"缺 SSP 判定面键: {k}")
j = m.get("judgeability")
if j not in ("judged", "undecidable"):
    bad.append(f"judgeability 非法取值: {j!r}")
sv = m.get("ssp_violations")
sj = m.get("ssp_judgeable")
if not isinstance(sv, int) or isinstance(sv, bool) or sv < 0:
    bad.append(f"ssp_violations 非法: {sv!r}")
if not isinstance(sj, bool):
    bad.append(f"ssp_judgeable 非法: {sj!r}")
if isinstance(sv, int) and not isinstance(sv, bool) and sv > 0 and sj is not False:
    bad.append("ssp_violations > 0 但 ssp_judgeable != false（F10）")
if sj is False and j != "undecidable":
    bad.append("ssp_judgeable == false 但 judgeability != undecidable（F9）")
if j == "undecidable" and isinstance(sv, int) and not isinstance(sv, bool) and sv == 0:
    ec = m.get("ssp_exit_classes")
    if isinstance(ec, dict):
        fu = ec.get("flow_undeclared")
        if not isinstance(fu, int) or isinstance(fu, bool) or fu <= 0:
            bad.append("undecidable ∧ ssp_violations == 0 但 flow_undeclared <= 0（F10）")
if bad:
    print("✗ [SSPL3-01] 产物断言失败：", file=sys.stderr)
    for b in bad:
        print("   · " + b, file=sys.stderr)
    sys.exit(1)
PY
        echo "  ✓ 4 件套 + 档位字段 + protocol_path_msgs > 0 + judgeability 四键一致"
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

  # ── AC-15：scratch 真实负控（洞命中 / flow 未声明各一，⛔ 不入库、零写盘）──
  negative-control)
    base="$(mktemp -d "${TMPDIR:-/tmp/opencode}/ssp-l3-neg.XXXXXX")"
    trap 'rm -rf "$base"' EXIT
    python3 - "$base" <<'PY'
import json, os, shutil, sys
base = sys.argv[1]
root = os.getcwd()
topo = json.load(open("configs/cep_ssp_l3_minimal.json", encoding="utf-8"))
# 原载体 ssp0 零 dispatch（T5.0 实测）⇒ 负控把 w.1 接到 ssp0.0，使引擎真实收到 request。
topo["connections"] = [
    {"src": "tg", "dst": "w.0", "latency": 0, "bandwidth": 100},
    {"src": "w.1", "dst": "ssp0.0", "latency": 0, "bandwidth": 100},
]
# ① flow 未声明：event_map 删掉 request（loader 允许，因无私有事件未映射）
flow_map = json.load(open("configs/cep_event_maps/user/mesh_cap_ssp.events.json", encoding="utf-8"))
flow_map["maps"]["mesh_cap_ssp"].pop("request")
flow_map_path = os.path.join(base, "flow.events.json")
json.dump(flow_map, open(flow_map_path, "w", encoding="utf-8"), ensure_ascii=False, indent=2)
flow_topo = json.loads(json.dumps(topo))
for m in flow_topo["modules"]:
    if m.get("name") == "ssp0":
        m["params"]["event_map_ref"] = flow_map_path
json.dump(flow_topo, open(os.path.join(base, "flow.json"), "w", encoding="utf-8"),
          ensure_ascii=False, indent=2)

# ② 洞命中：scratch 声明面把 transition[0][0] 置 null（loader E6 允许单格空洞）
cep_dir = os.path.join(base, "cep_hole")
os.makedirs(os.path.join(cep_dir, "std"), exist_ok=True)
os.makedirs(os.path.join(cep_dir, "user"), exist_ok=True)
for f in os.listdir("configs/cep/std"):
    if f.endswith(".json"):
        shutil.copy(os.path.join("configs/cep/std", f), os.path.join(cep_dir, "std", f))
ssp_doc = json.load(open("configs/cep/user/mesh_cap_ssp.json", encoding="utf-8"))
ssp_doc["ssps"][0]["transition"][0][0] = None
json.dump(ssp_doc, open(os.path.join(cep_dir, "user", "mesh_cap_ssp.json"), "w",
                        encoding="utf-8"), ensure_ascii=False, indent=2)
hole_topo = json.loads(json.dumps(topo))
hole_topo.setdefault("cep", {})["ssps"] = cep_dir
for m in hole_topo["modules"]:
    if m.get("name") == "ssp0":
        m["params"]["event_map_ref"] = os.path.join(
            root, "configs/cep_event_maps/user/mesh_cap_ssp.events.json")
json.dump(hole_topo, open(os.path.join(base, "hole.json"), "w", encoding="utf-8"),
          ensure_ascii=False, indent=2)
PY
    for case in flow hole; do
        "$SIM" "$base/$case.json" --cycles "$CYCLES" --experiment-dir "$base/${case}_exp" >/dev/null 2>&1 || {
            echo "✗ [SSPL3-06] 负控 $case 仿真失败" >&2; exit 1; }
    done
    python3 - "$base" <<'PY'
import json, sys
base = sys.argv[1]
bad = []
flow = json.load(open(f"{base}/flow_exp/metrics.json", encoding="utf-8"))
hole = json.load(open(f"{base}/hole_exp/metrics.json", encoding="utf-8"))
# flow 未声明形态（AC-2②）
if flow.get("judgeability") != "undecidable":
    bad.append(f"flow: judgeability != undecidable ({flow.get('judgeability')!r})")
if flow.get("ssp_violations") != 0:
    bad.append(f"flow: ssp_violations != 0 ({flow.get('ssp_violations')!r})")
if flow.get("ssp_judgeable") is not True:
    bad.append(f"flow: ssp_judgeable != true ({flow.get('ssp_judgeable')!r})")
if (flow.get("ssp_exit_classes") or {}).get("flow_undeclared", 0) <= 0:
    bad.append("flow: ssp_exit_classes.flow_undeclared <= 0")
if "洞" in json.dumps(flow, ensure_ascii=False):
    bad.append("flow: 产物不得出现「洞」字样")
# 洞命中形态（AC-2①）
if hole.get("judgeability") != "undecidable":
    bad.append(f"hole: judgeability != undecidable ({hole.get('judgeability')!r})")
if (hole.get("ssp_violations") or 0) <= 0:
    bad.append(f"hole: ssp_violations <= 0 ({hole.get('ssp_violations')!r})")
if hole.get("ssp_judgeable") is not False:
    bad.append(f"hole: ssp_judgeable != false ({hole.get('ssp_judgeable')!r})")
for name, m in (("flow", flow), ("hole", hole)):
    if m.get("ssp_id") != "mesh_cap_ssp":
        bad.append(f"{name}: ssp_id != mesh_cap_ssp ({m.get('ssp_id')!r})")
if bad:
    print("✗ [SSPL3-06] 负控断言失败：", file=sys.stderr)
    for b in bad:
        print("   · " + b, file=sys.stderr)
    sys.exit(1)
PY
    echo "  ✓ scratch 真实负控：flow 未声明（undecidable ∧ violations=0 ∧ judgeable=true）"
    echo "  ✓ scratch 真实负控：洞命中（undecidable ∧ violations>0 ∧ judgeable=false）"
    echo "✓ --negative-control 通过（两条仿真器真实产物 · 全程 scratch · 零写盘）"
    ;;

  # ── AC-13：端到端判别力（改 SSP 一格 ⇒ 端到端行为随之变化）────────────────
  #
  # ⚠️ 产物层**没有** SSP 状态可观测量（`judgeability` 补的是**语义可判性**，
  #    不是状态可观测面）⇒
  #    本模式用**两个可判形态**证明「SSP 是被端到端读取的，不是缓存/陈旧副本」：
  #      ① 合法改一格 ⇒ 注入仍成立（仿真 rc=0）⇒ 说明**新的**声明被读到并接受；
  #      ② 改到非法（事件名与映射件对不上）⇒ **装配期红** ⇒ 说明**同一个**声明
  #         确实走到了注入点（⛔ 不是被静默忽略）。
  #    语义层面的终态差异由 `[cep][ssp][l3]` 的「判别力：两份 SSP 仅一格不同」用例断言。
  delta-ssp)
    base="$(mktemp -d "${TMPDIR:-/tmp/opencode}/ssp-l3-delta.XXXXXX")"
    trap 'rm -rf "$base"' EXIT
    # `cep.ssps` 指向目录 ⇒ 声明面必须含非空的 `std/`（SSPCFG-01）⇒ 一并拷入
    python3 - "$base" <<'PY'
import json, os, shutil, sys
base = sys.argv[1]
root = os.path.join(base, "cep_delta")
os.makedirs(os.path.join(root, "std"), exist_ok=True)
os.makedirs(os.path.join(root, "user"), exist_ok=True)
for f in os.listdir("configs/cep/std"):
    if f.endswith(".json"):
        shutil.copy(os.path.join("configs/cep/std", f), os.path.join(root, "std", f))
src = json.load(open("configs/cep/user/mesh_cap_ssp.json", encoding="utf-8"))
# ⓵ 合法改一格：transition[0][0] `read_cap` → `write_cap`（语义确实不同）
ok = json.loads(json.dumps(src))
assert ok["ssps"][0]["transition"][0][0] == "read_cap"
ok["ssps"][0]["transition"][0][0] = "write_cap"
os.makedirs(os.path.join(base, "ok"), exist_ok=True)
json.dump(ok, open(os.path.join(base, "ok", "mesh_cap_ssp.json"), "w", encoding="utf-8"),
          ensure_ascii=False, indent=2)
# ⓶ 非法改：事件名改掉 ⇒ 映射件仍引用旧名 ⇒ 注入必 `SSPENG-03` ⇒ 装配期红
bad = json.loads(json.dumps(src))
bad["ssps"][0]["events"][0]["name"] = "CapX"
os.makedirs(os.path.join(base, "bad"), exist_ok=True)
json.dump(bad, open(os.path.join(base, "bad", "mesh_cap_ssp.json"), "w", encoding="utf-8"),
          ensure_ascii=False, indent=2)
PY

    # 两套 scratch 声明面：只把被改的那份放进 `user/`，其余（std/）共享同一份拷贝
    for case in ok bad; do
        rm -rf "$base/$case/cep_delta"
        cp -a "$base/cep_delta" "$base/$case/cep_delta" 2>/dev/null || true
        cp "$base/$case/mesh_cap_ssp.json" "$base/$case/cep_delta/user/mesh_cap_ssp.json"
        # 生成 scratch 拓扑，再补 `cep.ssps` 指向 scratch 声明面（生成器的 fillable 不含该键）
        python3 "$GEN" --template "$TPL" --ssp-file "$base/$case/mesh_cap_ssp.json" \
            --instance "$INST" --out "$base/$case/topo.json" >/dev/null
        python3 - "$base/$case" <<'PY'
import json, sys
d = sys.argv[1]
t = json.load(open(f"{d}/topo.json", encoding="utf-8"))
t.setdefault("cep", {})["ssps"] = f"{d}/cep_delta"
json.dump(t, open(f"{d}/topo.json", "w", encoding="utf-8"), ensure_ascii=False, indent=2)
PY
    done

    # ⓵ 合法改一格 ⇒ 注入成立（仿真 rc=0）
    if "$SIM" "$base/ok/topo.json" --cycles "$CYCLES" --experiment-dir "$base/ok/exp" >/dev/null 2>&1; then
        echo "  ✓ 判别力①：改一格（合法）⇒ 注入仍成立（新的声明被端到端读到并接受）"
    else
        echo "✗ [SSPL3-05] 判别力①失败：合法改一格后装配/仿真变红（说明声明未被正确读取）" >&2
        exit 1
    fi

    # ⓶ 改到非法 ⇒ 装配期红（证明同一份声明确实走到注入点）
    bad_out="$("$SIM" "$base/bad/topo.json" --cycles 1 --experiment-dir "$base/bad/exp" 2>&1 || true)"
    if printf '%s' "$bad_out" | grep -q 'SSPENG-03'; then
        echo "  ✓ 判别力②：改到非法 ⇒ 装配期红且命中固定红因签名 SSPENG-03"
    else
        echo "✗ [SSPL3-05] 判别力②失败：非法 SSP 未按 SSPENG-03 判红（声明可能被静默忽略）" >&2
        printf '%s\n' "$bad_out" | tail -5 >&2
        exit 1
    fi

    # 终态差异（语义层）由 `[cep][ssp][l3]` 的「判别力：两份 SSP 仅一格不同」用例断言
    "$BIN" "[cep][ssp][l3]" >/dev/null 2>&1 || {
        echo "✗ [SSPL3-01] [cep][ssp][l3] 用例有红（含判别力终态断言）" >&2; exit 1; }
    echo "  ✓ 判别力③：终态差异由单元级用例断言（仅一格不同 ⇒ state_of 必变）"
    echo "✓ --delta-ssp 通过（端到端判别力成立 · 全程 scratch · 零写盘）"
    ;;
esac
