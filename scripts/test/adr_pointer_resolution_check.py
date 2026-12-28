#!/usr/bin/env python3
"""ADR 指针解析闸 —— per `docs/adr/ADR-GOV-02-adr-reference-validity-policy.md` **D6**。

D6 原文：「扫描**现役载体**（D2 的 II 类 + I 类 ADR 的显式路径行）中的 `docs/adr/<file>.md`
形式反引号路径 ⇒ 该路径须满足二选一：① 文件存在；② 在 `docs-archived/adr/README.md` 的归档清单中
有登记行（⇒ 已解析）。⛔ 本轮**不**纳入「按名引用未签发提案」的自动判定（需语义判别，二期再议）。
⚠ 闸**不得**覆盖 III 类历史快照（快照内旧路径是事实，不是漂移）⇒ 扫描面按 D2 的载体类枚举，
不做全仓无差别 grep。」

判据面（4 条 · 全部可机判）：
  ① **指针解析** —— `docs/adr/<file>.md` 形式的路径 ⇒ 文件存在 **或** 归档清单有登记行 ⇒ 通过。
  ② **grandfather 基线只减不增** —— 基线内的既有违规不报红；基线外的违规**必红**；
     基线条目若已不再命中 ⇒ 报「可清理」（基线不得腐化）。
  ③ **排除台账可审计** —— 每条排除须带**非空理由**；不再命中的条目 ⇒ 报「可清理」。
  ④ **扫描面排除 III 类** —— 历史快照里的旧路径**不得**报红（D2 III 类）。

机械跳过（不进台账，规则固定在代码里）：
  · **省略号形态**（`ADR-CEP-13-...md`）= 散文引用，不是可判路径；
  · **`ADR-SOC-*`** = **跨仓** ADR（ArchForge 侧；依据 `docs-archived/adr/README.md` §范围
    「SoC 应用层 ADR 位于 `docs/soc_arch/adr/`」）⇒ 本仓无正文，按 D4(ii) `remote_backed` 处理。

⚠ 与既有闸的关系（避免「重复闸」质疑）：
  `cep_doc_ref_check.sh` 管的是**对外文档节号引用可达性**（别名表 + 语义断言注册表 + 豁免清单）；
  本闸管的是 **ADR 指针解析**（D6 的二选一解析规则 + D2 载体枚举 + 基线棘轮）。
  两者扫描面部分重叠、判据不同 ⇒ 并存而非替代。

用法：
  python3 scripts/test/adr_pointer_resolution_check.py             # 校验（退出码 0 = 绿）
  python3 scripts/test/adr_pointer_resolution_check.py --selftest  # 决定性变异自测（fixture 仓 · 零污染）
  python3 scripts/test/adr_pointer_resolution_check.py --root <dir> # 对拷贝根校验
"""
from __future__ import annotations

import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

#: 现役 ADR 目录（判据①的①分支）。
LIVE_ADR_DIR = "docs/adr"

#: 归档清单（判据①的②分支）。
ARCHIVE_REGISTRY = "docs-archived/adr/README.md"

#: D2 · II 类「现役载体」枚举（D6 的扫描面）+ D2 · I 类「现役 ADR 正文」的显式路径行。
#: ⛔ **不含** D2 · III 类（docs/archive · docs-archived · docs/implementation · docs/superpowers ·
#:    .rddf/reviews · .rddf/state · openspec/changes/archive）⇒ 快照里的旧路径不是漂移。
SCOPE_PATHS = (
    "docs/architecture",
    "docs/designs",
    "docs/guide",
    "docs/pcie",
    "docs/research",
    "docs/REPO-MAP.md",
    "AGENTS.md",
    "openspec/specs",
    "include",
    "src",
    "cpptlm",
    "cpptlm_config",
    "scripts",
    "test",
    ".rddf/roadmap",
    ".rddf/improvement-suggestions.md",
    "docs/adr",          # I 类：显式路径行
)

SRC_SUFFIXES = (".md", ".cc", ".hh", ".hpp", ".py", ".sh", ".tsv", ".json", ".yaml", ".yml", ".txt")

#: 指针形态：`docs/adr/<file>.md`。
_PTR = re.compile(r"docs/adr/(ADR-[A-Za-z0-9._-]*\.md)")

#: 排除台账 / 基线台账。
EXCLUDE_REL = "scripts/test/adr_pointer_resolution_exclude.txt"
BASELINE_REL = "scripts/test/adr_pointer_resolution_baseline.txt"


# ────────────────────────────── 基础工具 ──────────────────────────────


def _read_text(path: Path) -> str:
    try:
        return path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return ""


def _iter_scope_files(root: Path):
    for rel in SCOPE_PATHS:
        p = root / rel
        if p.is_file():
            yield p
            continue
        if not p.is_dir():
            continue
        for dirpath, dirnames, filenames in os.walk(p):
            dirnames[:] = [d for d in dirnames if d not in ("__pycache__", ".git")]
            for fn in filenames:
                if fn.endswith(SRC_SUFFIXES):
                    yield Path(dirpath) / fn


def _load_ledger(path: Path) -> dict[str, str]:
    """读台账：`路径<TAB|空白>理由`（`#` 开头为注释；缺理由 ⇒ 视为**非法条目**）。

    ⚠ 分隔符宽容：**制表符或空白**皆可（台账是人写的 ⇒ 两种都要认）；
      键 = 首个空白前的 token（路径本身不含空白）⇒ 理由 = 余下部分（去掉行内 `#` 前缀）。
    """
    out: dict[str, str] = {}
    if not path.is_file():
        return out
    for line in _read_text(path).splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        parts = line.split(None, 1)
        key = parts[0].strip()
        reason = parts[1].strip() if len(parts) > 1 else ""
        if reason.startswith("#"):
            reason = reason.lstrip("#").strip()
        out[key] = reason
    return out


def _live_adr_names(root: Path) -> set[str]:
    d = root / LIVE_ADR_DIR
    if not d.is_dir():
        return set()
    return {p.name for p in d.iterdir() if p.is_file() and p.name.startswith("ADR-")}


def _archived_adr_names(root: Path) -> set[str]:
    """归档清单里**有登记行**的 ADR 文件名（判据①的②分支）。"""
    text = _read_text(root / ARCHIVE_REGISTRY)
    return set(re.findall(r"\./(ADR-[A-Za-z0-9._-]+\.md)", text))


def _mechanical_skip(token: str) -> str | None:
    """机械跳过规则（规则固定在代码里 ⇒ 不进台账）。"""
    if "..." in token:
        return "省略号形态（散文引用，非可判路径）"
    if token.startswith("ADR-SOC-"):
        return "跨仓 ADR（ArchForge 侧 · per docs-archived/adr/README.md §范围）"
    return None


# ────────────────────────────── 判据实现 ──────────────────────────────


def collect_violations(root: Path) -> dict[str, list[str]]:
    """返回 {指针路径: [证据文件…]} —— 仅含**未被机械规则 / 排除台账**豁免的违规。"""
    live = _live_adr_names(root)
    archived = _archived_adr_names(root)
    exclusions = _load_ledger(root / EXCLUDE_REL)
    self_path = Path(__file__).resolve()
    viol: dict[str, list[str]] = {}
    for path in _iter_scope_files(root):
        if path.resolve() == self_path:
            continue                      # ⛔ 自指：闸自身的自测字面量不是载体引用
        text = _read_text(path)
        if "docs/adr/ADR-" not in text:
            continue
        try:
            rel = str(path.relative_to(root))
        except ValueError:
            rel = str(path)
        for token in set(_PTR.findall(text)):
            if token in live or token in archived:
                continue                      # 判据①：已解析
            if _mechanical_skip(token):
                continue                      # 机械规则
            if token in exclusions:
                continue                      # 判据③：排除台账
            viol.setdefault(token, []).append(rel)
    return viol


def check_baseline(root: Path, viol: dict[str, list[str]]) -> tuple[list[str], list[str]]:
    """判据②：基线只减不增。

    返回 (基线外的新增违规, 已不再命中的基线条目)。
    """
    baseline = _load_ledger(root / BASELINE_REL)
    new_viol = [t for t in viol if t not in baseline]
    stale = [t for t in baseline if t not in viol]
    return sorted(new_viol), sorted(stale)


def check_ledgers(root: Path) -> list[str]:
    """判据③：排除台账的**理由须非空** + 已不再命中的条目（可清理）。"""
    problems: list[str] = []
    exclusions = _load_ledger(root / EXCLUDE_REL)
    viol = collect_violations(root)
    live = _live_adr_names(root)
    archived = _archived_adr_names(root)
    for token, reason in sorted(exclusions.items()):
        if not reason:
            problems.append(f"排除台账条目 `{token}` 缺理由（⛔ 排除须可审计）")
            continue
        if token in live or token in archived:
            problems.append(f"排除台账条目 `{token}` 已可解析 ⇒ 可清理")
            continue
        if token in viol:
            problems.append(f"排除台账条目 `{token}` 已不再命中 ⇒ 可清理")
    return problems


# ────────────────────────────── 自测（fixture 仓） ──────────────────────────────


def _fixture_repo(base: Path) -> Path:
    """fixture 仓：1 个现役 ADR + 1 个归档清单 + 1 个悬空指针。"""
    (base / "docs" / "adr").mkdir(parents=True)
    (base / "docs" / "adr" / "ADR-X.1-live.md").write_text("# live\n", encoding="utf-8")
    (base / "docs-archived" / "adr").mkdir(parents=True)
    (base / "docs-archived" / "adr" / "README.md").write_text(
        "| [ADR-X.9-archived.md](./ADR-X.9-archived.md) | 议题 | 原因 | — |\n", encoding="utf-8")
    (base / "docs" / "architecture").mkdir(parents=True)
    (base / "docs" / "architecture" / "arch.md").write_text(
        "见 `docs/adr/ADR-X.1-live.md` 与 `docs/adr/ADR-X.9-archived.md` 与 `docs/adr/ADR-X.7-dangling.md`\n",
        encoding="utf-8")
    (base / EXCLUDE_REL).parent.mkdir(parents=True, exist_ok=True)
    (base / EXCLUDE_REL).write_text("# fixture 排除台账\n", encoding="utf-8")
    (base / BASELINE_REL).write_text("# fixture 基线台账\n", encoding="utf-8")
    env = dict(os.environ, GIT_AUTHOR_NAME="gate", GIT_AUTHOR_EMAIL="gate@local",
               GIT_COMMITTER_NAME="gate", GIT_COMMITTER_EMAIL="gate@local")
    for cmd in (["git", "init", "-q"], ["git", "add", "-A"], ["git", "commit", "-qm", "fixture"]):
        subprocess.run(cmd, cwd=base, check=True, env=env, capture_output=True)
    return base


def _verdicts(root: Path) -> tuple[int, list[str], list[str], list[str]]:
    viol = collect_violations(root)
    new_viol, stale = check_baseline(root, viol)
    problems = check_ledgers(root)
    rc = 1 if (new_viol or problems) else 0
    return rc, sorted(new_viol), stale, problems


def selftest() -> int:
    """决定性变异自测（fixture 仓 · 零工作树污染）。"""
    base = Path(tempfile.mkdtemp(prefix="adr-pointer-selftest-"))
    failures: list[str] = []

    def check(name: str, ok: bool, detail: str = "") -> None:
        mark = "\033[0;32m✓\033[0m" if ok else "\033[0;31m✗\033[0m"
        print(f"  {mark} {name}{(' —— ' + detail) if detail else ''}")
        if not ok:
            failures.append(name)

    try:
        repo = _fixture_repo(base / "repo")
        rc, new_viol, stale, problems = _verdicts(repo)
        check("基线：悬空指针报红", rc == 1 and new_viol == ["ADR-X.7-dangling.md"],
              f"rc={rc} new={new_viol}")

        # 变异 1：把悬空指针登记进基线 ⇒ 绿（基线是合法出口）
        (repo / BASELINE_REL).write_text(
            "# fixture 基线台账\nADR-X.7-dangling.md  # fixture：既有违规，待 architect 面处置\n",
            encoding="utf-8")
        rc, new_viol, stale, problems = _verdicts(repo)
        check("变异 1（登记进基线）⇒ 绿", rc == 0 and not new_viol, f"rc={rc}")

        # 变异 2：基线外新增一处悬空 ⇒ 必红（基线只减不增）
        (repo / "docs" / "architecture" / "arch2.md").write_text(
            "见 `docs/adr/ADR-X.8-new-dangling.md`\n", encoding="utf-8")
        rc, new_viol, stale, problems = _verdicts(repo)
        check("变异 2（基线外新增违规）⇒ 红", rc == 1 and new_viol == ["ADR-X.8-new-dangling.md"],
              f"rc={rc} new={new_viol}")

        # 变异 3：把该新增登记进基线 ⇒ 绿
        (repo / BASELINE_REL).write_text(
            "# fixture 基线台账\nADR-X.7-dangling.md  # fixture：既有违规\n"
            "ADR-X.8-new-dangling.md  # fixture：新增违规\n", encoding="utf-8")
        rc, new_viol, stale, problems = _verdicts(repo)
        check("变异 3（基线扩容）⇒ 绿（基线只减不增靠**闸红**而非靠闸拦扩容）", rc == 0,
              f"rc={rc}")

        # 变异 4：归档清单登记 ⇒ 该指针**解析通过**（判据①的②分支）
        (repo / "docs-archived" / "adr" / "README.md").write_text(
            "| [ADR-X.9-archived.md](./ADR-X.9-archived.md) | 议题 | 原因 | — |\n"
            "| [ADR-X.8-new-dangling.md](./ADR-X.8-new-dangling.md) | 议题 | 归档 | — |\n",
            encoding="utf-8")
        rc, new_viol, stale, problems = _verdicts(repo)
        check("变异 4（归档清单登记）⇒ 解析通过", rc == 0 and not new_viol, f"rc={rc} new={new_viol}")

        # 变异 5：基线条目已不再命中（悬空指针被修掉）⇒ 报「可清理」
        (repo / "docs" / "architecture" / "arch.md").write_text(
            "见 `docs/adr/ADR-X.1-live.md` 与 `docs/adr/ADR-X.9-archived.md`\n", encoding="utf-8")
        (repo / BASELINE_REL).write_text(
            "# fixture 基线台账\nADR-X.7-dangling.md  # fixture：已修复\n", encoding="utf-8")
        rc, new_viol, stale, problems = _verdicts(repo)
        check("变异 5（基线条目已不再命中）⇒ 报可清理", stale == ["ADR-X.7-dangling.md"],
              f"stale={stale}")
    finally:
        shutil.rmtree(base, ignore_errors=True)

    if failures:
        print(f"\033[0;31m❌ selftest: {len(failures)} 项未通过\033[0m")
        return 1
    print("\033[0;32m✅ selftest:6/6 变异全部符合预期（4 个判据面均有牙）\033[0m")
    return 0


# ────────────────────────────── 入口 ──────────────────────────────


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="ADR 指针解析闸（ADR-GOV-02 D6）")
    ap.add_argument("--root", default=None, help="项目根（默认取脚本上溯 2 级）")
    ap.add_argument("--selftest", action="store_true", help="决定性变异自测")
    args = ap.parse_args(argv)

    if args.selftest:
        return selftest()

    root = Path(args.root).resolve() if args.root else Path(__file__).resolve().parents[2]
    print("══ ADR 指针解析闸（per ADR-GOV-02 D6）══")
    print(f"  项目根 = {root}")
    viol = collect_violations(root)
    new_viol, stale = check_baseline(root, viol)
    problems = check_ledgers(root)
    if new_viol:
        print(f"\033[0;31m✗ {len(new_viol)} 处 ADR 指针未解析（基线外）：\033[0m")
        for token in new_viol:
            print(f"    {token}\n        证据：{'、'.join(viol[token][:3])}")
    else:
        print("\033[0;32m✓ 全部 ADR 指针已解析（文件存在 或 归档清单有登记行）\033[0m")
    if stale:
        print(f"\033[0;33m⚠ 基线中 {len(stale)} 条已不再命中（可清理）：{', '.join(stale)}\033[0m")
    for p in problems:
        print(f"\033[0;33m⚠ {p}\033[0m")
    return 1 if (new_viol or problems) else 0


if __name__ == "__main__":
    sys.exit(main())
