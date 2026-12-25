#!/usr/bin/env bash
# scripts/test/cep_ssp_layout_check.sh
# **SSP 声明面定位面**(`cep.ssps` 四形态 + 10 条布局规则)的契约闸
# (change `cep-ssp-config-surface` · 台账 Entry #566 · 判据 = 红因码 `SSPCFG-01..12`)
#
# 判据纪律(per 仓内既有纪律「rc≠0 不构成红因」):
#   ⛔ 本闸**只认红因码命中** —— 每条规则都断言输出含 `SSPCFG-xx`;⛔ 不断言「退出码非零」。
#
# 判据清单:
#   J1  10 条规则 × **红因签名**(每条 ≥1 条 fixture)
#   J2  正控:合规目录 ⇒ `SSPCFG-OK`
#   J3  **零残留**:代码域内旧路径字面量命中数 == 0
#   J4  **空 glob 断言有牙**:影子树里清空 `std/` ⇒ 冻结闸须报 `FROZEN_GLOB_EMPTY`
#   J5  **用户面不污染既有闸**:`configs/cep/user/` 放畸形 json ⇒ 类型注册闸仍绿
#   J6  ≥2 条**决定性变异**(桩替换 ⇒ 本闸必红)—— 证明 J1/J4 的判据有牙
#   J7  **表述纪律**:产物文件零禁词(只扫产物 · 排除禁令语境行)
#
# 作者: CppTLM Team / 日期: 2026-11-28
#
# 用法:
#   bash scripts/test/cep_ssp_layout_check.sh
#   SSP_SURFACE_CLI=<path> bash scripts/test/cep_ssp_layout_check.sh    # 判别力自检(桩 CLI)
#   CEP_FREEZE_CHECK=<path> bash scripts/test/cep_ssp_layout_check.sh # 判别力自检(桩冻结闸)
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT" || exit 2

BUILD_DIR="${BUILD_DIR:-build}"
CLI="${SSP_SURFACE_CLI:-$BUILD_DIR/bin/examples/cep_ssp_surface_gate}"
FREEZE_CHECK="${CEP_FREEZE_CHECK:-$ROOT/scripts/test/cep_freeze_check.sh}"
TYPE_CHECK="${TYPE_CHECK:-$ROOT/scripts/test/config_type_registration_check.sh}"

PASS=0; FAIL=0
ok()  { PASS=$((PASS+1)); printf '  \033[0;32m✓\033[0m %s\n' "$*"; }
bad() { FAIL=$((FAIL+1)); printf '  \033[0;31m✗\033[0m %s\n' "$*"; }

BASE="${TMPDIR:-/tmp/opencode}"; mkdir -p "$BASE" 2>/dev/null || true
WORK="$(mktemp -d "$BASE/cep-ssp-layout.XXXXXX")" || exit 2
cleanup() { rm -rf -- "$WORK"; }
trap cleanup EXIT

if [ ! -x "$CLI" ]; then
    echo "  \033[0;31m✗\033[0m 缺 CLI: $CLI(先 cmake --build $BUILD_DIR --target cep_ssp_surface_gate)"
    exit 2
fi

# 造 fixture:声明件(doc 形态)
mk_doc() {  # $1 = 目标文件 · $2 = id · $3 = source(可空)
    python3 - "$1" "$2" "$3" <<'PY'
import json, sys
path, sid, src = sys.argv[1], sys.argv[2], sys.argv[3]
item = {"id": sid}
if src:
    item["source"] = src
doc = {"schema": "cep-ssp-declaration/v1", "ssps": [item]}
with open(path, "w", encoding="utf-8") as f:
    json.dump(doc, f, ensure_ascii=False, indent=2)
PY
}

# 判据:违规输入 ⇒ 必须命中指定红因码
expect_code() {  # $1 = 期望码 · $2 = 用例名 · $3 = 声明源
    local want="$1" name="$2" src="$3"
    local out rc
    out="$("$CLI" "$src" 2>&1)"; rc=$?
    if printf '%s' "$out" | grep -qF "$want"; then
        ok "$name ⇒ $want"
    else
        bad "$name 期望命中 $want,实得 rc=$rc 输出: $(printf '%s' "$out" | head -1)"
    fi
}

echo "── J1 · 10 条规则 × 红因签名 ──"

# SSPCFG-02 · 其它子目录
D="$WORK/j02a"; mkdir -p "$D/std" "$D/other"
mk_doc "$D/std/a.json" a ""
mk_doc "$D/other/b.json" b ""
expect_code "SSPCFG-02" "J1-02a 出现 std/user 之外的子目录" "$D"

# SSPCFG-02 · 根级 .json
D="$WORK/j02b"; mkdir -p "$D/std"
mk_doc "$D/std/a.json" a ""
mk_doc "$D/root.json" r ""
expect_code "SSPCFG-02" "J1-02b 根级 .json" "$D"

# SSPCFG-11 · std/ 下的子目录
D="$WORK/j11"; mkdir -p "$D/std/sub"
mk_doc "$D/std/a.json" a ""
expect_code "SSPCFG-11" "J1-11 std/ 下的子目录(不递归但不静默忽略)" "$D"

# SSPCFG-01 · 缺 std/
D="$WORK/j01a"; mkdir -p "$D/user"
mk_doc "$D/user/u.json" u "user_defined"
expect_code "SSPCFG-01" "J1-01a 缺 std/ 子目录" "$D"

# SSPCFG-01 · std/ 解析出 0 个 SSP
D="$WORK/j01b"; mkdir -p "$D/std"
printf '{"schema":"cep-ssp-declaration/v1","ssps":[]}' > "$D/std/a.json"
expect_code "SSPCFG-01" "J1-01b std/ 解析出 0 个 SSP" "$D"

# SSPCFG-03 · 内联数组
expect_code "SSPCFG-03" "J1-03 内联数组(非对象)" "[]"

# SSPCFG-04 · std/ 是 symlink
#   ⚠️ 声明根 = `$D/decl`(**不是** `$D`):symlink 的**目标**必须落在声明根**之外** ——
#      否则目标会先命中「其它子目录」/「根级 .json」(SSPCFG-02)。
D="$WORK/j04"; mkdir -p "$D/outside" "$D/decl"
mk_doc "$D/outside/a.json" a ""
ln -s "$D/outside" "$D/decl/std"
expect_code "SSPCFG-04" "J1-04 std/ 是符号链接(逃逸)" "$D/decl"

# SSPCFG-05 · 条目是 symlink(目标同样必须在声明根**之外**)
D="$WORK/j05"; mkdir -p "$D/decl/std"
mk_doc "$D/decl/std/a.json" a ""
mk_doc "$D/outside.json" o ""
ln -s "$D/outside.json" "$D/decl/std/b.json"
expect_code "SSPCFG-05" "J1-05 声明条目是符号链接" "$D/decl"

# SSPCFG-06 · 非 .json 扩展名
D="$WORK/j06"; mkdir -p "$D/std"
mk_doc "$D/std/a.json" a ""
cp "$D/std/a.json" "$D/std/b.JSON"
expect_code "SSPCFG-06" "J1-06 非 .json 扩展名(含 .JSON)" "$D"

# SSPCFG-07 · std/ 条目带 source: user_defined
D="$WORK/j07"; mkdir -p "$D/std"
mk_doc "$D/std/a.json" a "user_defined"
expect_code "SSPCFG-07" "J1-07 std/ 条目带 user_defined" "$D"

# SSPCFG-08 · user/ 条目缺 source
D="$WORK/j08"; mkdir -p "$D/std" "$D/user"
mk_doc "$D/std/a.json" a ""
mk_doc "$D/user/u.json" u ""
expect_code "SSPCFG-08" "J1-08 user/ 条目缺 source" "$D"

# SSPCFG-09 · 跨文件 id 重复
D="$WORK/j09"; mkdir -p "$D/std" "$D/user"
mk_doc "$D/std/a.json" same ""
mk_doc "$D/user/u.json" same "user_defined"
expect_code "SSPCFG-09" "J1-09 跨文件 id 重复" "$D"

# SSPCFG-10 · 给定根含 .. 段
D="$WORK/j10"; mkdir -p "$D/std"
mk_doc "$D/std/a.json" a ""
expect_code "SSPCFG-10" "J1-10 给定根含 '..' 段(冻结逃逸封堵)" "$D/std/.."

# SSPCFG-12 · 显式文件不存在
expect_code "SSPCFG-12" "J1-12a 显式声明源不存在" "$WORK/no-such-file.json"

# SSPCFG-12 · 畸形 JSON
D="$WORK/j12"; mkdir -p "$D/std"
printf '{ broken' > "$D/std/a.json"
expect_code "SSPCFG-12" "J1-12b 声明件 JSON 畸形" "$D"

# SSPCFG-12 · 形状不合(缺 ssps 数组)⇒ ⛔ 不得静默跳过(否则该件条目不进合并文档)
D="$WORK/j12c"; mkdir -p "$D/std"
printf '{"schema":"cep-ssp-declaration/v1"}' > "$D/std/a.json"
expect_code "SSPCFG-12" "J1-12c 声明件形状不合(缺 ssps 数组)" "$D"

echo "── J2 · 正控:合规目录 ⇒ SSPCFG-OK ──"
D="$WORK/ok"; mkdir -p "$D/std" "$D/user"
mk_doc "$D/std/a.json" a ""
mk_doc "$D/user/u.json" u "user_defined"
out="$("$CLI" "$D" 2>&1)"
if printf '%s' "$out" | grep -q "SSPCFG-OK ssps=2"; then
    ok "J2 合规目录 ⇒ SSPCFG-OK ssps=2"
else
    bad "J2 正控失败: $out"
fi

echo "── J3 · 零残留(旧路径字面量) ──"
#   代码域 = include/ src/ test/ scripts/ tools/ configs/ examples/
#   豁免 = 冻结 ADR/spec 与评审记录(历史记述,非消费面)
#   ⚠️ **判据只抓「承重位置」的残留** ⇒ 过滤三类非承重命中(豁免清单**逐条**列出):
#     ① **注释行**(C++ 的 `//` / `*`、bash 的 `#`)—— 迁移说明不是消费面;
#     ② **判据自身**(本文件内含该字面量 ⇒ 否则自我命中 ⇒ 判据恒红);
#     ③ **死路径登记表** `scripts/test/cep_doc_ref_check.sh` 的 `VIRTUAL_PATHS`
#        —— 它**必须**写着已迁出的路径(那正是「登记」的含义)⇒ 属闸的**数据**而非消费面。
#   ⛔ 除此之外**不豁免任何**代码 / 配置 / 数据位置。
resid=$(grep -rn "include/tlm_legacy/cep/ssps.json" include/ src/ test/ scripts/ tools/ configs/ examples/ 2>/dev/null \
        | grep -vF "scripts/test/cep_ssp_layout_check.sh" \
        | grep -vF "scripts/test/cep_doc_ref_check.sh" \
        | grep -vE ':[0-9]+:[[:space:]]*(//|#|\*)' | wc -l)
if [ "$resid" -eq 0 ]; then
    ok "J3 代码域内旧路径**承重**命中数 = 0(注释与判据自身除外)"
else
    bad "J3 残留命中数 = $resid(须 0)"
    grep -rn "include/tlm_legacy/cep/ssps.json" include/ src/ test/ scripts/ tools/ configs/ examples/ 2>/dev/null \
        | grep -vF "scripts/test/cep_ssp_layout_check.sh" \
        | grep -vF "scripts/test/cep_doc_ref_check.sh" \
        | grep -vE ':[0-9]+:[[:space:]]*(//|#|\*)' | head -5
fi

echo "── J4 · 空 glob 断言有牙(影子树 · 零仓库污染) ──"
SHADOW="$WORK/shadow"
mkdir -p "$SHADOW/scripts/test" "$SHADOW/docs/implementation" "$SHADOW/configs/cep/std" "$SHADOW/configs/cep/user"
cp "$FREEZE_CHECK" "$SHADOW/scripts/test/cep_freeze_check.sh"
#   影子清单:**globs 与脚本逐条相等**(否则 C-1a「范围一致性」会先红 ⇒ 走不到空 glob 断言)、
#   artifacts 置空(影子树本来就没有被冻件 ⇒ 不制造 missing 噪音)
python3 - "$SHADOW/scripts/test/cep_freeze_check.sh" "$SHADOW/docs/implementation/2026-10-21-cep-stage0-freeze-manifest.json" <<'PYMAN'
import json, re, sys
script, out = sys.argv[1], sys.argv[2]
src = open(script, encoding="utf-8").read()
m = re.search(r"FROZEN_GLOBS=\((.*?)\n\)", src, re.S)
if not m:
    print("影子清单:脚本里找不到 FROZEN_GLOBS 数组", file=sys.stderr); sys.exit(2)
# ⚠️ **逐行**只取形如 `"<glob>",` 的条目 —— 块内注释里有带引号的中文（如「冻结产物」）
#    ⇒ 直接对整块 findall 会把注释里的引号当成 glob（实测会多出 1 条）。
globs = []
for line in m.group(1).splitlines():
    s = line.strip()
    mm = re.match(r'^"([^"]+)"\s*,?$', s)
    if mm:
        globs.append(mm.group(1))
json.dump({"schema": "cep-freeze-manifest/v1", "globs": globs,
           "artifact_count": 0, "artifacts": {}}, open(out, "w", encoding="utf-8"))
PYMAN
out="$(cd "$SHADOW" && bash scripts/test/cep_freeze_check.sh 2>&1)"
if printf '%s' "$out" | grep -q "FROZEN_GLOB_EMPTY"; then
    ok "J4 影子树里 std/ 为空 ⇒ 冻结闸报 FROZEN_GLOB_EMPTY(断言有牙)"
else
    bad "J4 空 glob 未被报红(断言无牙): $(printf '%s' "$out" | grep -E '✗|M1' | head -2)"
fi

echo "── J5 · 用户面不污染既有闸 ──"
BROKEN="$ROOT/configs/cep/user/_cep_ssp_layout_broken.json"
mkdir -p "$ROOT/configs/cep/user"
printf '{ broken' > "$BROKEN"
if bash "$TYPE_CHECK" >/dev/null 2>&1; then
    ok "J5 user/ 放畸形 json ⇒ 类型注册闸仍绿"
else
    bad "J5 畸形 user 文件红了类型注册闸(⇒ 用户面被既有闸误伤)"
fi
rm -f "$BROKEN"

echo "── J6 · 决定性变异(桩替换 ⇒ 本闸必红) ──"
#   ⚠️ **递归护栏**:J6 会**重跑本脚本**(带桩) ⇒ 内层必须跳过 J6,否则无限递归。
if [ "${SSP_LAYOUT_INNER:-0}" = "1" ]; then
  ok "J6 内层运行：跳过决定性变异(递归护栏)"
else
#   M1:桩 CLI 恒绿 ⇒ J1 的红因断言必然落空 ⇒ 本闸必红
STUB="$WORK/stub_cli"
printf '#!/usr/bin/env bash\necho "SSPCFG-OK ssps=0 sources=0"\n' > "$STUB"
chmod +x "$STUB"
if SSP_LAYOUT_INNER=1 SSP_SURFACE_CLI="$STUB" bash "$ROOT/scripts/test/cep_ssp_layout_check.sh" >/dev/null 2>&1; then
    bad "M1 桩 CLI 下本闸仍绿 ⇒ J1 判据无牙"
else
    ok "M1 桩 CLI ⇒ 本闸红(判别力成立)"
fi
#   M2:桩冻结闸恒绿 ⇒ J4 的空 glob 断言落空 ⇒ 本闸必红
STUB2="$WORK/stub_freeze"
printf '#!/usr/bin/env bash\necho "stub: 什么都没判"\n' > "$STUB2"
chmod +x "$STUB2"
if SSP_LAYOUT_INNER=1 CEP_FREEZE_CHECK="$STUB2" bash "$ROOT/scripts/test/cep_ssp_layout_check.sh" >/dev/null 2>&1; then
    bad "M2 桩冻结闸下本闸仍绿 ⇒ J4 判据无牙"
else
    ok "M2 桩冻结闸 ⇒ 本闸红(判别力成立)"
fi
fi

echo "── J7 · 表述纪律（产物文件零禁词 · 只扫产物 · 排除禁令语境行） ──"
#   ⛔ 禁词:「即插即用」「支持任意协议」「协议语义已验证」「时序已建」「本仓是拓扑设计真源」「生成了插件代码」
#   ⚠️ **只扫产物文件**(⛔ 不扫 change 文档 —— 它们**引用**禁令原文);
#   ⚠️ 排除**禁令语境行**(含 `⛔` / `不得` / `SHALL NOT`)—— 那是「禁止表述」不是「作出了该表述」。
PRODUCTS=(
  "include/tlm_legacy/cep/ssp_config_surface.hh"
  "include/tlm_legacy/cep/instance_assembly_loader.hh"
  "examples/cep_ssp_surface_gate.cc"
  "scripts/test/cep_ssp_layout_check.sh"
  "configs/cep/std/mesif_ssp.json"
  "configs/cep/std/tilelink_cap_ssp.json"
)
_hits=""
for f in "${PRODUCTS[@]}"; do
  [ -f "$ROOT/$f" ] || continue
  #   ⚠️ 跳过**判据自身**（本文件含禁词**原文**作为 grep 模式 ⇒ 否则自我命中）
  [ "$f" = "scripts/test/cep_ssp_layout_check.sh" ] && continue
  h="$(grep -nE '即插即用|支持任意协议|协议语义已验证|时序已建|本仓是拓扑设计真源|生成了插件代码' "$ROOT/$f" \
       | grep -vE '⛔|不得|SHALL NOT' || true)"
  [ -n "$h" ] && _hits="${_hits}${f}: ${h}\n"
done
if [ -z "$_hits" ]; then
  ok "J7 产物文件零禁词(禁令语境已排除)"
else
  bad "J7 出现禁表述: ${_hits}"
fi

echo
if [ "$FAIL" -eq 0 ]; then
    echo "[PASS] cep_ssp_layout_check: 全部判据通过（$PASS 项）"
    exit 0
fi
echo "[FAIL] cep_ssp_layout_check: 通过 $PASS · 失败 $FAIL"
exit 1
