#!/usr/bin/env python3
"""注册表 v2 生成器 —— 已归档未签发提案 ADR 的引用面逐条登记。

依据:
  - docs/adr/ADR-GOV-02-adr-reference-validity-policy.md (D1-D7; D2 载体边界 + D2a 层0;
    D3 不复活; D4 约束不悬空; D7 分派)
  - .rddf/reviews/adr-reference-registry-2026-12-27.tsv (v1 初筛草稿; DRAFT)

输出列:
  rel line target ref_form carrier_kind layer0 tracked target_source_kind
  needs_hub_verification disposition needs_human procedure context

用法:
  python3 scripts/docs/gen_adr_ref_registry.py            # 写 .rddf/reviews/adr-reference-registry-2026-12-27-v2.tsv
  python3 scripts/docs/gen_adr_ref_registry.py --dry-run  # 只打印汇总
"""
import argparse
import os
import re
import subprocess
import sys
from collections import Counter

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TARGETS = [f"ADR-DGPU-{i:02d}" for i in range(1, 11)] + ["ADR-X.12"]
PAT = re.compile(r"(ADR-DGPU-(0[1-9]|10)|ADR-X\.12)")
MANIFEST = "docs/implementation/2026-10-21-cep-stage0-freeze-manifest.json"
DEFAULT_OUT = ".rddf/reviews/adr-reference-registry-2026-12-27-v2.tsv"

EXT = {".md", ".cc", ".hh", ".hpp", ".py", ".sh", ".yml", ".yaml", ".txt", ".json"}
SCAN_PREFIXES = (
    "docs/", "AGENTS.md", ".rddf/roadmap/", ".rddf/improvements/",
    ".rddf/improvement-suggestions.md", ".rddf/reviews/", ".rddf/state/",
    "include/", "src/", "cpptlm/", "cpptlm_config/", "scripts/", "test/",
    "openspec/",
)


def carrier_kind(rel: str) -> str:
    if rel.startswith("docs/adr/"):
        return "I_adr_cep_frozen" if "ADR-CEP-" in rel else "I_adr_active"
    if rel.startswith(("docs/architecture/", "docs/designs/")) or rel == "docs/guide/cep-usage.md":
        return "II_arch_doc"
    if rel.startswith("docs/research/"):
        return "II_research_doc"
    if rel.startswith("openspec/specs/"):
        return "II_spec"
    if rel.startswith("docs/pcie/") or rel in ("docs/REPO-MAP.md", "AGENTS.md"):
        return "II_sub_doc"
    if rel.startswith(".rddf/roadmap/"):
        return "II_roadmap"
    if rel.startswith(".rddf/improvements/") or rel == ".rddf/improvement-suggestions.md":
        return "II_improvement"
    if rel.startswith(("include/", "src/", "cpptlm/", "cpptlm_config/")):
        return "II_code_comment"
    if rel.startswith(("scripts/", "test/")):
        return "II_script"
    if rel.startswith(("docs/archive/", "docs-archived/", "docs/implementation/", "docs/superpowers/")) \
            or rel.startswith((".rddf/reviews/", ".rddf/state/")) \
            or rel.startswith("openspec/changes/archive/"):
        return "III_snapshot"
    return "OTHER"


PROC = {
    ("I_adr_cep_frozen", "any"): "SU 登记解析（D5）——⛔ 不改正文；走授权链刷新 freeze manifest",
    ("I_adr_active", "any"): "文末追加 SU 登记解析（append-only）：未签发提案不承载决策效力 + 给出现行真源",
    ("II_arch_doc", "explicit_path"): "改指归档路径 docs-archived/adr/<file>（保留链接可达）",
    ("II_arch_doc", "by_name"): "人工判定：① 决策依据型 ⇒ 按 D4 三分支改指/标注；② 描述性 ⇒ 加「未签发提案（历史）」限定",
    ("II_research_doc", "any"): "低优先：描述性引用 ⇒ 加「未签发提案（历史）」限定（附属调研面不承载契约）",
    ("II_spec", "any"): "人工判定：spec 是现役契约面 ⇒ 决策依据型引用必须按 D4 改指真实来源；Requirement 改名走 D7a RENAMED delta + validate --strict",
    ("II_sub_doc", "explicit_path"): "改指归档路径 docs-archived/adr/<file>",
    ("II_sub_doc", "by_name"): "人工判定：同 II_arch_doc by_name 口径",
    ("II_code_comment", "any"): "人工判定：per ADR-DGPU-xx 的实现依据按 D4 改指真实来源；冻街头走层0 授权链（D2a）",
    ("II_script", "any"): "人工判定：脚本/测试注释或判据引用 ⇒ 判据文本先过层0；其余按 D4 改指或标注",
    ("II_roadmap", "any"): "append-only：旧行不改写；新行登记更正（D2 append-only 面例外）",
    ("II_improvement", "any"): "append-only：旧行不改写；新行登记更正（D2 append-only 面例外）",
    ("III_snapshot", "any"): "⛔ 不改写（D2 III 类：快照内旧路径是时点事实）",
}


def load_freeze_artifacts():
    import json
    p = os.path.join(ROOT, MANIFEST)
    try:
        with open(p, encoding="utf-8") as f:
            m = json.load(f)
        return set(m.get("artifacts", {}) or {})
    except Exception:
        return set()


def target_source_kind(tgt: str):
    """D4 三分支：已知映射（ADR-DGPU-08 ⇒ ADR-088 §D5，Hub 仓）；其余待人工判定。"""
    if tgt == "ADR-DGPU-08":
        return "remote_backed"
    return "unclassified"


def list_tracked_files():
    out = subprocess.run(["git", "-C", ROOT, "ls-files"], capture_output=True, text=True)
    if out.returncode != 0:
        raise RuntimeError("git ls-files failed: " + out.stderr.strip())
    return [x for x in out.stdout.splitlines() if x]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--out", default=DEFAULT_OUT)
    args = ap.parse_args()

    freeze = load_freeze_artifacts()
    tracked = set(list_tracked_files())
    rows = []
    for rel in sorted(tracked):
        if not rel.startswith(SCAN_PREFIXES):
            continue
        if os.path.splitext(rel)[1] not in EXT:
            continue
        fp = os.path.join(ROOT, rel)
        try:
            lines = open(fp, encoding="utf-8", errors="replace").readlines()
        except OSError:
            continue
        for i, line in enumerate(lines, 1):
            m = PAT.search(line)
            if not m:
                continue
            tgt = m.group(1)
            form = "explicit_path" if re.search(r"docs/adr/" + re.escape(tgt), line) else "by_name"
            ck = carrier_kind(rel)
            layer0 = "Y" if rel in freeze else "N"
            tsk = target_source_kind(tgt)
            nhv = "Y" if tsk == "remote_backed" else "N"
            if ck == "III_snapshot":
                disp, nh = "keep_snapshot", "N"
            elif ck in ("I_adr_cep_frozen", "I_adr_active"):
                disp, nh = "su_register", "N"
            elif layer0 == "Y":
                disp, nh = "layer0_authorized", "Y"
            elif form == "explicit_path":
                disp, nh = "rewrite_to_real_path", "N"
            else:
                disp, nh = "annotate_or_retarget", "Y"
            proc = PROC.get((ck, form), PROC.get((ck, "any"), "人工判定"))
            rows.append((rel, i, tgt, form, ck, layer0, "Y", tsk, nhv, disp, nh, proc, line.strip()[:120]))

    head = subprocess.run(["git", "-C", ROOT, "rev-parse", "--short", "HEAD"], capture_output=True, text=True).stdout.strip()
    out_path = os.path.join(ROOT, args.out)
    if args.dry_run:
        print("rows:", len(rows))
        for k, v in sorted(Counter(r[4] for r in rows).items()):
            print(f"  {k:18s} {v}")
        print("layer0:", dict(Counter(r[5] for r in rows)))
        print("tracked:", dict(Counter(r[6] for r in rows)))
        print("disposition:", dict(Counter(r[9] for r in rows)))
        return
    with open(out_path, "w", encoding="utf-8") as f:
        f.write("# ADR 引用登记表 v2 —— 依据 ADR-GOV-02（Accepted）D2 / D2a / D3 / D4 / D7\n")
        f.write("# 生成: python3 scripts/docs/gen_adr_ref_registry.py   base commit: %s\n" % head)
        f.write("# 范围: 11 份未签发提案 ADR（ADR-DGPU-01..10 + ADR-X.12）的引用面（git ls-files 口径）\n")
        f.write("# 口径: git ls-files（仅已跟踪文件）——未跟踪且被 gitignore 的快照件（如 openspec/changes/archive/ 未跟踪目录）不纳入（III 类 ⛔ 不改写，本就无动作）；v1 为全盘扫描（824 行）\n")
        f.write("# 列: rel line target ref_form carrier_kind layer0 tracked target_source_kind needs_hub_verification disposition needs_human procedure context\n")
        f.write("# layer0: Y = 该文件在 CEP freeze manifest artifacts 内（D2a 层 0）\n")
        f.write("# target_source_kind: D4 三分支；unclassified = 待实施 change 人工判定\n")
        for r in rows:
            f.write("\t".join(str(x) for x in r) + "\n")
    print("wrote", args.out, "rows:", len(rows))
    for k, v in sorted(Counter(r[4] for r in rows).items()):
        print(f"  {k:18s} {v}")
    print("layer0:", dict(Counter(r[5] for r in rows)))
    print("disposition:", dict(Counter(r[9] for r in rows)))
    print("OTHER:", sum(1 for r in rows if r[4] == "OTHER"))


if __name__ == "__main__":
    sys.exit(main())
