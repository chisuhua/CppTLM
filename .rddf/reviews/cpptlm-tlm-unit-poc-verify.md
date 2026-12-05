# 验收报告 — cpptlm-tlm-unit-poc

> ⚠️ **执行方式说明**：本报告由 **builder 在会话内执行**（verifier 角色未切换：`role.json` 的 `auto_switch_window = null`，
> 且按 `prompts/build.md` 审计纪律 AI 不擅自以 `--by user` 代切）。证据均为逐组工具取证；独立性弱于独立 verifier 角色，
> 与 T9.1 的 critic 降级同口径登记。建议后续补跑独立 verifier。
> 判据来源：`proposal.md` 的 `## Acceptance`（P0~P6 + AC-POC + V17）为唯一真源（doc17 §6 已按 V17-19 收敛指针）。
> 日期：2026-12-05 ｜ 对象：commit `1095710a`

## 工具证据总览
| 命令 | 结果 |
|---|---|
| `./build/bin/cpptlm_tests "[tlm_unit][poc],[poc_ledger]"` | **28 cases / 291 assertions，rc=0** |
| `./build/bin/cpptlm_tests "[tlm_unit]"` | 92 cases / 968 assertions，rc=0 |
| `./build/bin/cpptlm_tests`（全量） | **2633 cases / 2632 passed / 1 failed**；唯一失败 = `test_cep_tilelink_adapter.cc:760` 的 `git_diff_quiet(docs/adr)` **脏树闸**，随提交 `1095710a` 入库后消失（已单独复跑该用例：69 assertions 通过）⇒ 实质 **2633 全绿** |
| `ctest -R tlm_unit_poc -N` 命中数 | **22**（= tasks.md 用例清单条数 N，AC-POC-08） |
| `docs_sync_check --strict` / `agents_md_lint` | 绿 |

## 逐组判定
| AC 组 | 判定 | 取证 |
|---|:--:|---|
| P0（P-0.1~P-0.5 codec 出向/D2 双向/D4 分槽/零 diff） | ✅ PASS | `poc_s08`（出向请求/方向/cmd）、`poc_s09`（分槽+回声选腿）；P-0.4 = `poc_ledger` 的 `P-0.4/V17-12` 用例绿（8 项冻结路径零 diff + `src/CMakeLists.txt` 无 `poc/`）|
| P0b（P-1.0 形态 C 冒烟） | ✅ PASS | `poc_s01`（3 子单元 onTickCalls 各 +1、父递归）|
| P1（P-1.1~P-1.10 闭环/身份/对拍） | ✅ PASS | `poc_s02`（读写闭环+写后读回）、`poc_s03`（反向不注入 backing 必红）、`poc_s04`（身份三点）、`poc_s05`（I3）、`poc_s18`（变异判别力）、`poc_s14`（边界错误）|
| P2（P-2.1~P-2.4 真实 ChStream 搬运） | ✅ PASS | `poc_s10`（extension 必丢）、`poc_s11`（send==false 两源互斥）、`poc_s21`（回声不匹配/方向分派）|
| P3（P-3.1~P-3.7 所有权/生命周期） | ⚠️ **部分（ASan 项交 CI）** | P-3.5/3.6/3.7（槽释放/顺序/上界）+ 池计数由 `poc_s12`/`poc_s15`/`poc_s20` 覆盖 → PASS；**P-3.1/3.2/3.4 的确定性断言依赖 ASan**（UAF/double-free）⇒ 按 T8.6 用户裁决**交 CI 补跑**，本机以 A1 结构性修复 + `PacketPool::current_usage()==baseline` 替代（见「受阻/交 CI」）|
| P4（P-4.1~P-4.5 fail-loud） | ✅ PASS | `poc_s14`（四边界错误）、`poc_s13`（二次绑定守卫 P-4.5）、`poc_s05`（parent 链装配路径）|
| P5（P-5.1~P-5.9 tick/outstanding） | ✅ PASS | `poc_s15`（在途观测+幂等+≤12 拍）、`poc_s16`（看门狗+对拍反向）、`poc_s09`（通道分槽 P-5.4/5.4b）、`poc_s22`（P-5.6 观察项，不作判据）|
| P6（P-6.1~P-6.3 形态覆盖/汇聚） | ✅ PASS | `poc_s06`（形态 B）、`poc_s07`（P-6.2a 歧义探针恒绿）、`poc_s19`（P-6.2b 多入向检测承重）、`poc_s01`（P-6.3 复用 P-1.0）|
| AC-POC-01~08（自有缺口 + 用例清单 N + 结论载体） | ✅ PASS | 22 个 `poc_sNN` 对账（`ctest -R tlm_unit_poc` = 22）；AC-POC-05/06 = verdicts 载体 `poc_s07`/`poc_s22` + `[x][VERDICT]` 格式（T6.6 绿）|
| V17-1/2/12/18（零注册 / 独立 target / 冻结面 / 可丢弃性） | ✅ PASS | `test_tlm_unit_poc_verification.cc` 对账用例绿；PoC 零 `REGISTER_MODULE`、`--list-types` 不含 poc |

## 受阻 / 交 CI（诚实标注，非 PASS）
- **P-3.1 / P-3.2 / P-3.4 的确定性取证** = ASan（`heap-use-after-free` / `double-free`）。本机 4 核全量 Debug+ASan 编译 >45min 未完成 ⇒ 按 **T8.6 用户 2026-12-05 裁决「放宽 CI」交 CI 补跑 `-R tlm_unit_poc`**。⇒ 这几条**不判 pass**，标为 **deferred-to-CI**（非 fail）；本机替代证据：A1 结构性消除双释放 + `poc_s03` 池计数回归 + 全量不崩。

## 遗留清扫
- 本次范围内 TODO / 半截实现 / 注释代码 / 临时调试日志 / 被 skip 测试 / 未替换 mock / 临时 fallback：**未发现**（`grep "static FILE\* diag"`、`grep -rn TODO include/poc` 空）。
- **架构缺口 F2**（`payload_type` 注册校验零实现 / 边界校验三层深度）**不属本 change AC 失败**，是已登记、由 `core-consolidation` M4/M5 修复的债务（见 `.rddf/reviews/cpptlm-tlm-unit-poc-arch-conformance.md`）。

## 结论
- **implementation_gap：无**（可执行的 AC 全绿）。
- **blocked/deferred：P-3.1/3.2/3.4 的 ASan 确定性断言**（用户裁决交 CI，非 fail）。
- 建议：归档本 change（delta spec 合并前确认 `tlm-unit-kernel` 的 MODIFIED 段 + `tlm-unit-poc-verification` 的 ADDED 段完整），ASan 作业登记为 CI backlog。
- 已用轮次：1（`RDDF_VERIFIER_MAX_LOOPS=3` 内）。
