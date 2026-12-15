# `.rddf/handoffs/` 索引

> 跨会话交接目录。**只放「下一会话起手用」的上下文**（不是 ADR、不是验收报告）。
> ⚠️ 本目录**不在**任何角色的显式写集内（planner / architect / builder 均不含）⇒ 写它需 `general`（写集 `**`）或由 user 指示。

| 文件 | 主题 | 状态 | Entry point |
|---|---|---|---|
| [`2026-12-15-d7-unfreeze-pcie-endpoint-ip.md`](./2026-12-15-d7-unfreeze-pcie-endpoint-ip.md) | d7 解冻 `pcie_endpoint_ip.hh` 立项/实施（2026-12-15 · 基线 `101e6fe0`） | **CURRENT** | **yes** |
| [`2026-12-14-module-group-and-gates.md`](./2026-12-14-module-group-and-gates.md) | module-group F-14 / 闸漂移清理 / S1 机制（2026-12-14 收口 · 2026-12-15 metis 修订） | SUPERSEDED by 2026-12-15 d7 handoff | no |
| [`2026-12-14-module-group-and-gates-appendix.md`](./2026-12-14-module-group-and-gates-appendix.md) | 上者的**细节参考**（必读文件 / 已接受残留 P2 / 范围外 P3 / 环境坑 / 流程注记） | 随主文件 | 否（主文件的附录） |
| [`cpptlm-tlm-unit-b7-ambiguity-implementation.md`](./cpptlm-tlm-unit-b7-ambiguity-implementation.md) | B-7 候选集语义实施（2026-12-12 · 基线 `74f4594e`） | 历史（change 已归档） | no |
| [`2026-12-09-tlm-unit-next-json-assembly-and-timing.md`](./2026-12-09-tlm-unit-next-json-assembly-and-timing.md) | TlmUnit 下一程：载体登记 → json-assembly → 时间层 | 历史 | no |
| [`2026-12-05-tlm-unit-core-consolidation-M1-M3.md`](./2026-12-05-tlm-unit-core-consolidation-M1-M3.md) | TlmUnit core 整合 M1–M3 | 历史 | no |
| [`2026-12-03-tlm-unit-phase1-code-review.md`](./2026-12-03-tlm-unit-phase1-code-review.md) | TlmUnit Phase 1 代码评审清理 | 历史 | no |

**约定**（后续新交接请照办）：
1. 新交接落盘时，在文件头写 `状态: CURRENT` + `Supersedes` + `Entry point: yes`；把**被它取代**的旧文件的头部改标 `状态: SUPERSEDED by <新文件>`。
2. 本表加一行（新文件置顶）。
3. 文件名用 `YYYY-MM-DD-<topic>.md`。
