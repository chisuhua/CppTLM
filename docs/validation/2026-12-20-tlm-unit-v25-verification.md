# TlmUnit V25 验证索引（V25-1 ~ V25-18）

**日期**: 2026-12-20 · **角色**: architect（判据裁决）· builder（取证与实施）
**性质**: **索引与口径声明**（非证据本体；⛔ 不复述判据/证据全文）
**结论**: TlmUnit 通用基础设施 6 个 change + `p5-leaf-shell-pilot` + hardening C1/C2/C3 全部实施并归档；V25-1~V25-18 全部取证通过（逐条测试载体与变异证据见下「证据真源」）。

---

## 证据真源（单一真源，⛔ 本文不复制）

| 内容 | 真源 |
|------|------|
| V25-1~V25-18 逐条映射（测试载体 + 变异证据 + 基线） | [`.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md`](../../.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md) |
| 判据定义与契约正文（§8 验证判据与能力阶梯） | [`docs/architecture/20-tlm-unit-design-container-infrastructure.md`](../architecture/20-tlm-unit-design-container-infrastructure.md) §8 |
| 不可变决策（D25-1~D25-7 · AC 映射） | [`docs/adr/ADR-X.25-tlm-unit-general-infrastructure.md`](../adr/ADR-X.25-tlm-unit-general-infrastructure.md)（Accepted，2026-12-22 SU） |
| 各 change 验收报告 | `.rddf/reviews/cpptlm-tlm-unit-<change>-verify.md`（v25-mapping 表内引用） |

## 结论口径

- 本文件只做**索引**：判据/证据/变异细节**一律以「证据真源」为准**，本文不复制、不重述；若与真源冲突以真源为准。
- 执行入口：`./build/bin/cpptlm_tests "[tlm_unit]" -r compact`（含 `[x25-typical]` / `[x25-reset]` / `[port-helper]` / `[consistency]`）与横向门禁（`[pcie]` / `[cep]` / `[dgpu_soc_timing]` / `[simmodule],[chstream],[phase6]`）；计数以实跑为准，不在本文固化。
- 未闭合项与残余限制（如 Phase 5 前置独立关联 token、I12 backlog）随真源各条登记，本文不复述。
