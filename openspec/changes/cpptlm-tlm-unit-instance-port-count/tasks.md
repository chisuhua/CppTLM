# Tasks: cpptlm-tlm-unit-instance-port-count

- [x] **T1（AC-1 基类/适配器 API）**：`ChStreamModuleBase` 增 `active_port_count()`/`set_active_port_count`；`StreamAdapterBase` 增 active 钩子；`MultiPortStreamAdapter`/`BidirectionalPortAdapter` 增 active 计数与循环/守卫。
- [x] **T2（AC-1 ModuleFactory + 首期类型）**：Step 2 不支持类型前置 fail-hard；Step 7 读取/校验 `params.port_count`、只建前 K 组端口、命名按 MAX_N；`CrossbarTLM`/`CoherentXBarTLM`/`ArbiterTLM`/`RouterTLM` 循环改 `active_port_count()`；`CrossbarTLM` 移除 `port_count` 拒绝；`RouterTLM` 消费声明。
- [x] **T3（AC-2/AC-3 测试）**：新增 `test/test_instance_port_count.cc`（`[port_count]`）+ ctest `instance_port_count`；覆盖收缩/缺省/K=1/越界/非法/不支持类型/未激活连接/运行期 fail-loud/WARN。
- [x] **T4（AC-3 回归）**：构建；`[port_count]` · `[chstream]` · `[crossbar]` · `[router]` · `[cep]` · `[tlm_unit]` 全绿；`openspec validate --strict` valid；docs/agents 闸通过。
- [ ] **T5（AC-4 契约/交接）**：delta 已含 `tlm-unit-instance-port-count`；实施后交接 architect 回填 doc16 V16-7；验收报告落 `.rddf/reviews/cpptlm-tlm-unit-instance-port-count-verify.md`。
