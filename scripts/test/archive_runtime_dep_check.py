#!/usr/bin/env python3
"""归档件**运行时依赖闸** —— 断言「运行时可能读到的归档目录必须已入库」。

背景（2026-12-27 C3/C4 实测 · backlog `cpptlm-worktree-archive-sync`）：
  `openspec/changes/archive/` 被 `.gitignore` 排除 ⇒ `git worktree add` / 干净 clone
  里**缺失** ⇒ 仓内**运行时**读归档件的测试必假红（C3 3 条 + C4 6 条），
  真实回归被环境噪声淹没。
  ⚠ `cep_doc_ref_check.sh` 早已把 `openspec/changes/archive/` **整目录豁免**
  （理由：未 force-add 的归档路径在干净 clone 中**不可判**）⇒ **运行时依赖面无闸覆盖**
  ⇒ 本闸补这一面。

判据面（3 条 · 全部零假阳性设计）：
  ① **运行时字面量路径依赖** —— 作用域源码（去注释后）出现的
     `openspec/changes/archive/<dir>`，且 `<dir>` 是**磁盘上真实存在**的归档目录名
     ⇒ 该目录必须已 tracked。
     ⚠ 「磁盘上不存在」⇒ 自动跳过 ⇒ 通配（`2026-10-20-*`）/ 省略号（`2026-10-28-…`）/
       故意不存在的探针（`9999-00-00-nonexistent-clean-probe`）**天然不误报**。
  ② **按名扫描依赖** —— 作用域源码中出现的 change 名字面量（`cpptlm-*` / `tlm-unit-*`），
     若磁盘上存在**匹配**的归档目录 ⇒ 该目录必须已 tracked
     （C++ 的 `filename().find(change)` / `suffix = "-X"` 两形态）。
  ③ **⏸ 暂存归档契约** —— `proposal.md` 含「暂存归档」标记的归档目录必须已 tracked
     （per `.gitignore:55-63` 的契约：暂存归档 = 唯一设计载体 ⇒ 不入库则引用必然断链）。

作用域 = **仅运行时代码**：`test/` `include/` `src/` `cpptlm/` `cpptlm_config/`
  ⛔ `scripts/test/` **不纳入** —— 那里的 archive 路径是「判据 / 豁免登记面」，
  不是运行时依赖（纳入会把这 3 个目录的豁免清单读成依赖 ⇒ 假阳性）。
  ⛔ 注释**不纳入**（注释引用不影响测试可执行性 ⇒ 属改进 3 的「可解析性」面，另有归属）。

排除台账：`scripts/test/archive_runtime_dep_exclude.txt`
  （**可审计**登记，不是静默忽略；台账条目若已不再命中 ⇒ 报「可清理」，
    台账不得腐化 —— 与 `deferral-registration` 闸的排除台账同形）。

用法：
  python3 scripts/test/archive_runtime_dep_check.py                # 校验（退出码 0 = 绿）
  python3 scripts/test/archive_runtime_dep_check.py --selftest     # 决定性变异自测（fixture 仓，零工作树污染）
  python3 scripts/test/archive_runtime_dep_check.py --root <dir>    # 对拷贝根校验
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

#: 运行时代码作用域（闸脚本自身与 scripts/ 不在其中）。
SCOPE_DIRS = ("test", "include", "src", "cpptlm", "cpptlm_config")

#: 归档件根（相对项目根）。
ARCHIVE_REL = "openspec/changes/archive"

#: 排除台账（可审计登记面）。
EXCLUDE_REL = "scripts/test/archive_runtime_dep_exclude.txt"

#: 源码后缀（只读这些类型；其余跳过）。
SRC_SUFFIXES = (".cc", ".hh", ".hpp", ".py", ".sh", ".cxx")

#: 判据①的字面量模式：`openspec/changes/archive/<token>`。
_ARCHIVE_LITERAL = re.compile(r"openspec/changes/archive/([A-Za-z0-9._\-]+)")

#: 判据②的 change 名形态（`cpptlm-*` / `tlm-unit-*`）。
_CHANGE_NAME = re.compile(r"(?<![A-Za-z0-9-])(cpptlm-[a-z0-9][a-z0-9-]*|tlm-unit-[a-z0-9][a-z0-9-]*)")


# ────────────────────────────── 基础工具 ──────────────────────────────


def _git_ls_files(root: Path, pathspec: str) -> list[str]:
    """`git ls-files <pathspec>`（跟踪集口径 —— 与 `cep_registry_baseline_check.py` 同源）。"""
    try:
        out = subprocess.run(
            ["git", "-C", str(root), "ls-files", "-z", "--", pathspec],
            capture_output=True, text=True, timeout=30,
        )
    except (OSError, subprocess.SubprocessError):
        return []
    if out.returncode != 0:
        return []
    return [p for p in out.stdout.split("\0") if p]


def _strip_comments(text: str) -> str:
    """剥离行注释与块注释（Python `#` / C 系 `//` 与 `/* */`）。

    ⚠ 保守取向：**不做**字符串字面量感知的注释剥离 ⇒ 字符串里出现的 `//` 会截断该行
    剩余部分 —— 这只会**少**扫到内容，不会引入假阳性（宁可漏扫也不误报）。
    """
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    out = []
    for line in text.split("\n"):
        stripped = line.lstrip()
        if stripped.startswith("#"):        # python / shell 行注释
            continue
        out.append(re.sub(r"//.*$", "", line))
    return "\n".join(out)


def _iter_source_files(root: Path):
    for rel in SCOPE_DIRS:
        base = root / rel
        if not base.is_dir():
            continue
        for dirpath, dirnames, filenames in os.walk(base):
            dirnames[:] = [d for d in dirnames if d not in ("__pycache__", ".git")]
            for fn in filenames:
                if fn.endswith(SRC_SUFFIXES):
                    yield Path(dirpath) / fn


def _load_exclusions(root: Path) -> set[str]:
    """读排除台账（每行一个归档目录名；`#` 开头为注释）。"""
    path = root / EXCLUDE_REL
    if not path.is_file():
        return set()
    out = set()
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        out.add(line.split()[0])
    return out


# ────────────────────────────── 判据实现 ──────────────────────────────


def _archive_dirs_on_disk(root: Path) -> set[str]:
    base = root / ARCHIVE_REL
    if not base.is_dir():
        return set()
    return {d.name for d in base.iterdir() if d.is_dir()}


def _tracked_archive_dirs(root: Path) -> set[str]:
    """跟踪集里的**归档目录名**（取 `<prefix>` 后的第一段目录名，不是文件名）。"""
    prefix = ARCHIVE_REL + "/"
    names = set()
    for p in _git_ls_files(root, ARCHIVE_REL):
        if not p.startswith(prefix):
            continue
        rest = p[len(prefix):]
        if "/" in rest:
            names.add(rest.split("/", 1)[0])
    return names


def _staged_archive_dirs(root: Path) -> set[str]:
    """已 `git add` 但未 commit 的归档目录（跟踪集口径须并入，否则入库动作会被误报）。"""
    prefix = ARCHIVE_REL + "/"
    try:
        out = subprocess.run(
            ["git", "-C", str(root), "diff", "--cached", "--name-only", "-z", "--", ARCHIVE_REL],
            capture_output=True, text=True, timeout=30,
        )
    except (OSError, subprocess.SubprocessError):
        return set()
    if out.returncode != 0:
        return set()
    names = set()
    for p in out.stdout.split("\0"):
        if not p.startswith(prefix):
            continue
        rest = p[len(prefix):]
        if "/" in rest:
            names.add(rest.split("/", 1)[0])
    return names


def collect_findings(root: Path) -> list[tuple[str, str, str]]:
    """返回 [(判据面, 归档目录名, 证据)] —— 空列表 = 绿。"""
    findings: list[tuple[str, str, str]] = []
    disk = _archive_dirs_on_disk(root)
    tracked = _tracked_archive_dirs(root) | _staged_archive_dirs(root)
    exclusions = _load_exclusions(root)

    # ① 运行时字面量路径依赖
    literal_hits: dict[str, set[str]] = {}
    # ② 按名扫描依赖
    name_hits: dict[str, set[str]] = {}
    for path in _iter_source_files(root):
        try:
            raw = path.read_text(encoding="utf-8", errors="replace")
        except OSError:
            continue
        code = _strip_comments(raw)
        if "changes/archive" not in code:
            continue
        rel = str(path.relative_to(root))
        for token in _ARCHIVE_LITERAL.findall(code):
            if token in disk:
                literal_hits.setdefault(token, set()).add(rel)
        for name in _CHANGE_NAME.findall(code):
            for d in disk:
                if name in d:
                    name_hits.setdefault(d, set()).add(f"{rel}（change 名 `{name}`）")

    for d, srcs in sorted(literal_hits.items()):
        if d in tracked or d in exclusions:
            continue
        findings.append(("① 运行时字面量路径依赖", d, "、".join(sorted(srcs)[:3])))
    for d, srcs in sorted(name_hits.items()):
        if d in tracked or d in exclusions:
            continue
        if d in literal_hits:          # 已被判据①覆盖 ⇒ 不重复报
            continue
        findings.append(("② 按名扫描依赖", d, "、".join(sorted(srcs)[:3])))

    # ③ ⏸ 暂存归档契约
    base = root / ARCHIVE_REL
    if base.is_dir():
        for d in sorted(disk):
            prop = base / d / "proposal.md"
            if not prop.is_file():
                continue
            try:
                text = prop.read_text(encoding="utf-8", errors="replace")
            except OSError:
                continue
            if "暂存归档" not in text:
                continue
            if d in tracked or d in exclusions:
                continue
            findings.append(("③ ⏸ 暂存归档契约", d, "proposal.md 含「暂存归档」标记"))
    return findings


def stale_exclusions(root: Path) -> list[str]:
    """台账条目已不再命中 ⇒ 报「可清理」（台账不得腐化）。"""
    exclusions = _load_exclusions(root)
    if not exclusions:
        return []
    disk = _archive_dirs_on_disk(root)
    tracked = _tracked_archive_dirs(root) | _staged_archive_dirs(root)
    return sorted(d for d in exclusions if d in disk and d in tracked)


# ────────────────────────────── 自测（fixture 仓） ──────────────────────────────


def _fixture_repo(base: Path) -> Path:
    """搭一个最小 fixture git 仓：1 个归档目录（被 ignore ⇒ 未入库）+ 1 个引用它的源文件。

    ⚠ 必须复刻真实形态：`.gitignore` 排除 `openspec/changes/archive/` ⇒ 归档目录**默认不入库**
    （否则 fixture 会把归档件当已跟踪 ⇒ 基线用例失去牙齿）。
    """
    (base / ARCHIVE_REL / "2026-01-01-cpptlm-fixture").mkdir(parents=True)
    (base / ARCHIVE_REL / "2026-01-01-cpptlm-fixture" / "design.md").write_text("x\n", encoding="utf-8")
    (base / ".gitignore").write_text(f"{ARCHIVE_REL}/\n", encoding="utf-8")
    (base / "test").mkdir()
    (base / "test" / "test_fixture.cc").write_text(
        'const char* kP = "openspec/changes/archive/2026-01-01-cpptlm-fixture/design.md";\n',
        encoding="utf-8",
    )
    (base / EXCLUDE_REL).parent.mkdir(parents=True, exist_ok=True)
    (base / EXCLUDE_REL).write_text("# fixture 排除台账\n", encoding="utf-8")
    env = dict(os.environ, GIT_AUTHOR_NAME="gate", GIT_AUTHOR_EMAIL="gate@local",
               GIT_COMMITTER_NAME="gate", GIT_COMMITTER_EMAIL="gate@local")
    for cmd in (["git", "init", "-q"], ["git", "add", "-A"], ["git", "commit", "-qm", "fixture"]):
        subprocess.run(cmd, cwd=base, check=True, env=env, capture_output=True)
    return base


def _run_gate(root: Path) -> tuple[int, list[tuple[str, str, str]]]:
    findings = collect_findings(root)
    return (1 if findings else 0), findings


def selftest() -> int:
    """决定性变异自测（fixture 仓 · 零工作树污染）。"""
    base = Path(tempfile.mkdtemp(prefix="archive-dep-selftest-"))
    failures = []

    def check(name: str, ok: bool, detail: str = "") -> None:
        mark = "\033[0;32m✓\033[0m" if ok else "\033[0;31m✗\033[0m"
        print(f"  {mark} {name}{(' —— ' + detail) if detail else ''}")
        if not ok:
            failures.append(name)

    try:
        repo = _fixture_repo(base / "repo")
        rc, findings = _run_gate(repo)
        check("基线：未入库的归档目录被报红", rc == 1 and len(findings) == 1,
              f"rc={rc} findings={len(findings)}")

        # 变异 1：把归档目录纳入跟踪 ⇒ 必绿
        subprocess.run(["git", "-C", str(repo), "add", "-f",
                        f"{ARCHIVE_REL}/2026-01-01-cpptlm-fixture/design.md"],
                       check=True, capture_output=True)
        rc, findings = _run_gate(repo)
        check("变异 1（归档件入库）⇒ 绿", rc == 0 and not findings, f"rc={rc}")

        # 变异 2：新增一个未入库的运行时依赖 ⇒ 必红
        (repo / ARCHIVE_REL / "2026-02-02-cpptlm-fixture2").mkdir(parents=True)
        (repo / ARCHIVE_REL / "2026-02-02-cpptlm-fixture2" / "design.md").write_text("y\n", encoding="utf-8")
        (repo / "test" / "test_fixture.cc").write_text(
            'const char* kP = "openspec/changes/archive/2026-02-02-cpptlm-fixture2/design.md";\n',
            encoding="utf-8")
        rc, findings = _run_gate(repo)
        check("变异 2（新运行时依赖未入库）⇒ 红", rc == 1 and len(findings) == 1,
              f"rc={rc} findings={len(findings)}")

        # 变异 3：把该依赖登记进排除台账 ⇒ 绿（台账是可审计的合法出口）
        (repo / EXCLUDE_REL).write_text(
            "# fixture 排除台账\n2026-02-02-cpptlm-fixture2  # fixture：故意不跟踪\n", encoding="utf-8")
        rc, findings = _run_gate(repo)
        check("变异 3（登记进排除台账）⇒ 绿", rc == 0 and not findings, f"rc={rc}")

        # 变异 4：排除台账条目已入库 ⇒ 报「可清理」（台账不得腐化）
        subprocess.run(["git", "-C", str(repo), "add", "-f",
                        f"{ARCHIVE_REL}/2026-02-02-cpptlm-fixture2/design.md"],
                       check=True, capture_output=True)
        stale = stale_exclusions(repo)
        check("变异 4（台账条目已入库）⇒ 报可清理", stale == ["2026-02-02-cpptlm-fixture2"],
              f"stale={stale}")
    finally:
        shutil.rmtree(base, ignore_errors=True)

    if failures:
        print(f"\033[0;31m❌ selftest: {len(failures)} 项未通过\033[0m")
        return 1
    print("\033[0;32m✅ selftest:4/4 变异全部符合预期（3 面均有牙）\033[0m")
    return 0


# ────────────────────────────── 入口 ──────────────────────────────


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(description="归档件运行时依赖闸")
    ap.add_argument("--root", default=None, help="项目根（默认取脚本上溯 2 级）")
    ap.add_argument("--selftest", action="store_true", help="决定性变异自测")
    args = ap.parse_args(argv)

    if args.selftest:
        return selftest()

    root = Path(args.root).resolve() if args.root else Path(__file__).resolve().parents[2]
    print("══ 归档件运行时依赖闸（运行时读到的归档目录必须已入库）══")
    print(f"  项目根 = {root}")
    findings = collect_findings(root)
    stale = stale_exclusions(root)
    if findings:
        print(f"\033[0;31m✗ {len(findings)} 处运行时依赖的归档目录未入库：\033[0m")
        for face, d, ev in findings:
            print(f"    [{face}] {d}\n        证据：{ev}")
    else:
        print("\033[0;32m✓ 全部运行时依赖的归档目录均已入库\033[0m")
    if stale:
        print(f"\033[0;33m⚠ 排除台账中 {len(stale)} 条已不再命中（可清理）：{', '.join(stale)}\033[0m")
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main())
