# 验收报告 · cpptlm-port-manager-ownership-lifetime

> **判定**：✅ **PASS**（18/18 AC 通过，0 失败）
> **验收者**：verifier 角色（rdd-verifier v2.0 · LLM Verification Protocol）
> **实现分支 tip**：`aa28fb6255855c642864965b68580e206957d548`
> **已用轮次**：1 / 3
> **verdict cache**：`.rddf/state/verifier/.ac-verdict-cpptlm-port-manager-ownership-lifetime.json`
> **loop state**：`.rddf/state/verifier/cpptlm-port-manager-ownership-lifetime.json`（`route=archive-ready`）

---

## 判据来源（优先级序）

1. 用户本次指令：「推进 C1 实施，直到最后切 verifier 验收 → 归档」（未给额外验收条件）
2. `openspec/changes/cpptlm-port-manager-ownership-lifetime/proposal.md` 的 `## Acceptance` 段（AC-1~AC-18，18 条）
3. 决策真源 `docs/adr/ADR-X.23-tlm-unit-port-ownership-lifecycle.md` 的 V23-1~V23-9（AC-1~AC-9 的一一映射来源）

---

## 验证顺序与结果

### 1. 编译 / 静态检查

| 项 | 命令 | 结果 |
|---|---|---|
| 单文件自包含（AC-18） | `g++ -std=c++17 -I include -I include/core -fsyntax-only include/core/port_manager.hh` | **rc=0** |
| Release 全量构建 | `cmake --build build -j2` | 100% Built target |
| ASan 全量构建 | `cmake --build build-asan -j2`（Debug + `-DUSE_ASAN=ON`） | 100% Built target |
| AGENTS.md 体量闸 | `python3 scripts/test/agents_md_lint.py --all` | **PASS**（10177 B / 上限 10240） |
| 文档路径闸 | `bash scripts/test/docs_sync_check.sh` | **PASS**（缺失路径 0） |

### 2. 单元测试（Release）

| 组 | 结果 |
|---|---|
| `[port_manager]` | 9 cases / 35 assertions **全绿** |
| `[tlm_unit]` | 92 cases / 972 assertions **全绿** |
| `[simmodule]` | 44 cases / 184 assertions **全绿** |
| ctest `port_manager_ownership` | **PASS** |
| ctest `port_manager_teardown_check` | **PASS** |

### 3. 集成 / 端到端（ASan，泄漏与 UAF）

| 面 | 结果 |
|---|---|
| `[port_manager]` ASan | 9 cases / 35 assertions 全绿，**0 UAF / 0 泄漏** |
| `[tlm_unit]` ASan | 92 cases / 972 assertions 全绿，**零 LSan 输出**（F-3 的 1808 B / 8 处归零） |
| 8 个消费组 ASan | UAF/double-free **全 0**；`port_manager.hh` 帧 **全 0** |
| 全量 `~[vram_ctrl]` ASan | 2637 cases / 2629 passed / 8 failed（全为 CEP 文档读取类，见下）；UAF/double-free **0**；`port_manager.hh` 帧 **0** |

### 4. 边界与错误路径

| 边界 | 判据 | 结果 |
|---|---|---|
| mirror 端口外部拥有 | AC-3：析构 `PortManager` 后外部仍可解引用 | PASS（`PM-AC3`） |
| 同标签重复注册 | AC-14：两对象都存活 + map 取后者 + id 0 取前者 | PASS（`PM-AC14`） |
| 跨 Owner 模板实参 | AC-12：`UpstreamPort<A>` + `<B>` 共存 0 泄漏 | PASS |
| 同端口两 pair（F-19） | AC-16：0 UAF + 0 泄漏（不变 double-free） | PASS（`PM-AC16`） |
| 跨模块 teardown | AC-13：先销毁对端属主再释放 pair ⇒ 0 UAF | PASS（`PM-AC13`） |
| 拷贝/移动 | AC-7：四条 `= delete` + `STATIC_REQUIRE` | PASS |

### 5. 判别力（防平凡满足）

| 判据 | 反证方式 | 结果 |
|---|---|---|
| AC-10 | 用 `HEAD:include/core/port_manager.hh`（裸 `new` 版）编译**同一** ASan 探针 | 旧版：3 处 Direct leak（200 B × 3），栈帧 `port_manager.hh:170` ×2 + `:187`（grep 计数 12）；新版：`PROBE OK`、0 泄漏 |
| AC-9 | `--self-test` 注入 `~Foo(){ getPortManager(); }` fixture | `HIT .../bad_dtor.hh:1` ⇒ 脚本报红 |

---

## 逐条判定

| AC | 判定 | 关键证据 |
|---|---|---|
| AC-1 | ✅ pass | `[tlm_unit]` ASan 零 LSan + 局部 fixture 0 泄漏 |
| AC-2 | ✅ pass | 属主/视图成对 push；`PM-AC2` 逐位地址断言 |
| AC-3 | ✅ pass | `PM-AC3`；mirror 只写 map |
| AC-4 | ✅ pass | 8 组 UAF/double-free = 0；全量辅判据 UAF/dfree = 0 |
| AC-5 | ✅ pass | 8 组 + 全量 `port_manager.hh` 帧 = 0；剩余泄漏归 F-14 / F-18 |
| AC-6 | ✅ pass | 5 配置 rc=0；`module_factory.cc`/`topology_dumper.hh` 零 diff |
| AC-7 | ✅ pass | 四条 `= delete` + `STATIC_REQUIRE` |
| AC-8 | ✅ pass | 6 条不变量 + `PM-AC8` doc 断言 |
| AC-9 | ✅ pass | `scanned=361 hits=0` + 反向 fixture 检出 |
| AC-10 | ✅ pass | 旧版 12 处 `port_manager.hh:170/187` 帧 vs 新版 0 |
| AC-11 | ✅ pass | `PM-AC11` ASan 0 泄漏 |
| AC-12 | ✅ pass | `PM-AC12` 跨 Owner 共存 |
| AC-13 | ✅ pass | `PM-AC13` 0 UAF + `[simmodule]` 全绿 |
| AC-14 | ✅ pass | `PM-AC14` 三断言（size/map/id） |
| AC-15 | ✅ pass | `instances.clear()` 存在且文件零 diff |
| AC-16 | ✅ pass | `PM-AC16` 0 UAF / 0 泄漏 |
| AC-17 | ✅ pass | `leak-audit.md`（5689 B）含窄口径绿门 + 分组判据 + 仍红登记 + 全量 ctest 定性 |
| AC-18 | ✅ pass | `<type_traits>` 存在 + `-fsyntax-only` rc=0 |

---

## 失败项与路由建议

**无失败项**。`failed_acs = []`，`route = archive-ready`。

### 需要说明的非阻断项

| 项 | 定性 | 处置 |
|---|---|---|
| 全量 `~[vram_ctrl]` 的 8 个断言失败 | **worktree 环境例外**（`read_repo_file` 读 `openspec/changes/archive/**` 为空，被 `.gitignore:64` 排除） | 主仓（HEAD `0afd08db`）对应 ctest 条目 93/94/95/119/129/191 **全部 PASS** ⇒ 非本 change 缺陷 |
| LSan 9973406 B / 406257 allocs（全量） | 既有泄漏（F-14 `TickEvent` + 测试侧 payload） | 按 AC-5 归 D7 类②/④，backlog 已具名 |
| ctest 全量 17 failed | 1 条本 change 引入（`agents_md_lint_all`，**已修**）+ 9 条基线既有 + 6 条 worktree 环境 + 1 条 ASan 泄漏 | 见 `leak-audit.md` 逐条定性 |

---

## 遗留清扫（第 5 步）

| 项 | 结果 |
|---|---|
| TODO / 半截实现 | `grep -rn 'TODO\|FIXME' include/core/port_manager.hh` → **0** |
| 注释掉的代码 | 无 |
| 临时调试日志 | 无（`DPRINTF` 是既有宏，非本 change 新增） |
| 被 skip 的测试 | 无（`[port_manager]` 9 cases 全执行） |
| 未替换的 mock | 无（测试用真实 `PortManager` + 真实 `SimObject` 派生 fixture） |
| 临时 fallback 分支 | 无 |
| 越界修改 | 无（`module_factory.cc` / `topology_dumper.hh` / `instances.clear()` 零 diff） |

---

## 已用轮次

**1 / 3**（`RDDF_VERIFIER_MAX_LOOPS=3`）。本轮直接 PASS，无需回环。
