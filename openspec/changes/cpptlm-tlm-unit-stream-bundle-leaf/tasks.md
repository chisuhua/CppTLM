## Tasks

- [ ] ### Task 1: TLM MemMapped Bundle 层 + canonical 常量（AC-2）
- [ ] ### Task 2: 构建骨架（叶子库 + 独立测试可执行文件 + add_test）（AC-9a 骨架）
- [ ] ### Task 3: L1 `StreamBundleLeafBase`——adapter 守卫 + 复位编排（AC-2 / AC-3）
- [ ] ### Task 4: L2 `MemMappedSlaveLeafBase`——5 槽 + `kStreamSpecs` + 类型化访问器 + `LastBeat`（AC-3）
- [ ] ### Task 5: `MemMappedBackend` 接口 + 工厂声明（AC-3 / AC-4）
- [ ] ### Task 6: L3 `MemMappedRamLeaf` + 工厂实现（构造期默认 behavioral）（AC-4 / AC-7）
- [ ] ### Task 7: 夹具骨架 + Behavioral 状态方程（ready 方程 / 读优先 / 单 outstanding / 互斥）（AC-5 / AC-6a）
- [ ] ### Task 8: Behavioral 合法读路径（拍号 + 窗口/对齐/字段 + golden）（AC-6b）
- [ ] ### Task 9: Behavioral 非法读 + 位宽截断（AC-6c / AC-6e）
- [ ] ### Task 10: Behavioral 合法写路径（`wstrb` 逐字节 + `last=1` 提交 + golden）（AC-6b / AC-6d）
- [ ] ### Task 11: Behavioral 非法写 / bad last / 排空（AC-6d）
- [ ] ### Task 12: `params.backend` 契约（9 步顺序 + 保留键 + 未知键 + 幂等 + 切 kind）（AC-4）
- [ ] ### Task 13: 夹具完备化——单写者越权断言 + 背压稳定性 + 未 attach 抛（AC-5）
- [ ] ### Task 14: `CppHdlBackend` 桥接（PIMPL + 6 相位 + 1+1 复位 + `ctx_swap`）（AC-7）
- [ ] ### Task 15: 双 backend 逐拍差分 + 黑盒 RAM 等价 + 覆盖计数 + 对拍器负控（AC-8）
- [ ] ### Task 16: JSON 装配 + `--list-types` + 文档登记 + 全闸（AC-9a / AC-9b）
