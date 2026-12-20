# Tasks: cpptlm-tlm-unit-assembly-surface-purpose-fix

- [x] 1.1 改写 `openspec/specs/tlm-unit-assembly-surface/spec.md` 的 `## Purpose` 为实质 Purpose
- [x] 1.2 在 `tlm-unit-cross-layer-name-uniqueness` 正文行尾追加 SU 日期锚点（保持 < 500 字符）
- [x] 2.1 新增 `scripts/test/spec_su_anchor_check.sh`（G1~G3）
- [x] 2.2 在 `test/CMakeLists.txt` 注册 `spec_su_anchor_check` ctest
- [x] 3.1 复测：spec strict valid / 全仓 failed 数 58→57 / 闸脚本 exit 0
- [x] 4.1 收口 `.rddf/`：③ AC-5 勾闭 + 状态；① handoff §6 #1 追加更正块；suggestions 两行同步
- [x] 5.1 归档本 change（`openspec archive`）
