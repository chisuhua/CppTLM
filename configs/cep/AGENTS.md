# configs/cep/ — SSP 声明面（**目录形态**）

**状态**: v1（2026-11-28 建档）· **域**: Coherence Exploration Platform 的 **SSP 声明面**

## 职责

存放**协议声明（SSP）**的数据件。声明面**按目录**组织（`cep.ssps` 指向目录 ⇒ 扫 `std/` + `user/` 并**合并**）：

| 子目录 | 语义 | 冻结面 |
|---|---|---|
| `std/` | **内置**声明（本仓维护 · 需授权才能改） | ⭐ **逐件**入 M1 冻结清单（glob `configs/cep/std/*.json`）|
| `user/` | **用户自写**声明（免授权）| ⛔ **不在**任何冻结 glob |

## 文件索引

| 文件 | 职责 |
|---|---|
| `std/mesif_ssp.json` | MESIF 稳定态协议声明（`mesif_state_spec.hh` 的 `kTable` 的一次性手工转写 · 由 `V-24-2` 逐格对账守护）|
| `std/tilelink_cap_ssp.json` | TileLink 掩码格形态的 SSP 声明 |
| `user/.gitkeep` | 占位（git 不保存空目录 ⇒ `user/` 必须有非 `.json` 辅助文件）|

## 本目录铁律

1. **每件 = 完整声明文档**：`{schema:"cep-ssp-declaration/v1", ssps:[...]}` ⇒ 一个 schema（`include/tlm_legacy/cep/ssp.schema.json`）**覆盖一族**声明件（⛔ **不要求**「一数据件 ↔ 一同名 schema」）。
2. **`std/` 与 `user/` 是唯一合法的子目录** ⇒ 其它子目录 / 根级 `.json` ⇒ **红**（`SSPCFG-02`）。
3. **`std/` 必须非空**（`SSPCFG-01`）⇒ 空 glob 会**静默冻结 0 件** ⇒ 冻结闸另有「该 glob 匹配数 > 0」断言。
4. **`source: user_defined` 按「条目」判**：`std/` 条目**禁带**、`user/` 条目**必带**（与 `[IAG-10]` 同源）。
5. **同名按 `id` 判**（⛔ 不按文件名）⇒ 跨文件 `id` 重复 ⇒ **红**（`SSPCFG-09`）。
6. **用户写坏的文件只红本能力的闸** ⇒ `configs/cep/user/` 已排除出 `scripts/test/config_type_registration_check.sh` 的扫描域（⛔ 不红全仓 CI）。

## 常见坑

- **别把 `std/` 的文件挪进 `user/`** —— 那是「免授权」区 ⇒ 绕过冻结。
- **别在 `std/` 里放子目录** —— 不递归 ⇒ 但**判红**（`SSPCFG-11`），⛔ 不静默忽略。
- **写完声明面要重生成 SYN-2 的示例拓扑**（`configs/cep_ssp_soc_minimal.json`）⇒ 其 `provenance` 记着 `ssp_file` 路径。

**关联**: `include/tlm_legacy/cep/ssp_config_surface.hh`（定位面 · 10 条规则 + 红因码 `SSPCFG-01..12`）· `include/tlm_legacy/cep/ssp_loader.hh`（语义面 · `E1`~`E16`）· `scripts/test/cep_ssp_layout_check.sh`（布局闸）· `scripts/test/cep_freeze_check.sh`（冻结面）· `openspec/specs/cep-ssp-declaration/spec.md`
