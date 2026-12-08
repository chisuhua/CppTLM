# verify · M5 TlmUnit 端口边界 payload_type 校验

> **change**: `cpptlm-tlm-unit-payload-type-validation`（已归档：`openspec/changes/archive/2026-12-08-cpptlm-tlm-unit-payload-type-validation/`）
> **判据来源**: `proposal.md` `## Acceptance`（15 条 AC，经 planner 回写机制口径后为最终版）—— 优先级 1（用户本次未另给验收条件）
> **实现锚点**: `c51d7296`（归档合并后的 main 提交；与验收时的实现分支 tip `90d81309` 代码面一致）
> **判定落盘**: `.rddf/state/verifier/.ac-verdict-cpptlm-tlm-unit-payload-type-validation.json`（schema v2，`verification_state=passed`）
> **已用轮次**: 1 / 3（`RDDF_VERIFIER_MAX_LOOPS=3`）

## 1. 判定汇总

15 / 15 AC **pass**，0 fail。逐条判定与证据见 verdict cache（每条含 ≥1 条工具证据）。

| AC | 主题 | 判定 | 关键证据 |
|---|---|---|---|
| AC-1 | 已注册 id 正例 | pass | `[tlm_unit][packet-plane][payload-type]` 4 assertions 绿（`PortPair` + `REQUIRE_NOTHROW`） |
| AC-2 | 出向未注册 ⇒ 拒绝 | pass | 探针 AC-2；变异 M1a 变红 |
| AC-3 | 四调用点矩阵 | pass | 探针 AC-3a~d；变异 M1a~d 四点各变红 |
| AC-4 | 序 2 先于序 3/4/5 | pass | 探针出向 ×2 + 入向 ×1；变异 M4 三条全红 |
| AC-5 | 序 4 先于序 5 | pass | 探针 AC-5a/5b；变异 M2 变红 |
| AC-6 | `contains_id` 判别力 | pass | 变异 R1/R2/R3（恒 true / 索引不同步 / 忽略 id 0）各自被抓 |
| AC-7 | registry 向后兼容 | pass | `[tlm_unit][registry]` 17 assertions（含 A-7）；签名零改动、`next_id_=0` 未动 |
| AC-8 | 既有边界零回归 | pass | 四标签 17/76/179/184 全绿；**全量 886945 assertions / 2656 cases 全绿** |
| AC-9 | 冻结面 + codec 最小 diff | pass | 冻结面 `git diff --name-only` 空；codec `+2 −15`（新增仅注释） |
| AC-10 | 零注册纪律 | pass | `--list-types` 与基线逐行一致（64 类型） |
| AC-11 | fixture 迁移 | pass | 5 处改 `g_m5_payload_type.id`（`:225 :248 :273 :629 :662`）；静态初始化 registrar |
| AC-12 | 拒绝路径不泄漏 | pass | 探针 AC-12 池计数回基线；变异 M5 变红 |
| AC-13 | 契约载体 | pass | delta MODIFIED + PPR-02/03 守恒 + PPR-19 新增；`openspec validate --strict` = valid |
| AC-14（proposal 中编号为 AC-15） | 空注册表也拒绝 | pass | 探针 ⓪（表为空时 send ⇒ payload_type）；变异 M3 / R1 变红 |
| AC-15（proposal 中编号为 AC-14） | 并发语义（只读） | pass | 端口头零 `register_type`；全仓注册点仅 `poc_units.hh:33`；`contains_id` 为 `const`；头注释声明 |

> ⚠️ **编号说明**：proposal 中 `AC-15` 段文字出现在 `AC-14` 之前，staged context 按 bullet 顺序编 id ⇒ cache 里 `AC-14` 承载空注册表条款、`AC-15` 承载并发语义条款。判定按**条款文字**而非编号。

## 2. 变异取证（判别力实测，非声明）

| 变异 | 结果 |
|---|---|
| M1a/b/c/d 删四个调用点判定 | ✅ 各自被抓（AC-3a~d / AC-2 / AC-15） |
| M2 序 5 前移到序 4 之前 | ✅ AC-5b 变红 |
| M3 `size()==0 ⇒ return` | ✅ AC-15(空表) 变红 |
| M4 请求方向跳过序 2 | ✅ AC-4 三条变红 |
| M5 判定移出 `send` 的 try | ✅ AC-12 池计数变红 |
| R1 `contains_id` 恒 true | ✅ AC-15(空表) + 稠密空位断言变红 |
| R2 注册后不置位 | ✅ 「register_type 后 contains_id 应为 true」+ 正例变红 |
| R3 忽略 id 0 | ✅ 同上 |

**实施期修掉的判据空洞**：M2 首轮**未被抓住** —— AC-5 原 fixture 用「完全无 `TxnBlockExt`」的包，`type_id` 恒 0 且 0 已被探针测试类型占用 ⇒ 顺序倒置测不出。已加固为 **AC-5b（`handle==0` + 未注册稠密空位）**，加固后 M2 复现红色、还原复绿。

## 3. 失败项与路由

无。`failed_acs = []`，无需回环。

## 4. 遗留清扫（本次范围）

| 检查 | 结果 |
|---|---|
| TODO / FIXME / 半截实现 | 8 个改动文件命中 0（`test_tlm_unit_packet_plane.cc` 的 `XXXXXX` 是 `mkdtemp` 模板，误报） |
| 注释掉的代码 | 无 |
| 临时调试日志 | 无；探针的 3 处 `printf` 是**裸 main 的失败报告**（无 Catch2 可用），非调试残留 |
| 被 skip 的测试 | 无（本次未新增 `.skip` / `SKIP(`） |
| 未替换的 mock | 无 |
| 临时 fallback 分支 | 无（`detail::validate_outbound_packet` 是唯一实现点，两份旧 `validate_outbound` 已删除） |

## 5. 环境备注（非 AC 失败，已核实）

- worktree 首轮全量出现 **6 个失败**，全部落在 `[cep]` 三个用例（读 `openspec/changes/archive/**` 的 `!text.empty()` 断言）。根因：`openspec/changes/archive/` 在 `.gitignore:64` 被忽略且未跟踪，而 `git worktree add` 只建 HEAD 内容 ⇒ 新 worktree 缺 106 个归档条目。把主仓归档件同步进 worktree 后三套件全绿、全量回到 0 failures。
- `phase3_archive.sh` 报 `commit_archive_moves: git add failed` —— 同一 gitignore 根因（归档件被忽略）。已 `git add -f` 补齐并单独提交（`d520db59`），与既有归档被跟踪的先例一致。
- 归档合并后主仓重新构建：`build rc=0`、`[tlm_unit] rc=0`、探针 `probe OK` ⇒ 合并后的 main 树本身可编译并通过目标测试。
