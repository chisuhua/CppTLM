## ADDED Requirements

### Requirement: cep-ssp-runtime-judgeability

SSP 生产 run 的产物 SHALL 携带 **run 级** `judgeability`（值域恰 `{"judged","undecidable"}`）与三个 SSP 判别子（`ssp_id` / `ssp_violations` / `ssp_judgeable`）；四键 SHALL **仅在** run 内存在 participating SSP 引擎时写。`judgeability == "undecidable"` SHALL 等价于「本 run 的 SSP 观测不全落在模型已定义空间」（洞命中 ∨ 整条 flow 未声明），且 ⛔ SHALL NOT 被读成「一致性安全已证」。

#### Scenario: 判据可机判：产物层

- **WHEN** 一条注入成立且驱动的 L3 run，分别构造无洞 / 洞命中 / flow 未声明
- **THEN** 四键齐备且 `judgeability` 与引擎计数一致
- **AND** 洞命中 ⇒ `ssp_violations > 0` ∧ `ssp_judgeable == false`
- **AND** 仅 flow 未声明 ⇒ `judgeability == "undecidable"` 而 `ssp_violations == 0`（⛔ 不得判红）
