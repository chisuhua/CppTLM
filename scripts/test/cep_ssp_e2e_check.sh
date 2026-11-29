#!/usr/bin/env bash
# scripts/test/cep_ssp_e2e_check.sh <dir> [--runtime]
#   —— E2E 证据目录的**断言集**（change `cep-ssp-e2e-demo` · AC「4 件套 / 指标口径 / 档位 / 双向计数」）
#
# 用法：
#   <dir>        证据目录（默认 `experimental/run-2026-11-29-ssp-e2e`）
#   --runtime    要求 `trace.h5` + `report.html` 也在场（`--run` 后的目录才有；
#                `.gitignore` 只放开 2 件 ⇒ 入库证据**不含**运行期两件）
#
# 判据（缺一即非零退出）：
#   A1 `metrics.json` + `simulation_config.json` 在场（`--runtime` 时另加 trace.h5 / report.html）
#   A2 13 必纳全 `not-collected` 且每一项在 `_not_collected` 有原因
#   A3 `_measured` **恰** `["total_cycles", "protocol_path_msgs"]`
#   A4 `protocol_path_msgs` == 双向之和，且**双向各自 > 0**
#   A5 档位 4 字段 + `hypothesis_id: H9` + `preregistration_deviation`
#   A6 `total_transactions` / `transactions_per_cycle` ⛔ 不得写成裸 0
#   A7 `--runtime` 时 `tools/render_report.py <dir> --check` rc=0
#
# 作者：CppTLM Team / 日期：2026-11-29
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT" || exit 2

DIR="${1:-experimental/run-2026-11-29-ssp-e2e}"
RUNTIME=0
[[ "${2:-}" == "--runtime" ]] && RUNTIME=1

fail=0
err() { echo "  ✗ $1" >&2; fail=1; }

# ── A1 四件（按模式）────────────────────────────────────────────────────
for f in metrics.json simulation_config.json; do
    [[ -f "$DIR/$f" ]] || err "A1 缺 $DIR/$f"
done
if [[ "$RUNTIME" -eq 1 ]]; then
    for f in trace.h5 report.html; do
        [[ -f "$DIR/$f" ]] || err "A1 缺 $DIR/$f（--runtime）"
    done
fi
[[ "$fail" -eq 0 ]] || exit 1

# ── A2~A6 指标口径 ──────────────────────────────────────────────────────
python3 - "$DIR" <<'PY' || fail=1
import json, sys
d = sys.argv[1]
m = json.load(open(f"{d}/metrics.json", encoding="utf-8"))
c = json.load(open(f"{d}/simulation_config.json", encoding="utf-8"))
bad = []

REQ13 = ["total_cycles", "total_transactions", "transactions_per_cycle", "avg_latency_cycles",
         "p50_latency_cycles", "p95_latency_cycles", "p99_latency_cycles", "max_latency_cycles",
         "coherence_stalls", "collective_stalls", "directory_misses", "deadlock_violations",
         "memory_violations"]

# A0 设备在场（缺席 ⇒ 本证据不是「本装置」的证据 ⇒ 不可判 ⇒ 红）
if m.get("cep_e2e_device") != "present":
    bad.append(f"A0 metrics.json 缺 cep_e2e_device=present（实得 {m.get('cep_e2e_device')!r}）")

# A2（`total_cycles` 是**实测项** ⇒ 不属 not-collected 那一支）
for k in REQ13:
    if k == "total_cycles":
        if not isinstance(m.get(k), int):
            bad.append(f"A2 total_cycles 应为实测数值，实得 {m.get(k)!r}")
        if (m.get("_not_collected") or {}).get(k) is not None:
            bad.append("A2 total_cycles 是实测项 ⇒ 不得出现在 _not_collected")
        continue
    if m.get(k) != "not-collected":
        bad.append(f"A2 {k} 应为 not-collected，实得 {m.get(k)!r}")
    if not (m.get("_not_collected") or {}).get(k):
        bad.append(f"A2 {k} 缺 per-metric 原因")

# A3
if m.get("_measured") != ["total_cycles", "protocol_path_msgs"]:
    bad.append(f"A3 _measured 应为恰两项，实得 {m.get('_measured')!r}")

# A4
byd = ((m.get("observation_keys") or {}).get("protocol_path_msgs_by_direction") or {})
req, comp = byd.get("requests_consumed"), byd.get("net_completions_in")
if not isinstance(req, int) or req <= 0:
    bad.append(f"A4 请求方向计数应 > 0，实得 {req!r}")
if not isinstance(comp, int) or comp <= 0:
    bad.append(f"A4 完成方向计数应 > 0，实得 {comp!r}")
if isinstance(req, int) and isinstance(comp, int):
    if m.get("protocol_path_msgs") != req + comp:
        bad.append(f"A4 protocol_path_msgs {m.get('protocol_path_msgs')!r} != {req}+{comp}")

# A5
if c.get("simulation_mode") != "functional":
    bad.append(f"A5 simulation_mode 应为 functional，实得 {c.get('simulation_mode')!r}")
if c.get("verification_mode") != "sampled":
    bad.append(f"A5 verification_mode 应为 sampled，实得 {c.get('verification_mode')!r}")
scope = c.get("verification_scope", "")
for frag in ("tick 数", "非模型测得延迟", "零时序", "运行期无 SSP"):
    if frag not in scope:
        bad.append(f"A5 verification_scope 缺「{frag}」")
if c.get("hypothesis_id") != "H9":
    bad.append(f"A5 hypothesis_id 应为 H9，实得 {c.get('hypothesis_id')!r}")
if (c.get("preregistration_deviation") or {}).get("key") != "total_cycles":
    bad.append("A5 缺 preregistration_deviation.total_cycles")

# A6 未测量项不得写裸 0
for k in ("total_transactions", "transactions_per_cycle"):
    if m.get(k) == 0:
        bad.append(f"A6 {k} 被写成裸 0（禁冒充实测）")

for b in bad:
    print("  ✗ " + b, file=sys.stderr)
sys.exit(1 if bad else 0)
PY

# ── A7 报告契约（仅 --runtime）──────────────────────────────────────────
if [[ "$RUNTIME" -eq 1 ]]; then
    if ! python3 tools/render_report.py "$DIR" --check >/dev/null 2>&1; then
        err "A7 render_report.py --check 失败"
    fi
fi

if [[ "$fail" -eq 0 ]]; then
    echo "  ✓ E2E 断言通过: $DIR$([[ $RUNTIME -eq 1 ]] && echo ' (含运行期两件)')"
fi
exit "$fail"
