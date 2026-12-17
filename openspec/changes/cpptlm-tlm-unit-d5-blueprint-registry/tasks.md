# Tasks: cpptlm-tlm-unit-d5-blueprint-registry

- [ ] **T1（AC-1 注册表 API + 解析 helper）**：`ModuleFactory::registerBlueprint/getBlueprint/unregisterBlueprint`（静态 map、短名键、幂等、异 path 先检后插 fail-loud、空串 `invalid_argument`、未知/FQ 不归一）；`blueprint_contract.hh` 增 `resolve_blueprint_path`（分段注释、`optional("")` 归一）；全象限/冲突/清理单测。
- [ ] **T2（AC-2 `CepMeshInterconnect` 解析接入）**：显式标志/生效路径成员；`set_config` 每次重置 + `load_param_opt`；`simulate_instantiate` 单次读 registry + helper 解析后 `load_blueprint`；`template_path()` 返回生效路径；根 `instantiateAll` 全路径（省略 params / `params:{}` / 非空 / 空 / unregister 恢复）+ 多次 `set_config` + 非法 template + 默认路径不存在失败恢复 + `ApuSoC` 注册不消费。
- [ ] **T3（AC-3/AC-4 真实容器隔离 + 端口正控）**：`CepMeshInterconnect` 两实例均不写 template（一次类型默认）→ 独立 factory/对象/双向状态互不影响；`ComputeCluster cu_count=2` 内部对象隔离；external label 互异 + 同名硬错误；A/B 独立对端计数正控；显式层级连接；`PacketPool` 回测试前基线；夹具 RAII 清理。
- [ ] **T4（AC-5/AC-6 零回归、卫生与全量验证 + AC-7 契约交接）**：既有容器行为逐条回归（含 R2 不接入、临时注册 `ComputeCluster` 不递归、生产零 `registerBlueprint`、`--list-types` 差集为空、`getRegisteredTypes()` 无残留、单跑/乱序一致）；`./test.sh --mode off` + 重点标签 + `openspec validate --strict` + docs/agents 闸；验收报告交 verifier，实施后交接 architect 回填 doc16 V16-6。
