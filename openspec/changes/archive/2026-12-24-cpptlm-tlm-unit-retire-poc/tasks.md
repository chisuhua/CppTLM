# Tasks: cpptlm-tlm-unit-retire-poc

## 1. 判据迁移（标准 TlmUnit 测试面）

- [x] 1.1 `test/test_tlm_unit_kernel.cc` 新增 `ShellOutstanding` 分槽/回声选腿/20 例组合/REASSEMBLE 透传/非法 completion/abort 释放槽用例
- [x] 1.2 `test/test_tlm_unit_kernel.cc` 新增 ChStream 跳后 extension 不存活 + Bundle 序列化往返 + 空转 send false 用例
- [x] 1.3 `test/test_tlm_unit_kernel.cc` 新增 ADR-X.18 Accepted 状态门 + 身份三头钉基线零 diff 守卫用例
- [x] 1.4 `test/test_tlm_unit_typical_modules.cc` 新增 3 单元 8 字段身份不变 + 端到端读写 + 单链路每笔单分配用例

## 2. PoC 删除

- [x] 2.1 删除 `include/poc/`（7 头）、`src/poc/`（CMake + cc）
- [x] 2.2 删除 `test/test_tlm_unit_poc_topology.cc`、`test/test_tlm_unit_poc_verification.cc`
- [x] 2.3 `src/CMakeLists.txt` 去 `add_subdirectory(poc)`；`test/CMakeLists.txt` 去 `cpptlm_poc` 链接 + PoC ctest 块；`tlm_unit_migration_ledger_check` labels 改 `family:foundation`

## 3. 契约

- [x] 3.1 change delta：`tlm-unit-poc-verification` 8 Requirement 全 REMOVED（`.openspec.yaml::retire_capabilities: true`）
- [x] 3.2 change delta：`tlm-unit-port-consolidation` MODIFIED（去 `include/poc/`）；main spec Purpose 最小去 PoC 化
- [x] 3.3 `openspec validate cpptlm-tlm-unit-retire-poc --strict` 通过

## 4. 文档 / 脚本同步

- [x] 4.1 `AGENTS.md` WHERE TO LOOK 更新；`include/core/AGENTS.md` core↔poc 节更新
- [x] 4.2 `docs/ONBOARDING.md` §2.9 契约 spec 列表去已退役 spec；`docs/architecture/{README,15,16,17}` 状态行标注 PoC 退役
- [x] 4.3 `scripts/test/tlm_unit_migration_ledger_check.sh` 注释同步

## 5. 构建 / 验证 / 归档

- [x] 5.1 CMake 重新配置 + 构建 `cpptlm_tests`；`--list-types` count=65
- [x] 5.2 实跑 `[tlm_unit]` / `[tlm_unit][codec]` / `[tlm_unit][guard]` / `[tlm_unit][typical-modules]` / `[tlm_unit][leaf-shell]` 全绿；`ctest -R "tlm_unit_poc|poc_ledger"` 无命中
- [x] 5.3 docs 闸：`docs_sync_check.sh --strict`、`agents_md_lint.py --all --strict`、format check（改动文件）
- [x] 5.4 遗留清扫 + `openspec archive cpptlm-tlm-unit-retire-poc`（确认 main spec 退役 + port-consolidation 合并）
