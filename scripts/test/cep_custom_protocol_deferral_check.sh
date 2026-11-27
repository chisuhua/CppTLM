#!/usr/bin/env bash
# scripts/test/cep_custom_protocol_deferral_check.sh
#   —— `obj-cep-custom-protocol` 的 **S2 / S3 状态登记**校验
#      (per 目标 objective §6 **强制-3 / 强制-4**;形态照抄 `cep_b3b2_deferral_check.sh`)
#
# 校验 6 条:
#   ① 载体可解析 + `schema` 字面量 == 'cep-custom-protocol-deferrals/v1'
#      + `deferrals` 阶段集合**恰为** {S2, S3}(⛔ 多一条即红:未登记的阶段不得混入)
#   ② 每条字段齐备(stage / status / reason / trigger_condition / ledger_entry)
#   ③ `status` 值域 ∈ {achieved, not_achieved, actively_not_promised}
#      + `not_achieved` / `actively_not_promised` ⇒ `reason` **非空**
#      + `achieved` ⇒ `evidence` 非空**且所指文件真实存在**
#   ④ 每条的 `ledger_entry` 在台账根集合中**真实存在** —— 判据 = **行首标题匹配**
#      (须存在以 `### <ref>` **开头**的行;⛔ 全文子串 ⇒ 引述也会命中)
#   ⑤ 与**外部真源** objective §6 的 **强制-3 / 强制-4** 两行交叉一致
#      (行首匹配 `| **强制-3** |` / `| **强制-4** |`;⛔ 全文子串)
#   ⑥ 载体文件名与 objective 行内引用的文件名一致(防「改了载体名、真源仍指旧名」)
#
# ⚠️ 本闸只校验**登记的完整性**,⛔ **不**改 S2/S3 的达成状态 ——
#    登记「S2/S3 当前是什么状态」**≠**「已达成」(per objective §6 强制-3/4 与 §0.2 禁令)。
#    ⇒ 载体存在**不得**被读成「objective 可结项」;S1 绿 ⛔ 不等于 objective 完成。
#
# 用法:
#   bash scripts/test/cep_custom_protocol_deferral_check.sh
#   CEP_CUSTOM_PROTOCOL_DEFERRALS=<path>  bash ...   # 载体路径覆盖(变异自测用)
#   CEP_CUSTOM_PROTOCOL_OBJECTIVE=<path>  bash ...   # objective 路径覆盖
#   CEP_LEDGER_PATH=<path>                bash ...   # 台账根覆盖
#   CEP_CUSTOM_PROTOCOL_SKIP_MUTATIONS=1   bash ...   # 跳过反向变异段(变异自测内层调用)
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT" || exit 2

DECL_DEFAULT="test/cep_custom_protocol_deferrals.json"
DECL="${CEP_CUSTOM_PROTOCOL_DEFERRALS:-$DECL_DEFAULT}"
OBJ="${CEP_CUSTOM_PROTOCOL_OBJECTIVE:-.rddf/roadmap/objectives/obj-cep-custom-protocol.md}"
LEDGER_DEFAULT=".rddf/roadmap/objectives/obj-cep-platform.md"
LEDGER_ROOTS_FILE="test/cep_custom_protocol_ledger_redirect.json"

# ── 台账根集合(形态照抄 b3b2 闸:台账若归档,**只改表、不改闸代码**)──────────
LEDGER_ROOTS_STR="$(python3 - "$LEDGER_ROOTS_FILE" "${CEP_LEDGER_PATH:-}" "$LEDGER_DEFAULT" <<'PY'
import json, os, sys
table, env, default = sys.argv[1], sys.argv[2], sys.argv[3]
roots = []
if os.path.isfile(table):
    try:
        roots.extend(json.load(open(table, encoding='utf-8')).get('roots', []))
    except Exception:
        pass
if env:
    roots.insert(0, env)
roots.append(default)
seen, out = set(), []
for r in roots:
    if r and r not in seen:
        seen.add(r)
        out.append(r)
print('\n'.join(out))
PY
)"
mapfile -t LEDGER_ROOTS <<<"$LEDGER_ROOTS_STR"

pass=0
fail=0
ok() { echo "  ✅ $1"; pass=$((pass + 1)); }
ng() { echo "  ❌ $1"; fail=$((fail + 1)); }

# ── ① ~ ⑥:登记完整性 + 真源交叉校验(单块 python,⛔ 不用管道 grep 以免 SIGPIPE 误判)──
out="$(python3 - "$DECL" "$OBJ" "$DECL_DEFAULT" "${LEDGER_ROOTS[@]}" <<'PY'
import json, os, re, sys

decl_path, obj_path, decl_default = sys.argv[1], sys.argv[2], sys.argv[3]
roots = sys.argv[4:]
errs = []

# ① 载体形态
if not os.path.isfile(decl_path):
    print('载体不存在: %s' % decl_path)
    sys.exit(1)
try:
    doc = json.load(open(decl_path, encoding='utf-8'))
except Exception as exc:
    print('载体不可解析: %s' % exc)
    sys.exit(1)
if doc.get('schema') != 'cep-custom-protocol-deferrals/v1':
    errs.append('schema 字面量错误: %r' % doc.get('schema'))

rows = doc.get('deferrals', [])
if not isinstance(rows, list):
    errs.append('deferrals 字段不是数组')
    rows = []

# ① 阶段集合**恰为** {S2, S3}
stages = sorted(str(r.get('stage', '')) for r in rows)
if stages != ['S2', 'S3']:
    errs.append('阶段集合 ≠ {S2, S3}: got %s' % stages)

STATUSES = {'achieved', 'not_achieved', 'actively_not_promised'}
REQUIRED = ['stage', 'status', 'reason', 'trigger_condition', 'ledger_entry']

texts = []
for r in roots:
    try:
        texts.append(open(r, encoding='utf-8').read())
    except OSError:
        pass
if not texts:
    errs.append('无可读台账根: %s' % roots)

for r in rows:
    sid = r.get('stage', '?')
    for k in REQUIRED:
        if not r.get(k):
            errs.append('%s: 缺字段 %s' % (sid, k))
    st = r.get('status')
    if st not in STATUSES:
        errs.append('%s: status 值域外: %r(须 ∈ %s)' % (sid, st, sorted(STATUSES)))
    if st in ('not_achieved', 'actively_not_promised') and not str(r.get('reason', '')).strip():
        errs.append('%s: %s ⇒ reason 不得为空' % (sid, st))
    if st == 'achieved':
        ev = str(r.get('evidence', '')).strip()
        if not ev:
            errs.append('%s: achieved ⇒ evidence 不得为空' % sid)
        elif not os.path.exists(ev):
            errs.append('%s: evidence 所指文件不存在: %s' % (sid, ev))
    le = str(r.get('ledger_entry', '')).strip()
    if le:
        # ⚠️ **行首标题匹配**:须存在以 `### <ref>` **开头**的行 ⇒ 引述不误命中
        hit = any(any(l.startswith('### ' + le) for l in t.splitlines()) for t in texts)
        if not hit:
            errs.append('%s: ledger_entry %s 在台账中无同名 Entry 标题' % (sid, le))

# ⑤ 与 objective §6 强制-3 / 强制-4 行交叉一致(行首匹配)
try:
    obj_lines = open(obj_path, encoding='utf-8').read().splitlines()
except OSError:
    obj_lines = []
for stage, row_id in (('S2', '强制-3'), ('S3', '强制-4')):
    hits = [l for l in obj_lines if re.match(r'^\|\s*\*\*' + row_id + r'\*\*\s*\|', l)]
    if len(hits) != 1:
        errs.append('真源定位失败: objective 的 %s 行命中 %d 条(应恰好 1)' % (row_id, len(hits)))
        continue
    if stage not in hits[0]:
        errs.append('真源 %s 行未提 %s' % (row_id, stage))

# ⑥ 载体文件名与 objective 行内引用一致
#   ⚠️ 比对的是**规范名**(默认路径的 basename),⛔ 不用当前 `decl_path` 的 basename ——
#      变异自测会把载体拷到临时文件(base.json / m1.json …)⇒ 用当前名会让 4 条变异**全部**
#      因「真源未引用该名」而红 ⇒ 基线 M0 也误红(实测踩过)。⇒ 规范名固定。
carrier_name = os.path.basename(sys.argv[4]) if len(sys.argv) > 4 else os.path.basename(decl_path)
if not any(carrier_name in l for l in obj_lines):
    errs.append('objective 未引用载体文件名 %s(载体改名 / 真源漂移?)' % carrier_name)

if errs:
    print('; '.join(errs))
    sys.exit(1)
print('%d 条登记齐备(S2/S3)· status 合法 · ledger_entry 可解析 · 与 objective §6 强制-3/4 交叉一致'
      % len(rows))
PY
)"
if [[ $? -eq 0 ]]; then
    ok "登记校验: $out"
    # ⚠️ **登记 ≠ 达成**:逐阶段把状态显式打出来(⛔ 不得让「载体存在」被读成「已达成」)
    python3 - "$DECL" <<'PY'
import json, sys
doc = json.load(open(sys.argv[1], encoding='utf-8'))
for r in doc.get('deferrals', []):
    print('     · %s = %s%s' % (r.get('stage'), r.get('status'),
                                '' if r.get('status') == 'achieved' else '  ← 未达成'))
PY
else
    ng "登记校验: $out"
fi

# ── ⑦ 反向自测:3 条决定性变异(在**临时副本**上做,⛔ 绝不碰真载体)────────────
if [ "${CEP_CUSTOM_PROTOCOL_SKIP_MUTATIONS:-}" != "1" ]; then
    _mut_dir="$(mktemp -d "${TMPDIR:-/tmp/opencode}/cep_cp_deferral.XXXXXX")" || exit 2
    trap 'rm -rf "$_mut_dir"' EXIT
    _mut_rc_all=0

    _run_mut() {  # $1 = 变异名, $2 = 期望(red/green)
        local label="$1" expect="$2" carrier="$3"
        CEP_CUSTOM_PROTOCOL_SKIP_MUTATIONS=1 \
        CEP_CUSTOM_PROTOCOL_DEFERRALS="$carrier" \
            bash "$0" >"$_mut_dir/out.log" 2>&1
        local rc=$?
        if [ "$expect" = "red" ]; then
            if [ "$rc" -ne 0 ]; then
                ok "变异 $label ⇒ 报红(判别力成立)"
            else
                ng "变异 $label ⇒ **未报红**(闸无牙)"; _mut_rc_all=1
            fi
        else
            if [ "$rc" -eq 0 ]; then
                ok "变异 $label ⇒ 报绿(无误伤)"
            else
                ng "变异 $label ⇒ **误报红**"; _mut_rc_all=1
            fi
        fi
    }

    # 基线:未变异 ⇒ 必须绿
    cp "$DECL" "$_mut_dir/base.json"
    _run_mut "M0(未变异)" green "$_mut_dir/base.json"

    # M1:删掉 S3 条目 ⇒ 阶段集合不再恰为 {S2,S3} ⇒ 红
    python3 - "$_mut_dir/base.json" "$_mut_dir/m1.json" <<'PY'
import json, sys
d = json.load(open(sys.argv[1], encoding='utf-8'))
d['deferrals'] = [r for r in d.get('deferrals', []) if r.get('stage') != 'S3']
json.dump(d, open(sys.argv[2], 'w', encoding='utf-8'), ensure_ascii=False, indent=2)
PY
    _run_mut "M1(删 S3 条目)" red "$_mut_dir/m1.json"

    # M2:`status` 越界 ⇒ 值域外 ⇒ 红
    python3 - "$_mut_dir/base.json" "$_mut_dir/m2.json" <<'PY'
import json, sys
d = json.load(open(sys.argv[1], encoding='utf-8'))
for r in d.get('deferrals', []):
    if r.get('stage') == 'S2':
        r['status'] = 'done'
json.dump(d, open(sys.argv[2], 'w', encoding='utf-8'), ensure_ascii=False, indent=2)
PY
    _run_mut "M2(status 越界)" red "$_mut_dir/m2.json"

    # M3:`ledger_entry` 指向不存在的 Entry ⇒ 红
    python3 - "$_mut_dir/base.json" "$_mut_dir/m3.json" <<'PY'
import json, sys
d = json.load(open(sys.argv[1], encoding='utf-8'))
for r in d.get('deferrals', []):
    if r.get('stage') == 'S2':
        r['ledger_entry'] = 'Entry #999999'
json.dump(d, open(sys.argv[2], 'w', encoding='utf-8'), ensure_ascii=False, indent=2)
PY
    _run_mut "M3(ledger_entry 不存在)" red "$_mut_dir/m3.json"

    # M4:`not_achieved` 的 `reason` 清空 ⇒ 红(「登记完整」的最小要求)
    python3 - "$_mut_dir/base.json" "$_mut_dir/m4.json" <<'PY'
import json, sys
d = json.load(open(sys.argv[1], encoding='utf-8'))
for r in d.get('deferrals', []):
    if r.get('stage') == 'S2':
        r['reason'] = '   '
json.dump(d, open(sys.argv[2], 'w', encoding='utf-8'), ensure_ascii=False, indent=2)
PY
    _run_mut "M4(not_achieved 无 reason)" red "$_mut_dir/m4.json"

fi

echo
echo "  ── 通过 $pass · 失败 $fail ──"
[ "$fail" -eq 0 ] || exit 1
exit 0
