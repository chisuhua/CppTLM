#!/usr/bin/env bash
# scripts/test/cep_spec_tools_consistency_check.sh
# **spec ↔ 实现一致性闸**(change `cep-ssp-l3-judgeability` · AC-21)
#
# 把 `ADR-CEP-06` SU#13 §⑧ 的「主 spec 同批对齐」做成可机判:
#   tools 支持 `undecidable`  ⇔  三个 spec 面含对应分支:
#     ① cep-ssp-runtime   含 `judgeability`（新增 requirement）
#     ② cep-core-contracts 含 `undecidable`（IC3 场景分支）
#     ③ cep-ssp-e2e-demo   含「运行期被消费」（verification_scope 条件化分支）
#   ⚠️ 归档前分支在 active change 的 delta spec 里（同批落盘）；归档后并入 main spec。
#      本闸取「main spec + active change delta」的**有效文本**判定，两侧任一不一致 ⇒ 红。
#
# 用法:
#   bash scripts/test/cep_spec_tools_consistency_check.sh
#   bash scripts/test/cep_spec_tools_consistency_check.sh --mutations   # 反向 fixture（影子副本）
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT"

MUTATIONS=0
[[ "${1:-}" == "--mutations" ]] && MUTATIONS=1

check_root() {
    python3 - "$1" <<'PY'
import glob, os, sys
root = sys.argv[1]

def spec_text(cap):
    paths = [os.path.join(root, "openspec/specs", cap, "spec.md")]
    paths += sorted(glob.glob(os.path.join(root, "openspec/changes/*/specs", cap, "spec.md")))
    texts = []
    for p in paths:
        if os.path.isfile(p):
            texts.append(open(p, encoding="utf-8").read())
    return "\n".join(texts)

tools = ["tools/render_report.py", "tools/run_sweep.py", "tools/ab_compare.py"]
tool_ok = True
for t in tools:
    p = os.path.join(root, t)
    if not os.path.isfile(p) or "undecidable" not in open(p, encoding="utf-8").read():
        print(f"✗ 工具未支持 undecidable: {t}", file=sys.stderr)
        tool_ok = False

runtime_ok = "judgeability" in spec_text("cep-ssp-runtime")
core_ok = "undecidable" in spec_text("cep-core-contracts")
demo_ok = "运行期被消费" in spec_text("cep-ssp-e2e-demo")
spec_ok = runtime_ok and core_ok and demo_ok

if not runtime_ok:
    print("✗ cep-ssp-runtime 缺 judgeability 分支", file=sys.stderr)
if not core_ok:
    print("✗ cep-core-contracts 缺 undecidable 分支", file=sys.stderr)
if not demo_ok:
    print("✗ cep-ssp-e2e-demo 缺「运行期被消费」条件化分支", file=sys.stderr)

if tool_ok and not spec_ok:
    print("✗ spec↔实现不一致: tools 支持 undecidable 但 spec 分支缺失", file=sys.stderr)
    sys.exit(1)
if spec_ok and not tool_ok:
    print("✗ spec↔实现不一致: spec 含分支但 tools 未支持 undecidable", file=sys.stderr)
    sys.exit(1)
if not tool_ok or not spec_ok:
    print("✗ spec↔实现一致性闸未通过", file=sys.stderr)
    sys.exit(1)
print("✓ spec↔实现一致: tools 支持 undecidable ⇔ 三个 spec 面含对应分支")
PY
}

check_root "$ROOT" || exit 1

if [[ "$MUTATIONS" -eq 1 ]]; then
    tmp="$(mktemp -d /tmp/opencode/cep-spec-tools-XXXXXX)"
    trap 'rm -rf "$tmp"' EXIT
    mutate_case() {
        local label="$1" pyexpr="$2"
        rm -rf "$tmp/root"
        mkdir -p "$tmp/root/tools" "$tmp/root/openspec"
        cp tools/render_report.py tools/run_sweep.py tools/ab_compare.py "$tmp/root/tools/"
        cp -a openspec/specs "$tmp/root/openspec/"
        mkdir -p "$tmp/root/openspec/changes/cep-ssp-l3-judgeability"
        cp -a openspec/changes/cep-ssp-l3-judgeability/specs "$tmp/root/openspec/changes/cep-ssp-l3-judgeability/"
        python3 - "$tmp/root" <<PY
import glob, os, sys
root = sys.argv[1]
$pyexpr
PY
        if check_root "$tmp/root" >/dev/null 2>&1; then
            echo "✗ 变异「$label」未变红" >&2
            exit 1
        fi
        echo "  ✓ 变异「$label」按签名红"
    }
    echo "── spec↔实现一致性闸 反向 fixture ──"
    mutate_case "删 cep-ssp-runtime 的 judgeability" "
for p in glob.glob(os.path.join(root,'openspec/**/cep-ssp-runtime/spec.md'), recursive=True):
    s=open(p,encoding='utf-8').read().replace('judgeability','judgeX')
    open(p,'w',encoding='utf-8').write(s)
"
    mutate_case "删 cep-core-contracts 的 undecidable" "
for p in glob.glob(os.path.join(root,'openspec/**/cep-core-contracts/spec.md'), recursive=True):
    s=open(p,encoding='utf-8').read().replace('undecidable','undecX')
    open(p,'w',encoding='utf-8').write(s)
"
    mutate_case "删 cep-ssp-e2e-demo 的 运行期被消费" "
for p in glob.glob(os.path.join(root,'openspec/**/cep-ssp-e2e-demo/spec.md'), recursive=True):
    s=open(p,encoding='utf-8').read().replace('运行期被消费','运行期X')
    open(p,'w',encoding='utf-8').write(s)
"
    mutate_case "tools 撤掉 undecidable 支持" "
p=os.path.join(root,'tools/render_report.py')
s=open(p,encoding='utf-8').read().replace('undecidable','undecX')
open(p,'w',encoding='utf-8').write(s)
"
    echo "✓ spec↔实现一致性闸反向 fixture 全部按签名红"
fi
