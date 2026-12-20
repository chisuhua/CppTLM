# Design: cpptlm-tlm-unit-assembly-surface-purpose-fix

## 1. 边界

- 仅改 `openspec/specs/tlm-unit-assembly-surface/spec.md` 两处：`## Purpose` 段（占位 → 实质）与 `tlm-unit-cross-layer-name-uniqueness` 正文行尾的 SU 日期锚点。
- 其余 `## Requirements` 内容逐字节不改；`skip_specs: true`（主 spec 直改，无 delta —— `openspec` 归档器对 delta 的 `## Purpose` 忽略，见 `cpptlm-spec-purpose-batch1` 先例）。

## 2. Purpose canonical 文本（W1）

单物理行，93 字符：

```
本能力定义在用户自写拓扑中装配 TlmUnit 容器时的对外契约：声明与装配的时机和顺序、层间连接与父子链接的形态约束、同名实例在组连接中的处理，以及蓝图和实例级多端口复用的可观测语义。
```

判据核对（沿用 `scripts/test/cep_spec_purpose_batch1_check.py` 的 C-1~C-6 规则）：

| 判据 | 实测 |
|---|---|
| C-1 非占位 | 无 `TBD`/`TODO` |
| C-2 长度 / 单行 | 93 字符（50~160）· 单物理行 |
| C-3 不复述 Requirement | CJK-LCS = 4（< 12）· 英文词序列 LCS = 1（< 5） |
| C-4 无过程叙述 | 0 命中（无 change 引用、无日期、无 `per`/`proposal`） |
| C-5 无技术字面量 | 0 命中 |
| C-6 标识符可追 | 唯一英文标识符 `TlmUnit` 在 requirement 标题中可追 |

## 3. SU 日期锚点（W2）

在 `:181` 行尾（`…跨 factory / 跨装配的 group: 解析正确。` 之后）追加：

```
（口径见 `ADR-X.22` 2026-12-13 SU）
```

- 满足 ① handoff §4 的 G1：`spec 可 grep 到 2026-12-13 与 ADR-X.22`。
- 行字符数：452 → 约 483（保持 < 500，不引入「Requirement text is very long」issue）。

## 4. 常驻 grep 闸（W3）

`scripts/test/spec_su_anchor_check.sh`（判据来自 ① handoff §4，落点为 ① §4 建议）：

| # | 判据 | 通过条件 |
|---|---|---|
| G1 | `2026-12-13` 与 `ADR-X.22` 均出现在 spec | 两者计数均 ≥ 1 |
| G2 | 旧死指针 `ADR-X.23.*F-14` | 0 命中 |
| G3 | 旧全称句 `同一装配内跨层同名实例 SHALL 为硬错误` | 0 命中 |

- 文件缺失 ⇒ exit 2（取证不可用，不得当 pass）；任一判据红 ⇒ exit 1；全绿 ⇒ exit 0。
- 在 `test/CMakeLists.txt` 注册 `add_test(NAME spec_su_anchor_check ...)`，`WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}`。
