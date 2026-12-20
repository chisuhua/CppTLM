## Tasks

- [x] ### Task 1: 端到端协同示例（AC-1 / AC-2 / AC-3）
  - `test/test_tlm_unit_typical_modules.cc`：最小读写链（发生→透传→内存接收）、多入口并发读写拓扑（乱序/自发并存）、层次化多 bank 端到端（蓝图 + 同类 inline + 递归别名 + 独立 reset）
- [x] ### Task 2: 横向门禁与冻结面取证（AC-4 / AC-5）
  - 横向门禁：`[pcie]`（453 cases）· `[cep]`（666 cases）· `[dgpu_soc_timing]`（37 cases）· `[simmodule],[chstream],[phase6]`（102 cases）· `[tlm_unit]` 全量
  - 冻结面：4 冻结头 / 23 ABI / `include/core/tlm_unit_codec.hh` 零 diff；`--list-types --json` count=65；旧 `TlmUnitPacketShell` 示例配置可加载运行
  - Debug+ASan（过滤 `~[vram_ctrl]`）：`All tests passed (888895 assertions in 2836 test cases)`；ASan 错误 0 / `port_manager.hh` 帧 0；LSan 261066 B 属既有基线（见 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md` §4）
- [x] ### Task 3: 契约与状态同步（AC-5）
  - delta：`openspec/changes/cpptlm-tlm-unit-e2e-scenarios/specs/tlm-unit-packet-plane/spec.md`；V25-1~V25-18 映射见 `.rddf/reviews/cpptlm-tlm-unit-general-infrastructure-v25-mapping.md`
  - 验证：`openspec validate cpptlm-tlm-unit-e2e-scenarios --strict` 通过
