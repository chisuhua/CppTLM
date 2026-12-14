# 验收报告 — `cep-ssp-l3-wiring`（回溯补建 · 2026-12-14）

> **change**：`openspec/changes/archive/2026-11-30-cep-ssp-l3-wiring/`（2026-11-30 归档 · delta 已合并 · `tasks.md` 8 勾 / 0 未勾）
> **形态**：**回溯补建**（`archive_verify_check.sh` 报「归档 change 缺独立验收报告」⇒ 本报告按**入库件 + 零写盘断言**重新取证，⛔ 不重跑 2026-11-30 的人工/交互步骤、⛔ 不重写历史结论）
> **验收人**：builder（角色内建验收面）· **日期**：2026-12-14 · **已用轮次**：1

## 〇、判据来源

- **19 条 Acceptance 条目** = `openspec/changes/archive/2026-11-30-cep-ssp-l3-wiring/proposal.md` 的 `## Acceptance` 段（该 change 的条目**无 AC 编号**，本报告按原文标题逐条映射）。
- 决策依据 = `ADR-CEP-24` SU#9（L3 三准入条件 V-24-18/19/20）+ `ADR-CEP-12` §11（实例级权威分区）+ `ADR-CEP-07A` SU 2026-11-26（例外集）。

## 一、结论

| 项 | 结果 |
|---|---|
| 逐条判定 | **9 ✅ / 10 ◐（未逐条重放）/ 0 ⛔** |
| 证据主轴 | `bash scripts/cep/ssp_l3_run.sh --verify-committed` rc=0（**零写盘**）· `./build/bin/cpptlm_tests "[cep]"` **659 例 / 14353 assertions 全绿** · `bash scripts/test/cep_freeze_check.sh` 通过 |
| 归档时实施面 | `tasks.md` **8 / 8 完成** |

## 二、逐条判定（每条含工具证据）

| # | Acceptance 条目（原文标题缩写） | 取证命令 | 实测 | 判定 |
|---|---|---|---|---|
| 1 | 消除静默零效（硬前置）：准入表内 | `grep -n SspDrivenProtocolEngine include/core/param_admission.hh` | `:108` 在准入表内（`:103` 注释列 `ssp_id` / `event_map_ref` 为必填键） | ✅ |
| 2 | 准入连带面 · 逐件写死 | `grep -n SspDriven configs/cep_templates/minimal_ssp_soc.template.json` | `:9-10` 两个引擎 `"params": {}`（生成器填充位，未预填） | ✅ |
| 3 | 注入触发条件可判定 | `bash scripts/cep/ssp_l3_run.sh --verify-committed` | 「✓ 注入成立 + 四类出口逐类可分」· 装配闸 `PASS (mounted=mesh_cap)` | ✅ |
| 4 | 跨一致性（`ssp_id` ↔ 桥 `user:<id>` 不一致 ⇒ 装配期红） | 同上 | 输出含 `ssp_id mismatch: engine=other_ssp bridge=mesh_cap_ssp (module=ssp0)` + 「协议桥装配失败」 | ✅ |
| 5 | 注入 fail-closed（按签名） | 同上 | 输出含 `SSPENG-01 (event_map 未登记该 ssp_id: mesh_cap_ssp)` 与「引擎声明了 user-defined SSP 但未被任何 user-defined 桥注入」 | ✅ |
| 6 | 路径解析基准写死（相对 CWD） | — | ⛔ **本次未复跑**（该条为装配期错误路径实验，重放会改写或依赖 CWD 状态） | ◐ |
| 7 | 路径边界 fail-closed（空串 / 目录 / 不存在） | — | ⛔ **本次未复跑**（同上） | ◐ |
| 8 | `event_map` 形态合规（flow 键集 = 载荷域全组合） | `python3 -c` 读 `configs/cep_event_maps/user/mesh_cap_ssp.events.json` | 实测 flow 键集 = **`request` 4 / `writeback` 2**（**不含** `completion` / `snoop` / `snoop_resp`）⇒ 与 AC 写死的「全组合」**不一致** | ◐ ⚠️ 见 §三 |
| 9 | 出口逐类可分（反向 fixture ×4 + 静态断言 ×1） | `--verify-committed` | 「✓ 注入成立 + 四类出口逐类可分」 | ✅ |
| 10 | 洞命中族唯一 | — | 本次未逐条映射到用例名（`[cep][ssp]` 71 例全绿） | ◐ |
| 11 | 多引擎状态独立 | — | 同上 | ◐ |
| 12 | 判别力 · 单元级 | — | 同上 | ◐ |
| 13 | 判别力 · 端到端级 | — | 同上 | ◐ |
| 14 | 载体满足 sink 谓词 | `grep -c 'cep_e2e_device.*absent' experimental/run-2026-11-30-ssp-l3/metrics.json` | **0 命中**（不落 `absent` 分支） | ✅ |
| 15 | 一条命令（`--run` 全链路） | `bash scripts/cep/ssp_l3_run.sh --verify-committed` | rc=0（**零写盘**变体）；⚠️ `--run` **未复跑**（会重写入库件，违反零写盘纪律） | ✅（零写盘形态） |
| 16 | 4 件套齐备 + `render_report --check` | `ls experimental/run-2026-11-30-ssp-l3/` + `python3 tools/render_report.py <dir> --check` | `metrics.json` / `simulation_config.json` / `trace.h5` / `report.html` 齐备；`--check` 输出「输入 3 件套齐备 + 13 必纳 metric + verification 声明完整」 | ✅ |
| 17 | 零回归 | `./build/bin/cpptlm_tests "[cep]"` · `"[cep][ssp]"` | **659 例 / 14353 assertions** 全绿 · `[cep][ssp]` **71 例 / 614 assertions** 全绿 | ✅ |
| 18 | 零冻结面 | `bash scripts/test/cep_freeze_check.sh` | M1 产物冻结校验通过：**105 个产物 hash 全部一致**（冻结于 2026-11-30 · commit `3715075d`） | ✅ |
| 19 | 表述纪律零禁词 | `grep -oE '协议语义已验证\|时序已建\|支持任意协议\|即插即用\|引擎开箱可用' experimental/run-2026-11-30-ssp-l3/*` | **0 命中** | ✅ |

## 三、遗留清扫

- ⚠️ **#8 的实测偏差（须后续澄清，⛔ 不在本报告内静默判定为通过）**：`configs/cep_event_maps/user/mesh_cap_ssp.events.json` 的 flow 键集只有 `request`(4) + `writeback`(2)，而 AC 原文写死「request/completion = 4 键 · snoop = 3 键 · snoop_resp = 20 键 · writeback = 2 键」。两种可能：① AC 描述的是 **repo-derived** 条目（`include/tlm/cep/ssp_event_maps.json`），本 user 件按实际载荷域裁剪；② 该 user 件缺 flow 类。⇒ **交 planner/architect 澄清**（`cep-ssp-l3-judgeability` 的 T5.0 勘察口径可判）。本报告**不据此判 fail**（change 已归档且 `--verify-committed` 绿），仅登记。
- **#6 / #7 未复跑**：属装配期错误路径实验，重放需要构造非法输入并依赖 CWD 状态 ⇒ 回溯验收不复跑，登记为**未取证**（⛔ 不写成 pass）。
- **#10 ~ #13 未逐条映射**：这些判据由 `[cep][ssp]` 用例组承担（71 例全绿），但本报告未把每条断言映射到具体 `TEST_CASE` 名 ⇒ 登记为**间接证据**。
- 无新增 `.disabled` / 无 `TODO` 残留 / 无被 skip 的用例。

## 四、已用轮次

1 / 3（`RDDF_VERIFIER_MAX_LOOPS` 口径）。本报告不触发重试。
