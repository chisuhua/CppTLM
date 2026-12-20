## Tasks

- [x] ### Task 1: 核心实现与契约落地（AC-1~AC-5 / AC-7）
  - `examples/tlm_unit_modules/tlm_unit_typical_modules.hh`：PassThrough/Transform（L0）、Splitter/Merger（L1）、Crossbar（L2）、SpontaneousCounter（L2）、WriteThenRead + Memory 等参考实现（header-only，不注册生产注册表）
- [x] ### Task 2: 正负例测试与回归验证（AC-1~AC-6）
  - `test/test_tlm_unit_typical_modules.cc` `[x25-typical]`：L0 透传/变换、L1 分流/汇合 + 冲突、L2 仲裁/交叉开关乱序、L2 自发事务、L3 层次化多 bank
  - 逐字段断言（PassThrough/Transform/MemoryUnit 正反程）+ 路由判别（Splitter/Merger/Crossbar 目的端口与 handle 回程）+ 有界 tick watchdog；`--list-types` 快照 65 不变；CMake 显式源（`examples/tlm_unit_modules/` 编进测试目标）
  - 代码级变异注入 M1~M6（变换偏移/直通篡改/存储键偏移/分流反转/汇合来源反转/交叉开关反转）均实测必红并还原，证据见 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` §2
- [x] ### Task 3: 证据与映射（AC-6）
  - V25-1/11~15 逐条映射与变异证据落 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md`
  - 验证：`[tlm_unit]` 全绿；`openspec validate cpptlm-tlm-unit-typical-modules --strict` 通过
