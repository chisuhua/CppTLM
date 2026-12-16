# Design: cpptlm-tlm-unit-d7-unfreeze-pcie-endpoint-ip

## 1. 为何解冻

`ADR-X.20` D7 的冻结面原本把 5 条路径锁为零 diff；其中 `include/tlm/pcie/pcie_endpoint_ip.hh`
不在 `ADR-DGPU-08` §2.4 的 4 头冻结契约内（契约真源 = `openspec/specs/cep-core-contracts/spec.md:165`），
却被测试向量与 A-13 `must_not_change` 机器锁住 ⇒ `ADR-X.20` V-10 子项 B 永远 PENDING。

同时实测 5 条 bogus 路径（`test/test_cep_module_factory_seam.cc` 3 条、
`test/test_cep_engine_and_numbering_contract.cc` 2 条；另有
`test/test_tlm_unit_poc_verification.cc` 3 条同型 bogus 路径）磁盘不存在 ⇒
`file_modified()` 恒 false ⇒ 假绿。解冻前必须先把守卫路径修到真实位置并加带牙断言。

## 2. 既往 IC5 结论复核

- 既往以「IC5 冻结面零 diff」为证据的结论中，涉及 seam 3 条 bogus 路径 / IC5 2 条 bogus 路径的
  部分**判别力为零**（对不存在路径 `git diff --name-only` 恒空）。
- 本次修正后，真实 3 个 PCIe 冻结头 + `cpptlm_emulator.h`（独立 case）均有
  「存在 + `git ls-files` 跟踪 + baseline != HEAD + diff 为空」四重取证。
- `test/test_tlm_unit_poc_verification.cc` 的 P-0.4 冻结路径清单同样修正为真实路径
  （`tlm/gpu/` / `bundles/`），补齐存在/跟踪/基线不等 HEAD 断言；同日覆盖补全
  （P2 V-4/V-5/V-8/V-19）为 `TransactionTracker` 新增拆分/聚合/收尾 API ⇒
  `include/framework/transaction_tracker.hh` 移出冻结集 ⇒ 路径集由 **8 → 7 项**
  （4 个冻结头 + `TxnBlock` + Bundle 族头 + 唯一身份 extension 头；替代判据 = V-4/V-5/V-8/V-19 用例），
  spec delta 见 `specs/tlm-unit-poc-verification/spec.md`。

## 3. 替代判据（放开后不净减防护）

`pcie_endpoint_ip.hh` 放开后，以下可执行判据接替零 diff 守卫：

1. **声明面快照**（`test/test_tlm_unit_kernel.cc` `D7-AC4④`）：从 `class PcieEndpointIP` 的
   public 区提取成员函数声明语句（含 `override` 标记）的归一化列表，与钉死基线
   `git show <base>:include/tlm/pcie/pcie_endpoint_ip.hh` 逐条相等；纯注释/私有辅助函数改动不触发；
   附负控（改 `void tick() override;` 签名 ⇒ 列表不等）。
2. **Bundle 字段宽度清单快照**（`D7-AC4①`）：按声明提取 `PcieTlpBundle` / `MsiXDeliveryBundle`
   的 `ch_uint<N> field` 宽度清单（非整文件 hash），附负控（改 `trans_id` 宽度 ⇒ 必红）。
3. **TLP 字节流 golden 载体**：`test/fixtures/pcie_tlp_golden/{4kb_mwr_32bit,64b_mrd_32bit,64b_cpld}.hex`
   存在且非空，由既有 `[pcie][tlp-codec]` 用例消费（golden hex 比对）。
4. **23 ABI 零 diff**：`[cep][module-factory-seam] 23 ABI 零 diff` 独立 case 守 `cpptlm_emulator.h`。
5. **`[pcie]` / `[e2e]` 全量回归**：见 tasks.md T5 验证结果。

## 4. A-13 移除与守卫不对称登记

- A-13 `must_not_change` 移除 `include/tlm/pcie/pcie_endpoint_ip.hh`；同日覆盖补全（P4 R3 / F-14）
  又解冻 `include/core/event_queue.hh`（`EventQueue::run` delete Event 修 TickEvent 泄漏，
  替代判据 = `V6-R3` 用例），故当前保留 **4 个冻结头**（而非原 AC-3 的 5 条）；
  `must_change` **3 条**正控保留。
- seam frozen 向量改为 3 个真实 PCIe 冻结头；IC5 manifest 改为 3 个 PCIe 头
  （`pcie_endpoint_ip.hh` 项删除）；`cpptlm_emulator.h` 仍由独立 case 守。
- **不对称登记**：修好后守卫比契约更严 —— `ADR-DGPU-08 §2.4` 允许对冻结头追加
  `[[deprecated]]`，而当前守卫断言零 diff ⇒ 未来合法改动会假红；此处登记为已知治理代价，
  未来需先给 `ADR-DGPU-08` 追加 SU 收窄/放宽守卫。

## 5. 失效注释同步

- `include/core/sim_module.hh`：移除「`pcie_endpoint_ip.hh` 属 IC5 4 冻结头」的假理由，
  保留「`simulate_instantiate` 签名不改（解冻不等于授权改签名；签名变更另案）」的真实约束。
- `test/test_nested_failure_propagation.cc`：同上。
- `src/tlm/pcie/pcie_endpoint_ip.cc`：`on_config_loaded()` / `ensure_composite_instantiated()`
  注释中的「frozen headers / CEP 冻结面」理由同步为「签名保持 void（解冻 ≠ 改签名；变更另案）」。
- `docs/implementation/module-param-baseline.md` B-22 的「属 INV-CEP-07-IC5 frozen headers」复述
  同步更正为冻结路径集 4 头（不含 `pcie_endpoint_ip.hh`）的契约事实。

## 6. 回滚

测试 + 注释 + 可选替代判据载体均为可独立 revert；revert 后恢复假绿与
`pcie_endpoint_ip.hh` 冻结。不改 `simulate_instantiate` 签名，不改 ADR 正文。
