# src/poc/CMakeLists.txt —— PoC 独立 target（doc17 裁决 1 的**三条硬约束**）
#
# 约束 1：PoC 源**绝不进** `CORE_SOURCES` ⇒ 独立 target ⇒ `cpptlm_core` /
#          `cpptlm_emulator` **零** PoC 符号（V17-1 / V17-18）
# 约束 2：PoC 头**不进任何生产 include 路径** ⇒ 本 target 自带 include 目录
# 约束 3：⛔ **绝不在** `cpptlm_core` / `cpptlm_emulator` 上加
#          `target_link_libraries(... cpptlm_poc)`（单向依赖）
#
# ⚠️ 源文件**显式列举**（⛔ 禁 GLOB —— 仓内 `CMakeLists.txt` 纪律）

add_library(cpptlm_poc STATIC poc_topology.cc)

# 复用生产头（PUBLIC ⇒ 消费方（cpptlm_tests）也能 include "poc/xxx.hh"）
target_include_directories(cpptlm_poc PUBLIC ${CMAKE_SOURCE_DIR}/include)

# 单向：PoC **使用** cpptlm_core；cpptlm_core **不使用** PoC
target_link_libraries(cpptlm_poc PUBLIC cpptlm_core)
