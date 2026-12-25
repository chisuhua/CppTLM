#!/usr/bin/env bash
# scripts/test/cep_iag_gate_reconcile_check.sh
#   —— IAG 族(实例级装配闸)**执行臂**的对账闸 + 决定性变异
#
# 背景(per 台账 Entry #379 / architect 方案 `.rddf/reviews/cep-cli-iag-gate-alignment.md`):
#   IAG 族(`[IAG-01]`~`[IAG-08]`)此前**只被测试侧调用** ⇒ 装配路径**不拦** ⇒ 「只测不拦」。
#   本 change 补上**两臂**:① 装配路径臂(`src/core/module_factory.cc`)② 离线 CLI 臂
#   (`examples/cep_instance_assembly_gate.cc`)⇒ 两臂**共用同一份**判据实现与加载规则。
#
# 本闸的判据(每条可机器判,⛔ 不断言 rc≠0):
#   C1 装配路径臂存在(调用 `run_instance_assembly_gate`)
#   C2 离线 CLI 臂存在(调用 `run_instance_assembly_gate`)
#   C3 两臂**共用加载器**(`load_instance_assembly_inputs`)⇒ 禁双实现
#   C4 判据本体**纯追加**(`instance_assembly_gate.hh` 的删除列 == 0 ⇒ 未改口径;
#      ⚠️ 2026-11-27 Entry #562 由「零 diff」放宽 —— 「新增判据维度」必然改文件;
#      判别力由 **M3a/M3b** 见证)
#   C5 离线 CLI 已注册(`add_executable` + `add_test`)
#   C6 `validate_topology` 的 **IAG 第二段**在命令面内,且 CEP config 清单 == 磁盘实数
#   C7 装配路径臂位于**模块创建之前**(行序早于 hierarchy 解析 ⇒ 失败时零副作用)
#
# 决定性变异(影子树 + 临时 config,⛔ 不动真实仓):
#   M1 破坏 config(bridge → 未声明实例)⇒ CLI 必红且**按签名** `[IAG-02]`
#   M2 摘掉 `validate_topology` 的 IAG 段 ⇒ C6 必红
#   M3 C4 的判别力:改既有行 ⇒ 红 · 纯追加 ⇒ 绿(2026-11-27 补)
#
# 退出码: 0 = 全绿 · 1 = 有 FAIL · 2 = 环境缺失(CLI 未编译 / 影子树 helper 缺失)
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT" || exit 2

BUILD_DIR="${BUILD_DIR:-build}"
CLI="$BUILD_DIR/bin/examples/cep_instance_assembly_gate"
# 影子路径：默认 `mktemp -d`（⛔ 不用固定字面量 —— 同闸并发会互踩；⛔ 不用 `$$` ——
# 容器共享 hostPath 的 /tmp 而 PID namespace 各自从 1 起 ⇒ PID 会撞）。
# `SHADOW_ROOT` 显式覆盖时**不删**其目录（只清理自己创建的）。
_shadow_base="${TMPDIR:-/tmp/opencode}"; mkdir -p "$_shadow_base" 2>/dev/null || true
if [ -n "${SHADOW_ROOT:-}" ]; then SHADOW="$SHADOW_ROOT"; _own_shadow=0
else SHADOW="$(mktemp -d "$_shadow_base/cep-iag-gate-reconcile.XXXXXX")"; _own_shadow=1; fi
_cleanup_shadow() { [ "${_own_shadow:-0}" = 1 ] && rm -rf -- "$SHADOW"; [ -n "${BROKEN:-}" ] && rm -f -- "$BROKEN"; }
trap _cleanup_shadow EXIT
echo "[shadow] $SHADOW"


MF="src/core/module_factory.cc"
CLI_SRC="examples/cep_instance_assembly_gate.cc"
LOADER="include/tlm_legacy/cep/instance_assembly_loader.hh"
GATE_HH="include/tlm_legacy/cep/instance_assembly_gate.hh"
CMK_SCRIPTS="scripts/CMakeLists.txt"
CMK_EXAMPLES="examples/CMakeLists.txt"

pass=0
fail=0
ok() { echo "  ✅ $1"; pass=$((pass + 1)); }
ng() { echo "  ❌ $1"; fail=$((fail + 1)); }
say() { echo "FAIL $1 $2 :: $3"; }

if [[ ! -x "$CLI" ]]; then
    echo "MISSING CLI :: $CLI(未编译 —— 请先 cmake --build $BUILD_DIR)"; exit 2
fi
if [[ ! -f "scripts/test/cep_test_shadow.sh" ]]; then
    echo "MISSING helper :: scripts/test/cep_test_shadow.sh"; exit 2
fi
# shellcheck source=/dev/null
source scripts/test/cep_test_shadow.sh

echo "═══ IAG 执行臂 · 对账闸(7 条判据 + 2 条决定性变异)═══"

# 真实仓 6 个文件的**字节指纹**(变异前后比对)
fp_real() { sha256sum "$MF" "$CLI_SRC" "$LOADER" "$GATE_HH" "$CMK_SCRIPTS" "$CMK_EXAMPLES" 2>/dev/null | awk '{print $1}' | tr '\n' ' '; }
FP_BEFORE="$(fp_real)"

# ── C1 / C2 / C3 · 两臂存在且共用实现与加载器 ────────────────────────────
for pair in "C1|$MF|装配路径臂" "C2|$CLI_SRC|离线 CLI 臂"; do
    cid="${pair%%|*}"; rest="${pair#*|}"; f="${rest%%|*}"; label="${rest#*|}"
    if grep -q 'run_instance_assembly_gate' "$f" 2>/dev/null; then
        ok "$cid $label 调用「run_instance_assembly_gate」"
    else
        ng "$cid $label 未调用 `run_instance_assembly_gate`"
        say "$cid" "执行臂缺失" "$label($f)内无 run_instance_assembly_gate 调用"
    fi
done

if grep -q 'load_instance_assembly_inputs' "$MF" && grep -q 'load_instance_assembly_inputs' "$CLI_SRC"; then
    ok "C3 两臂共用加载器「load_instance_assembly_inputs」"
else
    ng "C3 两臂未共用加载器"
    say "C3" "双实现" "装配臂/CLI 臂未同时使用 load_instance_assembly_inputs"
fi

# ── C4 的判据函数（抽出来 ⇒ 可被 **M3 变异**直接调用）────────────────────
#   · 单参模式：实仓文件 —— `git diff --numstat` 的**删除列**
#   · 双参模式：两个文件做 `git diff --no-index --numstat`（影子树 / 变异副本用）
#     返回值 = 删除行数（0 ⇒ 纯追加）
c4_deletions() {
    if [ $# -eq 1 ]; then
        git diff --numstat -- "$1" 2>/dev/null | awk '{print $2}'
    else
        git diff --no-index --numstat -- "$1" "$2" 2>/dev/null | awk '{print $2}'
    fi
}

# ── C4 · 判据本体**纯追加**（⛔ 不得改口径）──────────────────────────────
#   ⚠️ 2026-11-27（台账 **Entry #562** · `[IAG-10]` 引入后修改）：
#      原判据 = 「`instance_assembly_gate.hh` **零 diff**」⇒ 它把「文件被改」当作
#      「判据口径漂移」的**代理**。但**新增一个判据维度**（`[IAG-10]`：实例 `family` ×
#      SSP `source` 一致性）**必然**要求改该文件 ⇒ 原判据把「合法扩展」与「口径漂移」
#      判成同一件事 ⇒ **判据与被守护的边界错位**（与 C4 的原意相反）。
#   ⇒ 改为**可机器判且语义准确**的形式：**删除列 == 0**（= 纯追加）⇒
#      · 改/删既有行（= 改口径）⇒ 删除列 > 0 ⇒ **红**
#      · 新增独立块（= 新增维度）⇒ 删除列 == 0 ⇒ **绿**
#   ⚠️ 判别力由**变异 M3** 见证（见文件末段：破坏既有判据行 ⇒ C4 必红）。
_c4_del="$(c4_deletions "$GATE_HH")"
_c4_del="${_c4_del:-0}"
if [ "$_c4_del" = "0" ]; then
    ok "C4 判据本体「instance_assembly_gate.hh」**纯追加**（删除列 0 ⇒ 未改口径）"
else
    ng "C4 判据本体被改口径"
    say "C4" "口径漂移" "$GATE_HH 有 $_c4_del 行删除(只允许**纯追加**新增维度)"
fi

# ── C5 · CLI 注册 ───────────────────────────────────────────────────────
if grep -q 'add_executable(cep_instance_assembly_gate' "$CMK_EXAMPLES" &&
   grep -q 'add_test(NAME cep_instance_assembly_gate' "$CMK_EXAMPLES"; then
    ok "C5 离线 CLI 已注册(add_executable + add_test)"
else
    ng "C5 离线 CLI 未注册"
    say "C5" "注册缺失" "$CMK_EXAMPLES 内缺 add_executable/add_test(cep_instance_assembly_gate)"
fi

# ── C6 · validate_topology 的 IAG 第二段 + CEP config 清单 ──────────────
check_c6() {
    local f="$1"
    # ① 组合 target 的命令面必须含 IAG 段
    python3 - "$f" <<'PY'
import re, sys
t = open(sys.argv[1], encoding='utf-8').read()
m = re.search(r'add_custom_target\(\s*validate_topology(.*?)\n\s*\)', t, re.S)
if not m:
    print("NO_TARGET"); sys.exit(1)
body = m.group(1)
if '${CPPTLM_CEP_VALIDATION_COMMANDS}' not in body:
    print("NO_IAG_SEGMENT"); sys.exit(1)
cm = re.search(r'set\(CPPTLM_CEP_VALIDATION_CONFIGS(.*?)\)', t, re.S)
if not cm:
    print("NO_CONFIG_LIST"); sys.exit(1)
n = len(re.findall(r'configs/cep_[A-Za-z0-9_]+\.json', cm.group(1)))
print(f"COUNT={n}")
PY
}
c6_out="$(check_c6 "$CMK_SCRIPTS")"
# ⚠️ 2026-11-27(change `cep-topology-synthesis` · Entry #564)：**排除 provenance 旁挂件**。
#    生成器（`tools/ssp_gen_topology.py`）在产物旁写 `<out>.provenance.json`（字段级来源）；
#    它**不是** config ⇒ `ls configs/cep_*.json` 这个**代理判据**必须排除该后缀，
#    ⛔ 否则「生成物入库」与「C6 对账」互斥。⚠️ 排除**只按后缀**（`.provenance.json`）⇒
#    未登记的真 config 仍然会被计入 ⇒ 判别力不减（见下方 negative 自检）。
disk_n=$(ls -1 configs/cep_*.json | grep -v '\.provenance\.json$' | wc -l)
# negative 自检：若磁盘上存在**非 provenance** 且**未登记**的 cep config，上面的计数必然不等 ⇒ 红。
if [[ "$c6_out" == COUNT=* ]]; then
    declared="${c6_out#COUNT=}"
    if [[ "$declared" == "$disk_n" ]]; then
        ok "C6 IAG 第二段在命令面内 + CEP config 清单($declared) == 磁盘实数($disk_n)"
    else
        ng "C6 CEP config 清单与磁盘不符"
        say "C6" "登记缺口" "清单声明 $declared 份,磁盘实数 $disk_n 份"
    fi
else
    ng "C6 validate_topology 缺 IAG 段"
    say "C6" "挂点失效" "检查结果: $c6_out"
fi

# ── C7 · 装配路径臂位于模块创建之前 ────────────────────────────────────
arm_line=$(grep -n 'run_instance_assembly_gate' "$MF" | head -1 | cut -d: -f1)
create_line=$(grep -n '^    // 2\. 创建所有模块实例' "$MF" | head -1 | cut -d: -f1)
if [[ -n "${arm_line:-}" && -n "${create_line:-}" && "$arm_line" -lt "$create_line" ]]; then
    ok "C7 装配路径臂(行 $arm_line)早于模块创建段(行 $create_line)⇒ 失败时零副作用"
else
    ng "C7 装配路径臂位置不早于模块创建"
    say "C7" "位置错误" "臂行号=${arm_line:-?} vs 模块创建段=${create_line:-?}"
fi

# ── M1 · 决定性变异(行为级):破坏 config ⇒ CLI 按 [IAG-02] 红 ───────────
_iag_base="${TMPDIR:-/tmp/opencode}"; mkdir -p "$_iag_base" 2>/dev/null || true
BROKEN="$(mktemp "$_iag_base/iag_broken_XXXXXX.json")"
python3 - "$BROKEN" <<'PY'
import json, sys
c = json.load(open('configs/cep_chi_rnf_pe_minimal.json', encoding='utf-8'))
c['cep']['bridges'][0]['protocol_instance'] = 'not_declared_xyz'
json.dump(c, open(sys.argv[1], 'w', encoding='utf-8'), ensure_ascii=False)
PY
out="$("$CLI" "$BROKEN" 2>&1)"; rc=$?
if [[ $rc -eq 1 ]] && grep -qF '[IAG-02]' <<<"$out"; then
    ok "M1 破坏 config ⇒ CLI 按签名「[IAG-02]」红(rc=$rc)"
else
    ng "M1 破坏 config 未按 [IAG-02] 红(rc=$rc)"
    say "M1" "闸无牙" "输出: $(head -3 <<<"$out" | tr '\n' ' ')"
fi
out2="$("$CLI" configs/cep_chi_rnf_pe_minimal.json 2>&1)"; rc2=$?
if [[ $rc2 -eq 0 ]]; then
    ok "M1 还原后绿(rc=0)"
else
    ng "M1 还原后未绿(rc=$rc2)"
    say "M1" "还原失败" "输出: $(head -3 <<<"$out2" | tr '\n' ' ')"
fi
rm -f "$BROKEN"

# ── M2 · 决定性变异(源码级 · 影子树):摘掉 IAG 段 ⇒ C6 红 ───────────────
cep_shadow_reset "$SHADOW" "$CMK_SCRIPTS" "$CMK_EXAMPLES" "$MF" "$CLI_SRC" "$LOADER" "$GATE_HH"
python3 - "$SHADOW/$CMK_SCRIPTS" <<'PY'
import re, sys
p = sys.argv[1]
t = open(p, encoding='utf-8').read()
t2 = t.replace('        ${CPPTLM_CEP_VALIDATION_COMMANDS}\n', '')
assert t2 != t, "变异未生效:未找到 IAG 段行"
open(p, 'w', encoding='utf-8').write(t2)
PY
m2_out="$(check_c6 "$SHADOW/$CMK_SCRIPTS")"
if [[ "$m2_out" == "NO_IAG_SEGMENT" ]]; then
    ok "M2 摘掉 IAG 段 ⇒ 对账判据红(NO_IAG_SEGMENT)"
else
    ng "M2 摘掉 IAG 段后对账判据未红"
    say "M2" "闸无牙" "检查结果: $m2_out"
fi
cep_shadow_reset "$SHADOW" "$CMK_SCRIPTS" "$CMK_EXAMPLES" "$MF" "$CLI_SRC" "$LOADER" "$GATE_HH"
m2_out2="$(check_c6 "$SHADOW/$CMK_SCRIPTS")"
if [[ "$m2_out2" == COUNT=* ]]; then
    ok "M2 还原后绿"
else
    ng "M2 还原后未绿"
    say "M2" "还原失败" "检查结果: $m2_out2"
fi

# ── M3 · C4 的**判别力**（2026-11-27 · 台账 Entry #562 · C4 由「零 diff」改为「纯追加」后补）
#    原实现是「文件零 diff」⇒ 与「**新增判据维度**」直接冲突（必然改文件）⇒ 改为「删除列 == 0」。
#    ⚠️ 放宽判据**必须**同时证明仍有牙 ⇒ 两条对照：
#      M3a 变**既有**一行（= 改口径）⇒ 删除列 > 0 ⇒ C4 **必红**
#      M3b **纯追加**一段（= 新增维度）⇒ 删除列 == 0 ⇒ C4 **必绿**
_m3_dir="$(mktemp -d "$_shadow_base/cep-c4-m3.XXXXXX")"
cp "$GATE_HH" "$_m3_dir/mutated.hh"
cp "$GATE_HH" "$_m3_dir/appended.hh"
python3 - "$_m3_dir/mutated.hh" "$_m3_dir/appended.hh" <<'STEOF'
import sys
mut, app = sys.argv[1], sys.argv[2]
src = open(mut, encoding="utf-8").read()
# M3a：改**既有**判据行（把 `[IAG-01]` 的 tag 改成 `[IAG-01x]`；只改一处 ⇒ 1 删 1 增）
assert "[IAG-01]" in src
open(mut, "w", encoding="utf-8").write(src.replace("[IAG-01]", "[IAG-01x]", 1))
# M3b：**纯追加**（文件末尾加一行注释 ⇒ 0 删 1 增）
open(app, "w", encoding="utf-8").write(src + "// M3b: 纯追加一行（模拟「新增判据维度」）\n")
STEOF
_m3a="$(c4_deletions "$GATE_HH" "$_m3_dir/mutated.hh")"; _m3a="${_m3a:-0}"
_m3b="$(c4_deletions "$GATE_HH" "$_m3_dir/appended.hh")"; _m3b="${_m3b:-0}"
if [ "$_m3a" -gt 0 ]; then
    ok "M3a 改既有判据行 ⇒ 删除列 $_m3a > 0 ⇒ C4 **必红**(仍能抓口径漂移)"
else
    ng "M3a 改既有判据行却被判为纯追加(C4 无牙)"
    say "M3a" "闸无牙" "删除列=$_m3a"
fi
if [ "$_m3b" = "0" ]; then
    ok "M3b 纯追加 ⇒ 删除列 0 ⇒ C4 **必绿**(允许新增判据维度)"
else
    ng "M3b 纯追加却被判为改口径(C4 误伤合法扩展)"
    say "M3b" "误伤" "删除列=$_m3b"
fi
rm -rf -- "$_m3_dir"

# ── 真实仓零改动(**字节指纹前后比对**)────────────────────────────────────
# ⚠️ 不得用「工作区必须干净」作判据 —— 实施期本就有未提交改动 ⇒ 改用指纹前后比对。
if [[ "$(fp_real)" == "$FP_BEFORE" ]]; then
    ok "真实仓 6 个文件字节不变(变异只在影子树 / 临时文件)"
else
    ng "真实仓文件被改动(变异隔离失效)"
    say "ISOLATION" "变异越界" "真实仓文件字节指纹前后不等"
fi

echo "───────────────────────────────────────────────"
echo "  通过 $pass · 失败 $fail"
[[ $fail -eq 0 ]] || exit 1
echo "✅ cep_iag_gate_reconcile_check 全绿(7 条判据 + 4 条决定性变异: M1 · M2 · M3a · M3b)"
