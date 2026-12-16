## ADDED Requirements

### Requirement: tlm-unit-blueprint-contract

可复用子拓扑蓝图 JSON SHALL 满足统一契约： MUST 含**非空数组** `modules`（缺失 / 非数组 / 空数组 ⇒ 装配期 fail-loud）；SHALL NOT 含 `outputs` 或 `inputs`（端口暴露归宿主，⛔ 端口两个真源）。所有蓝图加载入口（`ComputeCluster::cu_template` · `CepMeshInterconnect::params.template` · `ApuSoC::cpu_topology`/`gpu_topology`）SHALL 在加载后、装配前执行同一契约校验，违例 SHALL 抛异常且错误消息**包含蓝图路径**。合法蓝图（非空 `modules` 且无 `outputs`/`inputs`）的既有装配行为 SHALL 保持不变。仓内现有蓝图 SHALL 由 ctest 契约闸机检（非空 `modules` / 无 `outputs` / 无 `inputs` / 模块 `type` ∈ 运行时注册表）。

#### Scenario: BLUEPRINT-01 —— 缺或空 `modules` 即装配失败

- **WHEN** 任一蓝图加载入口读取一份缺少 `modules`、`modules` 非数组或 `modules` 为空数组的蓝图
- **THEN** 装配 SHALL fail-loud（抛异常 / 装配失败），且错误消息 SHALL 包含该蓝图路径

#### Scenario: BLUEPRINT-02 —— 含 `outputs`/`inputs` 即装配失败

- **WHEN** 任一蓝图加载入口读取一份含 `outputs` 或 `inputs` 键的蓝图
- **THEN** 装配 SHALL fail-loud，且错误消息 SHALL 包含该蓝图路径（⛔ 不得静默忽略或当作宿主端口合并）

#### Scenario: BLUEPRINT-03 —— 合法蓝图正控与现存蓝图闸

- **WHEN** 加载一份含非空 `modules` 且无 `outputs`/`inputs` 的合法蓝图，或运行蓝图契约 ctest 闸扫描现有蓝图
- **THEN** 合法蓝图 SHALL 正常装配；现有蓝图 SHALL 全部通过契约闸（含模块 `type` 存在于 `cpptlm_sim --list-types --json` 的运行时注册表）
- **AND** 契约闸含反向自测：构造违例临时蓝图 ⇒ 闸退出非 0
