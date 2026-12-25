#!/usr/bin/env bash
# scripts/test/docs_adr_revision_check.sh
#   —— ADR-GOV-01「分层修订」结构闸（V-GOV-3）
#
# 判据（5 类违例必红 · 均为 `ADR-GOV-01` D2/D3 的禁区）：
#   1. missing-revision-record   改正文但无 `## 修订记录` / `## 变更记录`
#   2. su-mutated                既有 `## Status Update` 行被改/删（SU 永久 append-only）
#   3. decision-su-in-tier1      触及 `## Decision` / `## Verification` 但声明 Tier < 2
#   4. banner-missing-scope       `Superseded-By` 横幅缺 `Scope:` / `Remaining-Active:` / `Evidence:`
#   4'. banner-inside-status      `Superseded-By` 横幅出现在 `## Status` 段内（禁止写入 Status 保 §7 词汇封闭）
#
# 横幅识别口径（ADR-GOV-01 D3）：
#   · **横幅行** = blockquote 行（`>` 前缀）**且**含 `Superseded-By` 标记；
#     ⛔ 普通正文 / `## 修订记录` 说明句即使提到 `Superseded-By` 也**不是**横幅 ⇒ 不做字段检查。
#   · 字段写法容错：D3 规定 `**Scope**: / **Remaining-Active**: / **Evidence**:`（加粗），
#     语义等价的无加粗写法 `Scope:` 亦合法 ⇒ 两者都认（只判「字段是否存在」，不判强调形态）。
#   · ⛔ 本闸**只**判「横幅行是否有三字段」+「是否落在 `## Status` 段内」；
#     横幅的**形态 / 落点**合规（blockquote 形式、紧随 `## Metadata`）由 oracle/critic 审稿承担
#     （per ADR-GOV-01 D7「⛔ 不宣称机械闸可判定语义」）⇒ 非 blockquote 的写法**不判违规**。
#   5. tier1a-normative-touch     Tier 1a 触及 `## Decision` / `## Verification` 或规范性文本
#                                （`SHALL` / checkbox）
#
# Tier 归因口径（判据 3 / 5 共同依赖）：
#   「本次改动声明的 Tier」= **最后一条** `## 修订记录` / `## 变更记录` 条目声明的 Tier
#   （per ADR-GOV-01 D5：每篇正文改动须在既有记录区**追加**声明 Tier 的条目 ⇒ 追加在末尾者 = 本次改动）。
#   ⛔ **不得**用「文件级是否存在 Tier 1a」判定：累积 diff（base = ADR-GOV-01 落地 commit）同时含
#     **历史 Tier 1a 批次**与**后续 Tier 2 批次** ⇒ 文件级判定会把后续 Tier 2 的规范文本改动
#     误判为「Tier 1a 触及规范性文本」（假阳性，拦住合法的 Tier 2 修订）。
#   无任何条目 / 条目未声明 Tier ⇒ 视同 Tier 0 ⇒ 触发判据 1 + 判据 3。
#
# 范围：`docs/adr/ADR-X*.md`（首版仅 ADR-X；ADR-CEP-* 等冻结/锚定正文不在本闸范围）。
# 基线：`ADR_GOV_BASE`（默认 = ADR-GOV-01 落地 commit，见下）。基线之后对 ADR-X 的改动才受检。
#
# 用法：
#   bash scripts/test/docs_adr_revision_check.sh              # 仓内检查
#   bash scripts/test/docs_adr_revision_check.sh --self-test  # 5 类反向 fixture + 正例
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT" || exit 2

# ADR-GOV-01 落地 commit（规则生效基线；之后对 ADR-X 正文的改动受本闸检）
BASE="${ADR_GOV_BASE:-d53690a95fffaa3b55e703b8f1fc37f923ada61a}"
MODE="${1:-}"

python3 - "$ROOT" "$BASE" "$MODE" << 'PY'
import difflib
import os
import re
import subprocess
import sys

root, base, mode = sys.argv[1], sys.argv[2], sys.argv[3]
HEADER = re.compile(r'^##\s+(.+?)\s*$')

# 横幅识别 + 字段存在性（违例 4 / 4'）。见文件头口径说明。
BANNER_MARK = re.compile(r'Superseded-By')
BLOCKQUOTE = re.compile(r'^\s*>')
BANNER_FIELDS = ('Scope', 'Remaining-Active', 'Evidence')
FIELD_RES = {
    f: re.compile(r'(?<![A-Za-z0-9_])[*_`]*' + re.escape(f) + r'[*_`]*\s*:')
    for f in BANNER_FIELDS
}


def sections(lines):
    """返回 [(name, start_idx, end_idx)]（按 `## ` 级标题切段）。"""
    starts = []
    for i, l in enumerate(lines):
        m = HEADER.match(l)
        if m:
            starts.append((m.group(1).strip(), i))
    out = []
    for k, (name, s) in enumerate(starts):
        e = starts[k + 1][1] if k + 1 < len(starts) else len(lines)
        out.append((name, s, e))
    return out


def section_ranges(lines, names):
    return [(s, e) for n, s, e in sections(lines) if any(n == x or n.startswith(x) for x in names)]


def in_ranges(idx, ranges):
    return any(s <= idx < e for s, e in ranges)


# 修订记录条目行：`- **<日期> · Tier N[a|b] · <摘要>**：...`
REV_ENTRY = re.compile(r'^\s*-\s+\*{0,2}[^*]*?Tier\s*([123])\s*([ab])?')


def declared_tier(new_lines):
    """返回**本次改动**声明的 Tier（最后一条修订记录条目声明的 Tier）。

    ⛔ 不得用「文件级是否存在 Tier 1a」判定 —— 累积 diff（base = ADR-GOV-01 落地 commit）
    同时含**历史 Tier 1a 批次**与**后续 Tier 2 批次** ⇒ 文件级判定会把后续 Tier 2 的
    规范文本改动误判为「Tier 1a 触及规范性文本」（假阳性，拦住合法的 Tier 2 修订）。

    口径（per ADR-GOV-01 D5：每篇正文改动须在既有记录区**追加**声明 Tier 的条目）：
    改动条目按顺序追加 ⇒ **最后一条**修订记录条目 = 本次改动声明的 Tier。
    无任何条目 ⇒ 0（未声明 ⇒ 触发 missing-revision-record + 视同 Tier < 2）。
    """
    sec = section_ranges(new_lines, ['修订记录', '变更记录'])
    best = None
    for i, l in enumerate(new_lines):
        if not in_ranges(i, sec):
            continue
        m = REV_ENTRY.match(l)
        if m:
            best = (int(m.group(1)), (m.group(2) or ''))
    return best or (0, '')


def check(old_text, new_text):
    """old_text=None ⇒ 新文件（只做结构检查）。返回违规列表（字符串）。"""
    v = []
    new_lines = new_text.splitlines()
    status_rng = section_ranges(new_lines, ['Status'])
    for i, l in enumerate(new_lines):
        if not (BANNER_MARK.search(l) and BLOCKQUOTE.match(l)):
            continue
        missing = [f for f in BANNER_FIELDS if not FIELD_RES[f].search(l)]
        if missing:
            v.append(f"banner-missing-scope: line {i + 1} missing {missing}")
        if in_ranges(i, status_rng):
            v.append(f"banner-inside-status: line {i + 1} banner inside `## Status`")
    if old_text is None:
        return v
    old_lines = old_text.splitlines()
    if old_lines == new_lines:
        return v
    sm = difflib.SequenceMatcher(a=old_lines, b=new_lines, autojunk=False)
    old_su = section_ranges(old_lines, ['Status Update'])
    new_su = section_ranges(new_lines, ['Status Update'])
    old_norm = section_ranges(old_lines, ['Decision', 'Verification'])
    new_norm = section_ranges(new_lines, ['Decision', 'Verification'])
    body_changed = False
    su_mutated = False
    decision_touched = False
    tier1a_norm = False
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag == 'equal':
            continue
        old_idx = range(i1, i2) if tag in ('replace', 'delete') else range(0)
        new_idx = range(j1, j2) if tag in ('replace', 'insert') else range(0)
        for idx in old_idx:
            if in_ranges(idx, old_su):
                su_mutated = True
        if any(in_ranges(i, old_norm) for i in old_idx) or any(in_ranges(j, new_norm) for j in new_idx):
            decision_touched = True
        if tag in ('replace', 'delete'):
            body_changed = True
        elif not all(in_ranges(j, new_su) for j in new_idx):
            body_changed = True
        for j in new_idx:
            ln = new_lines[j]
            if 'SHALL' in ln or '[ ]' in ln or '[x]' in ln or '[X]' in ln:
                tier1a_norm = True
    # 本次改动声明的 Tier（最后一条修订记录条目）—— ⛔ 不用文件级「是否曾有 Tier 1a」
    cur_tier, cur_sub = declared_tier(new_lines)
    sec_names = [n for n, _, _ in sections(new_lines)]
    has_rev_sec = any(k in n for n in sec_names for k in ('修订记录', '变更记录'))
    if body_changed and not has_rev_sec:
        v.append("missing-revision-record: body changed without `## 修订记录`/`## 变更记录`")
    if su_mutated:
        v.append("su-mutated: existing `## Status Update` line modified/removed (append-only)")
    if decision_touched and cur_tier < 2:
        v.append("decision-su-in-tier1: Decision/Verification touched but declared Tier < 2")
    if tier1a_norm and cur_tier == 1 and cur_sub == 'a' and decision_touched:
        v.append("tier1a-normative-touch: Tier 1a touched Decision/Verification or normative text")
    elif tier1a_norm and cur_tier == 1 and cur_sub == 'a':
        v.append("tier1a-normative-touch: Tier 1a touched normative/machine-consumed text")
    return v


def selftest():
    old = "\n".join([
        "# ADR-X.99: Test",
        "",
        "## Status",
        "",
        "Accepted — 2026-01-01",
        "",
        "## Metadata",
        "",
        "- **Author**: test",
        "",
        "## Context",
        "",
        "body line",
        "",
        "## Decision",
        "",
        "D1 SHALL do X with `include/tlm/a.hh`.",
        "",
        "## Verification",
        "",
        "- [x] V-1 SHALL pass",
        "",
        "## Status Update",
        "",
        "- 2026-12-01 · SU: decision superseded by X.20",
    ]) + "\n"
    rec = "\n## 修订记录\n\n- 2026-12-25 · Tier {tier} · base d53690a9 · 依据 SU 2026-12-01 · 语义基线声明\n"
    # 历史 Tier 1a 批次已落地 + 后续批次再改同一文件（累积 diff 含两批）——
    # 「本次改动声明的 Tier」取**最后一条**修订记录条目 ⇒ 后续 Tier 2 不得被误判为 Tier 1a。
    old_1a = old + "\n## 修订记录\n\n- 2026-12-25 · Tier 1a · base d53690a9 · 路径勘误\n"
    cases = [
        ("positive-unchanged", old, old, None),
        ("positive-su-append", old, old + "- 2026-12-02 · SU: append note\n", None),
        ("missing-revision-record", old, old.replace("body line", "body line edited"), "missing-revision-record"),
        ("su-mutated", old, old.replace("decision superseded by X.20", "decision NOT superseded"), "su-mutated"),
        ("decision-su-in-tier1",
         old, old.replace("include/tlm/a.hh", "include/tlm_legacy/a.hh") + rec.format(tier="1b"),
         "decision-su-in-tier1"),
        ("banner-missing-scope",
         old, old.replace("## Context", "> ⚠️ **Superseded-By**: ADR-X.20\n\n## Context"),
         "banner-missing-scope"),
        ("banner-bold-fields",
         old, old.replace("## Context", "> ⚠️ **Superseded-By**: `ADR-X.20` D2 · **Scope**: §1 存储位置 · **Remaining-Active**: 其余 · **Evidence**: 2026-12-01 SU\n\n## Context") + rec.format(tier="2"),
         None),
        ("banner-missing-evidence",
         old, old.replace("## Context", "> ⚠️ **Superseded-By**: `ADR-X.20` D2 · **Scope**: §1 · **Remaining-Active**: 其余\n\n## Context") + rec.format(tier="2"),
         "banner-missing-scope"),
        ("banner-inside-status",
         old, old.replace("## Status\n", "## Status\n\n> ⚠️ **Superseded-By**: `ADR-X.20` D2 · **Scope**: §1 · **Remaining-Active**: 其余 · **Evidence**: 2026-12-01 SU\n") + rec.format(tier="2"),
         "banner-inside-status"),
        ("banner-prose-mention",
         old, old.replace("body line", "body line 依 ADR-GOV-01 D3 的 Superseded-By 横幅要求") + rec.format(tier="2"),
         None),
        ("tier1a-normative-touch",
         old, old.replace("- [x] V-1 SHALL pass", "- [x] V-1 SHALL pass (edited)") + rec.format(tier="1a"),
         "tier1a-normative-touch"),
        ("positive-tier2",
         old, old.replace("include/tlm/a.hh", "include/tlm_legacy/a.hh") + rec.format(tier="2"),
         None),
        ("positive-historical-1a-then-tier2",
         old_1a,
         old_1a.replace("- [x] V-1 SHALL pass", "- [x] V-1 SHALL pass (edited)")
         + "\n- 2026-12-25 · Tier 2 · base d53690a9 · consolidation\n",
         None),
        ("negative-historical-1a-then-tier1a",
         old_1a,
         old_1a.replace("- [x] V-1 SHALL pass", "- [x] V-1 SHALL pass (edited)")
         + "\n- 2026-12-25 · Tier 1a · base d53690a9 · 路径勘误\n",
         "tier1a-normative-touch"),
        ("decision-no-tier-declared",
         old, old.replace("- [x] V-1 SHALL pass", "- [x] V-1 SHALL pass (edited)")
         + "\n## 修订记录\n\n- 2026-12-25 · base d53690a9 · 未声明 Tier 的条目\n",
         "decision-su-in-tier1"),
    ]
    rc = 0
    for name, o, n, expect in cases:
        vs = check(o, n)
        if expect is None:
            ok = (vs == [])
            print(("  ✓ " if ok else "  ✗ ") + f"{name}: expect clean")
        else:
            ok = any(x.startswith(expect) for x in vs)
            print(("  ✓ " if ok else "  ✗ ") + f"{name}: expect {expect}")
        if not ok:
            print("      violations:", vs)
            rc = 1
    return rc


if mode == '--self-test':
    print("== docs_adr_revision_check --self-test ==")
    rc = selftest()
    print("✓ 自测通过" if rc == 0 else "✗ 自测失败")
    sys.exit(rc)

adr_dir = os.path.join(root, 'docs/adr')
if not os.path.isdir(adr_dir):
    print("MISSING docs/adr")
    sys.exit(2)
files = sorted(f for f in os.listdir(adr_dir) if f.startswith('ADR-X') and f.endswith('.md'))
if not files:
    print("MISSING ADR-X* files")
    sys.exit(2)
problems = 0
for f in files:
    rel = 'docs/adr/' + f
    new_text = open(os.path.join(root, rel), encoding='utf-8').read()
    try:
        old_text = subprocess.check_output(
            ['git', '-C', root, 'show', f'{base}:{rel}'], stderr=subprocess.DEVNULL).decode('utf-8')
    except subprocess.CalledProcessError:
        old_text = None
    for x in check(old_text, new_text):
        print(f"  ✗ {rel}: {x}")
        problems += 1
if problems:
    print(f"✗ docs_adr_revision_check: {problems} 项违规")
    sys.exit(1)
print(f"✓ docs_adr_revision_check: {len(files)} 份 ADR-X* 通过（0 违规）")
PY
