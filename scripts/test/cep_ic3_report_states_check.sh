#!/usr/bin/env bash
# scripts/test/cep_ic3_report_states_check.sh
# IC3 报告层**三态**的机器 fixture(per ADR-CEP-06 SU#3 §②A / §⑤ + SU#13 §⑧)
#
# F1~F4 = 既有三态 + 连带洞；F5~F11 = SU#13 新增（三处判据输出面同组）+ AC-11 schema 解析。
# badge 正则已放宽为 `<div class="(bad|ok|warn)"[^>]*>`（保留捕获组）。
#
# 用法:bash scripts/test/cep_ic3_report_states_check.sh

set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$REPO_ROOT"

TOOL="tools/render_report.py"
if [[ ! -f "$TOOL" ]]; then
    echo "✗ 未找到 $TOOL" >&2
    exit 2
fi

TMP="$(mktemp -d /tmp/opencode/cep-ic3-XXXXXX)"
trap 'rm -rf "$TMP"' EXIT

python3 - "$TMP" <<'PY'
import importlib.util
import json
import os
import re
import subprocess
import sys

TMP = sys.argv[1]
ROOT = os.getcwd()
TOOLS = os.path.join(ROOT, "tools")
problems = 0

spec = importlib.util.spec_from_file_location("run_sweep", os.path.join(TOOLS, "run_sweep.py"))
run_sweep = importlib.util.module_from_spec(spec)
spec.loader.exec_module(run_sweep)

REQ13 = ["total_cycles", "total_transactions", "transactions_per_cycle", "avg_latency_cycles",
         "p50_latency_cycles", "p95_latency_cycles", "p99_latency_cycles", "max_latency_cycles",
         "coherence_stalls", "collective_stalls", "directory_misses", "deadlock_violations",
         "memory_violations"]


def make_run(dirname, dv=0, mv=0, judgeability=None, ssp_id=None,
             ssp_violations=None, ssp_judgeable=None, exit_classes=None,
             hypothesis="H9"):
    d = os.path.join(TMP, dirname)
    os.makedirs(d, exist_ok=True)
    m = {
        "total_cycles": 1000, "total_transactions": 200, "transactions_per_cycle": 0.2,
        "avg_latency_cycles": 10, "p50_latency_cycles": 10, "p95_latency_cycles": 12,
        "p99_latency_cycles": 14, "max_latency_cycles": 20,
        "coherence_stalls": 0, "collective_stalls": 0, "directory_misses": 0,
        "deadlock_violations": dv, "memory_violations": mv,
    }
    reasons = {}
    measured = list(REQ13)
    for key, val in (("deadlock_violations", dv), ("memory_violations", mv)):
        if val == "not-collected":
            measured.remove(key)
            reasons[key] = "fixture: not-collected"
    m["_measured"] = measured
    m["_not_collected"] = reasons
    if judgeability is not None:
        m["judgeability"] = judgeability
    if ssp_id is not None:
        m["ssp_id"] = ssp_id
    if ssp_violations is not None:
        m["ssp_violations"] = ssp_violations
    if ssp_judgeable is not None:
        m["ssp_judgeable"] = ssp_judgeable
    if exit_classes is not None:
        m["ssp_exit_classes"] = exit_classes
    with open(os.path.join(d, "metrics.json"), "w", encoding="utf-8") as f:
        json.dump(m, f, ensure_ascii=False, indent=2)
    with open(os.path.join(d, "simulation_config.json"), "w", encoding="utf-8") as f:
        json.dump({"hypothesis_id": hypothesis, "verification_mode": "bounded_random",
                   "verification_scope": "IC3 三态 fixture"}, f, ensure_ascii=False, indent=2)
    open(os.path.join(d, "trace.h5"), "wb").close()
    return d


def render(d):
    subprocess.run([sys.executable, "tools/render_report.py", d],
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    html = open(os.path.join(d, "report.html"), encoding="utf-8").read()
    m = re.search(r'<div class="(bad|ok|warn)"([^>]*)>(.*?)</div>', html, re.S)
    if not m:
        return ("NO_BADGE", "", "")
    attrs = m.group(2)
    text = re.sub(r"<[^>]+>", "", m.group(3)).strip()
    return (m.group(1), text, attrs)


def render_check(d):
    r = subprocess.run([sys.executable, "tools/render_report.py", d, "--check"],
                       capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


def sweep_problems(d):
    return run_sweep.validate_exp(d, require_complete=False)


def ab_check(d):
    r = subprocess.run([sys.executable, "tools/ab_compare.py", d, d, "--check"],
                       capture_output=True, text=True)
    return r.returncode, r.stdout + r.stderr


def expect_badge(name, d, want_state, want_text, forbid_text="",
                 attr_has=None, attr_not=None):
    global problems
    state, text, attrs = render(d)
    if state == "NO_BADGE":
        print(f"  ✗ {name}: 未渲染出 badge"); problems += 1; return
    if state != want_state:
        print(f"  ✗ {name}: badge 态 = {state}(期望 {want_state})· 文本 = {text}")
        problems += 1; return
    if want_text not in text:
        print(f"  ✗ {name}: badge 文本缺「{want_text}」· 实际 = {text}")
        problems += 1; return
    if forbid_text and forbid_text in text:
        print(f"  ✗ {name}: badge 文本**不应**含「{forbid_text}」· 实际 = {text}")
        problems += 1; return
    if attr_has is not None and attr_has not in attrs:
        print(f"  ✗ {name}: badge 属性缺「{attr_has}」· 实际 = {attrs}")
        problems += 1; return
    if attr_not is not None and attr_not in attrs:
        print(f"  ✗ {name}: badge 属性**不应**含「{attr_not}」· 实际 = {attrs}")
        problems += 1; return
    print(f"  ✓ {name}: [{state}] {text}")


def expect_three_tools_red(name, d, want_substr):
    global problems
    rc_r, out_r = render_check(d)
    sweep = sweep_problems(d)
    rc_a, out_a = ab_check(d)
    joined = "\n".join([out_r] + sweep + [out_a])
    if rc_r == 0:
        print(f"  ✗ {name}: render_report --check 应判红"); problems += 1; return
    if not sweep:
        print(f"  ✗ {name}: run_sweep validate_exp 应判红"); problems += 1; return
    if rc_a == 0:
        print(f"  ✗ {name}: ab_compare --check 应判红"); problems += 1; return
    if want_substr not in joined:
        print(f"  ✗ {name}: 三工具输出缺签名「{want_substr}」:\n{joined}")
        problems += 1; return
    print(f"  ✓ {name}: 三工具均按签名「{want_substr}」红")


def expect_no_signature(name, d, sig):
    global problems
    rc_r, out_r = render_check(d)
    sweep = sweep_problems(d)
    rc_a, out_a = ab_check(d)
    joined = "\n".join([out_r] + sweep + [out_a])
    if sig in joined:
        print(f"  ✗ {name}: 不应出现签名「{sig}」:\n{joined}")
        problems += 1; return
    print(f"  ✓ {name}: 无「{sig}」误判")


echo = print
echo("[cep-ic3-states] IC3 报告层三态 fixture(per ADR-CEP-06 SU#3 + SU#13)")

# F1~F4：既有三态 + 连带洞（badge 正则已放宽）
d = make_run("f1", 0, 0)
expect_badge("F1 通过态(dv=0 ∧ mv=0)", d, "ok", "一致性闸门通过", "不适用")
d = make_run("f2", "not-collected", 0)
expect_badge("F2 不适用态(dv=not-collected ∧ mv=0)", d, "warn", "一致性闸门不适用",
             "闸门通过", attr_has='data-reason="not-collected"')
d = make_run("f3", 5, 0)
expect_badge("F3 违例态(dv=5)", d, "bad", "一致性违例")
d = make_run("f4", "not-collected", 5)
expect_badge("F4 连带洞(dv=not-collected ∧ mv=5)", d, "bad", "一致性违例")
expect_three_tools_red("F4 三工具不漏报(not-collected ∧ mv=5)", d, "memory_violations")

# F5：undecidable ∧ dv=0 ∧ mv=0 ⇒ render ⚪；run_sweep / ab_compare 不判绿、不打印「通过」
d = make_run("f5", 0, 0, judgeability="undecidable", ssp_id="x",
             ssp_violations=0, ssp_judgeable=True)
expect_badge("F5 undecidable 不得被读成通过", d, "warn", "undecidable", "通过",
             attr_has='data-reason="undecidable"')
rc_r, out_r = render_check(d)
if rc_r != 0 or "不适用" not in out_r or "通过与" in out_r:
    print(f"  ✗ F5 render_report --check 应输出不适用(rc=0) · rc={rc_r} out={out_r}")
    problems += 1
else:
    print("  ✓ F5 render_report --check 输出不适用")
rc_a, out_a = ab_check(d)
sw = sweep_problems(d)
if not sw or rc_a == 0 or "undecidable" not in "\n".join(sw + [out_a]):
    print(f"  ✗ F5 run_sweep/ab_compare 应不判绿且含 undecidable · sweep={sw} ab={rc_a}/{out_a}")
    problems += 1
elif "通过" in "\n".join(sw + [out_a]):
    print(f"  ✗ F5 run_sweep/ab_compare 不得打印「通过」: {out_a}")
    problems += 1
else:
    print("  ✓ F5 run_sweep/ab_compare 均不判绿且原因含 undecidable")

# F6：与 not-collected 可区分 + 并列
d = make_run("f6a", "not-collected", 0, judgeability="undecidable")
state, text, attrs = render(d)
if state != "warn" or "data-reasons" not in attrs or "undecidable" not in attrs \
        or "not-collected" not in attrs:
    print(f"  ✗ F6a 并列原因缺: state={state} attrs={attrs} text={text}"); problems += 1
else:
    print(f"  ✓ F6a 并列原因: {attrs.strip()}")
d = make_run("f6b", 0, 0, judgeability="undecidable")
expect_badge("F6b 单独 undecidable", d, "warn", "undecidable", "not-collected",
             attr_has='data-reason="undecidable"', attr_not="not-collected")
d = make_run("f6c", "not-collected", 0)
expect_badge("F6c 单独 not-collected", d, "warn", "not-collected", "undecidable",
             attr_has='data-reason="not-collected"', attr_not="undecidable")

# F7：undecidable ∧ mv=5 ⇒ ❌ + 实测数 + undecidable;⛔「协议违例」
d = make_run("f7", 0, 5, judgeability="undecidable", ssp_violations=0,
             ssp_judgeable=True)
expect_badge("F7 undecidable 不得压掉实测违例", d, "bad", "一致性违例")
state, text, attrs = render(d)
if "5" not in text or "undecidable" not in text or "协议违例" in text:
    print(f"  ✗ F7 文案缺实测数/undecidable 或含「协议违例」: {text}"); problems += 1
else:
    print("  ✓ F7 ❌ 含实测数 + undecidable 且无「协议违例」")
expect_three_tools_red("F7 三工具不压掉实测违例", d, "memory_violations")

# F8：含判别子而缺 judgeability（或值越界）⇒ 三处 check 均判红
d = make_run("f8", 0, 0, ssp_id="mesh_cap_ssp")
expect_three_tools_red("F8 判别子绑定必写", d, "F8")
d = make_run("f8b", 0, 0, judgeability="maybe", ssp_id="mesh_cap_ssp")
expect_three_tools_red("F8b judgeability 值越界", d, "judgeability 非法取值")

# F9：单向交叉校验（false ⇒ undecidable；⛔ 用 true 反推 judged）
d = make_run("f9", 0, 0, judgeability="judged", ssp_violations=0,
             ssp_judgeable=False)
expect_three_tools_red("F9 ssp_judgeable==false 但 judged", d, "F9")
d = make_run("f9ok", 0, 0, judgeability="undecidable", ssp_violations=0,
             ssp_judgeable=True)
expect_no_signature("F9 不因 true ∧ undecidable 判红", d, "F9")

# F10：可证伪蕴含（violations>0 ⇒ judgeable==false；undecidable∧v==0 不判红；
#      有 exit_classes 时要求 flow_undeclared>0）
d = make_run("f10a", 0, 0, judgeability="undecidable", ssp_violations=1,
             ssp_judgeable=True)
expect_three_tools_red("F10 violations>0 但 judgeable!=false", d, "F10")
d = make_run("f10b", 0, 0, judgeability="undecidable", ssp_violations=0,
             ssp_judgeable=True, exit_classes={"flow_undeclared": 0})
expect_three_tools_red("F10 undecidable∧v==0 且 flow_undeclared<=0", d, "F10")
d = make_run("f10ok", 0, 0, judgeability="undecidable", ssp_violations=0,
             ssp_judgeable=True)
expect_no_signature("F10 undecidable∧v==0（无 exit_classes）不判红", d, "F10")
d = make_run("f10ok2", 0, 0, judgeability="undecidable", ssp_violations=0,
             ssp_judgeable=True, exit_classes={"flow_undeclared": 3})
expect_no_signature("F10 undecidable∧v==0∧flow_undeclared>0 不判红", d, "F10")

# F11：旧产物（无判别子）不判红；含判别子缺键 ⇒ 红
d = make_run("f11", 0, 0)
rc_r, out_r = render_check(d)
sw = sweep_problems(d)
rc_a, out_a = ab_check(d)
if rc_r != 0 or sw or rc_a != 0:
    print(f"  ✗ F11 旧产物不应判红: render={rc_r}/{out_r} sweep={sw} ab={rc_a}/{out_a}")
    problems += 1
else:
    print("  ✓ F11 旧产物（无判别子）不判红")
d = make_run("f11bad", 0, 0, ssp_violations=0)
expect_three_tools_red("F11 含判别子缺 judgeability 必红", d, "F8")

# AC-11：schema 解析式 fixture
schema = json.load(open(os.path.join(ROOT, "experimental/metrics.schema.json"), encoding="utf-8"))
jprop = (schema.get("properties") or {}).get("judgeability")
if not isinstance(jprop, dict):
    print("  ✗ AC-11 schema 缺 judgeability 属性"); problems += 1
else:
    enum = set(jprop.get("enum") or [])
    if enum != {"judged", "undecidable"}:
        print(f"  ✗ AC-11 judgeability.enum 应恰两值，实得 {sorted(enum)}"); problems += 1
    if "judgeability" in (schema.get("required") or []):
        print("  ✗ AC-11 judgeability ⛔ 不得进 required"); problems += 1
    if "不得读成通过" not in str(jprop.get("description", "")):
        print("  ✗ AC-11 description 未含「不得读成通过」"); problems += 1
    if not ({"judged", "undecidable"} == enum) or "judgeability" in (schema.get("required") or []):
        pass
    elif "不得读成通过" in str(jprop.get("description", "")):
        print("  ✓ AC-11 schema 解析：judgeability 在 properties / enum 恰两值 / 不在 required")

if problems:
    print(f"✗ IC3 三态 fixture 失败:{problems} 项", file=sys.stderr)
    sys.exit(1)
print("✓ IC3 三态 fixture 全部通过（F1~F11 + AC-11 schema 解析）")
PY
