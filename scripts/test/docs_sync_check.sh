#!/bin/bash
# CppTLM 文档同步检查脚本
# 用途：扫描核心文档 (AGENTS.md, ONBOARDING.md, roadmap.md, scripts/README.md)
#       中提及的文件/目录路径，验证它们在仓库中真实存在。
#
# 用法：
#   ./scripts/test/docs_sync_check.sh            # 检查并打印报告
#   ./scripts/test/docs_sync_check.sh --strict   # 发现问题返回非零退出码
#
# 作为 pre-commit hook 运行（.pre-commit-config.yaml）时使用 --strict 模式。

set -e

# 颜色输出
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m'

STRICT=false
if [ "$1" == "--strict" ]; then
    STRICT=true
fi

# 项目根目录（脚本所在位置的祖父目录）
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
cd "$PROJECT_ROOT"

echo -e "${BLUE}╔════════════════════════════════════════╗${NC}"
echo -e "${BLUE}║   CppTLM 文档同步检查 v1.0            ║${NC}"
echo -e "${BLUE}╚════════════════════════════════════════╝${NC}"
echo ""

# 核心文档列表
DOCS=(
    "AGENTS.md"
    "docs/ONBOARDING.md"
    "roadmap.md"
    "scripts/README.md"
)

# 路径提取模式：
#   - 形如 `path/to/file.hh` 的反引号引用（Markdown）
#   - 形如 `include/xxx.hh`、`scripts/yyy.sh` 的相对路径
#   - 排除：
#     * 纯 URL（含 :// 或 www.）
#     * Markdown 锚点（#xxx）
#     * 以 .md 结尾的链接（其他文档）
#     * 单字符路径（占位符如 "/"）
#     * 含通配符的路径（*.py 等）
#     * 已知文档内提及的"虚拟"路径（src/noc/ 等已通过注释说明）
PATH_REGEX='`(([a-zA-Z0-9_./-]+/)?[a-zA-Z0-9_.-]+\.(hh|cc|hpp|cpp|h|sh|py|json|yaml|yml|toml))`'

# .md 引用用独立正则（2026-11-05 新增）：
#   - 只匹配**仓库根起算**的 .md 路径（docs/ openspec/ examples/ include/ src/
#     configs/ scripts/ test/ cpptlm/ cpptlm_config/ external/ build/）
#   - 章节内相对引用（如 `dgpu-soc/architecture.md`）不在检查范围 —— 它们的基目录
#     由章节上下文决定，无法机器判定
#   - 字符类用否定式 `[^`\s]+`，以支持中文文件名（如 docs/architecture/多层次混合仿真.md）
MD_PATH_REGEX='`((docs|openspec|examples|include|src|configs|scripts|test|cpptlm|cpptlm_config|external|build|build-on)/[^`[:space:]]+\.md)`'

# 虚拟/设计示意路径（不应被检查）
# 包括：设计示意 + 已删除/已归档文件（在文档中说明删除原因时引用）+ 规划中文件
VIRTUAL_PATHS=(
    "src/noc/"        # 设计示意，实际在 src/tlm/ 或 src/rtl/
    "src/noc/routing"
    "src/noc/*.cc"
    "src/noc/*.hh"
    "include/noc/"
    "cpptlm/visualization/editor/node_modules"  # gitignored
    # v2.1 已删除（CHANGELOG.md 2026-06-08），文档中说明删除原因时引用
    "cpu_main.cpp"
    "traffic_main.cpp"
    "sc_main.cpp"
    "src/cpu_main.cpp"
    "src/traffic_main.cpp"
    "src/sc_main.cpp"
    "cpu_cluster.cc"  # samples-orphaned 中；说明 DEPRECATED 时引用
    "cpu_cluster.hh"  # v2.2 删除 (include/modules/legacy/)；docs/ONBOARDING.md §2.6 历史说明引用
    "cpu_sim.hh"      # v2.2 删除 (include/modules/legacy/cpu_sim.hh)；docs/ONBOARDING.md §2.6 历史说明引用
    # 已归档到 docs-archived/
    "ext/packet_to_payload.hh"
    "ext/payload_to_packet.hh"
    "modules_v2.hh"
    "docs/superpowers/plans/2026-06-11-phase7a-gpu-infra.md"  # 2026-06-22 归档到 docs-archived/superpowers/plans/；docs/soc_arch/modules/*.md 引用旧路径
    "docs/superpowers/specs/2026-07-03-ptxemu-modification-task.md"  # 2026-07-14 删除（被 comprehensive-plan.md §3 吸收）
    "docs/superpowers/specs/2026-06-30-f12-ptxemu-ldpreload-design.md"  # 2026-07-14 删除（设计被 comprehensive-plan.md §2.2/§3 吸收并扩展）
    "docs/superpowers/plans/f12-ptxemu-ldpreload-integration.md"  # 2026-07-14 删除（计划被 comprehensive-plan.md §4 取代）
    "include/cudart/cpptlm_bridge.h"  # PTX-EMU 端 ABI 真值源（CppTLM 通过 ExternalProject_Add 消费；物理文件在 PTX-EMU 仓库，commit 8dc000ec）
    "abi_guards.h"  # AGENTS.md 中 HSK-6 P0-1 commit fa2b3ec 短名引用, 完整路径在 include/cudart/abi_guards.h (物理存在, 但 docsync 匹配到短名误报)
    "include/tlm_legacy/gpu/memory_bridge.hh"  # HSK-8 Phase 2 Step 6+ 物理删除 (HSK-6 deprecate by 369cf71); AGENTS.md §CROSS-PROJECT 描述历史实施保留
    "src/tlm/gpu/memory_bridge.cc"  # 同上, 与 .hh 一同物理删除
    ".understand-anything/knowledge-graph.json"  # ONBOARDING.md 自动生成的工具输入, 知识图谱由 `/understand` 技能生成, 未提交到仓库
    # Phase 7.B-F (GPU APU Fused SoC) 规划中文件（roadmap.md 2026-06-11；7.A 已落地 2026-06-11）
    "compute_unit_tlm.hh"
    "tcc_tlm.hh"
    "kernel_launch_tlm.hh"
    "pcie_bridge_tlm.hh"
    "apu_demo_v1.json"
    "apu_demo_v2.json"
    "apu_demo_v3.json"
    "apu_demo_v4.json"
    "apu_full_soc.json"
    "test_apu_soc.py"
    # Phase 8.B (核心仿真) 规划中文件 — Task 16 才创建 (2026-07-03 roadmap 同步)
    "docs/soc_arch/modules/gpu-subcore.md"
    "docs/soc_arch/modules/gpu-warp-scheduler.md"
    "docs/soc_arch/modules/gpu-scoreboard.md"
    "docs/soc_arch/modules/gpu-tensor-core.md"
    "docs/soc_arch/modules/gpu-pipeline.md"
    "docs/soc_arch/modules/gpu-l2-partition.md"
    # Phase 8.C (高级特性) 规划中文件 — Task 25 才创建 (2026-07-03 roadmap 同步)
    "docs/soc_arch/modules/gpu-tcc.md"
    "docs/soc_arch/modules/gpu-tma.md"
    "docs/soc_arch/modules/gpu-dsm.md"
    "docs/soc_arch/modules/gpu-power-model.md"
    # gem5 参考路径（roadmap.md 中引用，但非本仓库文件）
    "configs/example/apu_se.py"
    "configs/example/gpufs/Disjoint_VIPER.py"
    "src/dev/amdgpu/amdgpu_device.py"
    # === ArchForge 拆仓 v2.1 (2026-09-20) ===
    # docs/soc_arch/ 整体迁移至独立仓库 /workspace/project/ArchForge/。
    # CppTLM 仅保留 docs/soc_arch/README.md 占位说明。
    # 子串匹配规则：`docs/soc_arch/<sub>/` 前缀条目覆盖全部子目录。
    # .md 引用不在 PATH_REGEX 扫描范围（line 54 已跳过），以下为文档化声明。
    "docs/soc_arch/architecture/"
    # D-AXI 实施笔记的 ArchForge 跨仓镜像（AGENTS.md §WHAT THIS IS 引用）
    "docs/architecture/19a-driver-visible-minimal-soc.md"
    # === 已删除的 specs（ONBOARDING.md 引用，2026-07 归档） ===
    "docs/superpowers/specs/2026-06-12-phase7-apu-fused-soc-design.md"
    # 2026-10-27 硬件微架构调研迁 ArchForge 仓（docs/research/{SM,TMU,CP,WDU,WDUtoSM,PCIe} + 顶层 5 份专利 + 14-sm-operand-supply-design-target.md）
    "docs/research/SM/"
    "docs/research/TMU/"
    "docs/research/CP/"
    "docs/research/WDU/"
    "docs/research/WDUtoSM/"
    "docs/research/PCIe/"
    "docs/research/US12333311B2"
    "docs/research/US20240036952A1"
    "docs/research/US20240356866A1"
    "docs/research/US8917271B2"
    "docs/research/US9921847B2"
    "docs/architecture/14-sm-operand-supply-design-target.md"
    "docs/soc_arch/adr/"
    "docs/soc_arch/modules/"
    "docs/soc_arch/specs/"
    "docs/soc_arch/roadmap/"
    # === dGPU 文档重组 v2.2 (2026-09-26) ===
    # 14-dgpu-board-ideal-arch.md 与 2027-02-09-minimal-dgpu-soc.md 迁移至 docs/designs/{dgpu-board,dgpu-soc}/architecture.md
    # 新建 docs/designs/dgpu-driver/architecture.md (Driver 视角)
    # 旧路径保留作历史兼容（AGENTS.md/roadmap.md 中可能仍有引用）
    "docs/architecture/14-dgpu-board-ideal-arch.md"  # 已迁 docs/designs/dgpu-board/architecture.md
    "docs/designs/2027-02-09-minimal-dgpu-soc.md"   # 已迁 docs/designs/dgpu-soc/architecture.md
    "examples/demo_dgpu_soc_minimal_via_abi.py"     # 预录于 AGENTS.md §KEY INVARIANTS (2027-09-17 P0.5-landing), 实际 Python demo 文件未提交 (per AGENTS.md 描述, 引用作示例)
    # 旧版特定文件条目（被上述前缀条目覆盖，保留作历史兼容）
    "docs/soc_arch/modules/gpu-kernellaunch.md"
    "docs/soc_arch/modules/cuda-core-adapter.md"
    "docs/soc_arch/modules/dgpu-board.md"
    "docs/soc_arch/modules/gpu-compute_unit.md"
    "docs/soc_arch/modules/gpu-kernel-launch.md"
    "docs/soc_arch/modules/gpu-soc.md"
    "docs/soc_arch/modules/gpu.common.md"
    "docs/soc_arch/modules/ptx-emu-submodule-mvp.md"
    # === dGPU SoC 文档真相清理 v1.3 (2026-10-10, per cpptlm-dgpu-soc-arch-truth-cleanup) ===
    # e1 v1.1 + flr-rebar v1.1 已 archived 2026-10-09, 文档历史链接保留, 实际路径不存在 (设计意图源保留)
    "openspec/changes/cpptlm-dgpu-soc-internal-noc-e1/proposal.md"
    "openspec/changes/cpptlm-dgpu-soc-internal-noc-e1/design.md"
    "openspec/changes/cpptlm-dgpu-soc-internal-noc-e1/tasks.md"
    "openspec/changes/cpptlm-pcie-host-test-flr-rebar/proposal.md"
    "openspec/changes/cpptlm-pcie-host-test-flr-rebar/design.md"
    # flr-rebar v1.1 删除的 2 个新 ABI 头文件 (per v1.1 CRITICAL C2 + 0 新增 ABI 约束 —— 现行依据 `ADR-088` §D5，跨仓 Hub 仓 · 本仓无正文，须经 Hub 核实)
    "cpptlm_emulator_flr.h"
    "cpptlm_emulator_resizable_bar.h"
    # === docs/architecture/ 重新规划 v0.4 (2026-10-19, per AGENTS.md §DOC HYGIENE 真源原则) ===
    # 01-hybrid-architecture-v2.md v2.0 已归档至 docs/archive/architecture/01-hybrid-architecture-v2-archived-2026-10.md (2026-10-19 git mv).
    # .md 引用不在 PATH_REGEX 扫描范围 (line 54), 但作为文档化声明保留 (per ADR 不可变先例).
    "docs/architecture/01-hybrid-architecture-v2.md"
    # 5 个早期方案归档 (per 06 v0.4 §10.1 + 2026-10-19 真源原则治理):
    # 05-packet-semantic-network.md / 10-tgms-specifications.md / 2026-05-12-unified-visualization-platform.md / fastapi-migration-plan.md → docs/archive/architecture/<name>-archived-2026-10.md
    # docs/designs/dgpu-soc/pnn-protocol-neutral-network.md → docs/archive/designs/dgpu-soc/pnn-protocol-neutral-network-archived-2026-10.md
    "docs/architecture/05-packet-semantic-network.md"
    "docs/architecture/10-tgms-specifications.md"
    "docs/architecture/2026-05-12-unified-visualization-platform.md"
    "docs/architecture/fastapi-migration-plan.md"
    "docs/designs/dgpu-soc/pnn-protocol-neutral-network.md"
    # 2 个 dGPU 应用文档迁出 (per docs/architecture/README.md 分工, 2026-10-19):
    # 14-pcie-tlp-wire-format.md / 多层次混合仿真.md → docs/designs/dgpu-soc/<english-name>.md
    "docs/architecture/14-pcie-tlp-wire-format.md"
    "docs/architecture/多层次混合仿真.md"
    # TlmUnit PoC 验证方案归档 (2026-12-24, change cpptlm-tlm-unit-retire-poc):
    # docs/architecture/17-tlm-unit-poc-verification.md → docs/archive/architecture/17-tlm-unit-poc-verification-archived-2026-12.md
    "docs/architecture/17-tlm-unit-poc-verification.md"
    # 11 份 📋 提案 ADR 移入归档 (2026-12-24 用户裁决):
    # docs/adr/ADR-{DGPU-01..10,X.12}-*.md → docs-archived/adr/
    "docs/adr/ADR-DGPU-01-callback-worker-replaces-detached-threads.md"
    "docs/adr/ADR-DGPU-02-lifecycle-protocol-uniform-destruction.md"
    "docs/adr/ADR-DGPU-03-data-driven-pcie-path-dispatch-registry.md"
    "docs/adr/ADR-DGPU-04-namespace-unification-ep-cache-test-isolation.md"
    "docs/adr/ADR-DGPU-05-vram-storage-ownership.md"
    "docs/adr/ADR-DGPU-06-axi-mem-bundle-boundary.md"
    "docs/adr/ADR-DGPU-07-minimal-soc-evolution-seam.md"
    "docs/adr/ADR-DGPU-08-abi-freeze-policy.md"
    "docs/adr/ADR-DGPU-09-driver-visible-minimal-soc-scope.md"
    "docs/adr/ADR-DGPU-10-backing-naming-convention.md"
    "docs/adr/ADR-X.12-python-config-generator.md"
    # === rdd-workflow 遗留状态文件删除 (2026-10-27) ===
    # .rddf/state/roadmap-state.json 是 rdd-workflow roadmap refactor (2026-08-18) 的遗留物,
    # 初始化于 2026-08-25 后再无维护 —— 内容(current_phase=phase-1 / phase-1=in_progress)
    # 与 .rddf/roadmap.md 的 Phase Skeleton 直接矛盾。实测全仓无任何脚本/代码读取它,
    # 且保留即制造第二份阶段状态真源(违 obj-cep-platform §4.7.1 载体分工)⇒ 已物理删除。
    # .rddf/roadmap.md 顶部保留该路径的删除说明句(append-only 溯源需要)。
    ".rddf/state/roadmap-state.json"
)

# CMake 添加的 include dir（无前缀写法也能找到文件）
# 见 CMakeLists.txt: include/, include/core/, external/json/
# 以及 scripts/ 的 6 子目录结构（build/, test/, pipeline/, topology/, stats/, docs/）
# 与 cpptlm/ 的子目录结构（config/, simulation/, topo/, visualization/, analysis/）
INCLUDE_PATH_PREFIXES=(
    ""
    "include/"
    "include/core/"
    "include/core/ext/"
    "include/ext/"
    "include/tlm_legacy/"
    "include/framework/"
    "include/bundles/"
    "include/rtl/"
    "include/utils/"
    "include/sc_core/"
    "include/metrics/"
    "include/modules/"
    "include/modules/legacy/"
    "src/"
    "src/core/"
    "src/tlm/"
    "src/rtl/"
    "src/utils/"
    "scripts/"
    "scripts/build/"
    "scripts/test/"
    "scripts/pipeline/"
    "scripts/topology/"
    "scripts/stats/"
    "scripts/docs/"        # 文档索引生成器(2026-11-19 新增,change cpptlm-docs-index-mechanical-generation)
    "cpptlm/"
    "cpptlm/analysis/"
    "cpptlm/config/"
    "cpptlm/simulation/"
    "cpptlm/tests/"
    "cpptlm/topo/"
    "cpptlm/visualization/"
    "cpptlm_config/"
    "cpptlm_config/tests/"
    "cpptlm_config/examples/"
    "configs/"
    "test/"
    "test/python/"
    "examples/"
    "samples/"
)

is_virtual_path() {
    local path="$1"
    for vp in "${VIRTUAL_PATHS[@]}"; do
        if [[ "$path" == *"$vp"* ]]; then
            return 0
        fi
    done
    return 1
}

# 检查路径是否存在（尝试多种前缀）
path_exists() {
    local path="$1"
    # 绝对路径直接检查
    if [ -e "$path" ]; then
        return 0
    fi
    # 尝试 CMake include path 前缀补全
    local prefix_list=("${INCLUDE_PATH_PREFIXES[@]}")
    # 路径已含已知根目录前缀时，避免嵌套重复（scripts/credit_flow.py 不应再补 scripts/topology/）
    # 但仍允许"父目录下其他子目录"的尝试：scripts/credit_flow.py → scripts/topology/credit_flow.py
    if [[ "$path" == scripts/* ]]; then
        prefix_list=("" "${path%%/*}/" "scripts/build/" "scripts/test/" "scripts/pipeline/" "scripts/topology/" "scripts/stats/" "scripts/docs/")
    elif [[ "$path" == cpptlm/* ]]; then
        prefix_list=("" "cpptlm/analysis/" "cpptlm/config/" "cpptlm/simulation/" "cpptlm/tests/" "cpptlm/topo/" "cpptlm/visualization/")
    elif [[ "$path" == cpptlm_config/* ]]; then
        prefix_list=("" "cpptlm_config/tests/" "cpptlm_config/examples/")
    fi
    for prefix in "${prefix_list[@]}"; do
        if [ -e "${prefix}${path}" ]; then
            return 0
        fi
    done
    return 1
}

MISSING_COUNT=0
TOTAL_COUNT=0
declare -a MISSING_PATHS

for doc in "${DOCS[@]}"; do
    if [ ! -f "$doc" ]; then
        echo -e "${YELLOW}⚠️  文档不存在：$doc${NC}"
        continue
    fi

    while IFS= read -r match; do
        # 去除反引号
        path="${match//\`/}"

        # 跳过虚拟路径
        if is_virtual_path "$path"; then
            continue
        fi

        # 跳过通配/占位路径（ADR-*.md / {a,b}/x.md / <name>.md / ADR-05~09-*.md）
        # —— 这些是**写法示意**，不对应单一物理文件，无法机器判定
        if [[ "$path" == *"*"* || "$path" == *"{"* || "$path" == *"}"* || "$path" == *"<"* || "$path" == *">"* || "$path" == *"~"* ]]; then
            continue
        fi

        TOTAL_COUNT=$((TOTAL_COUNT + 1))

        # 检查路径是否存在（文件或目录），尝试 CMake include path 前缀补全
        if ! path_exists "$path"; then
            MISSING_COUNT=$((MISSING_COUNT + 1))
            MISSING_PATHS+=("$doc: \`$path\`")
        fi
    done < <({ grep -oP "$PATH_REGEX" "$doc" 2>/dev/null || true; grep -oP "$MD_PATH_REGEX" "$doc" 2>/dev/null || true; })
done

echo -e "${BLUE}扫描完成：${NC}"
echo -e "  文档数：${#DOCS[@]}"
echo -e "  路径引用总数：$TOTAL_COUNT"
echo -e "  缺失路径数：$MISSING_COUNT"
echo ""

if [ $MISSING_COUNT -gt 0 ]; then
    echo -e "${RED}❌ 发现缺失路径：${NC}"
    for entry in "${MISSING_PATHS[@]}"; do
        echo -e "  ${RED}•${NC} $entry"
    done
    echo ""
    echo -e "${YELLOW}修复建议：${NC}"
    echo "  1. 更新文档中的过时路径引用"
    echo "  2. 如路径属设计示意，添加 VIRTUAL_PATHS 数组"
    echo "  3. 如需忽略某些文档，编辑 DOCS 数组"
    echo ""

    if [ "$STRICT" == "true" ]; then
        exit 1
    fi
else
    echo -e "${GREEN}✅ 所有路径引用都有效${NC}"
fi

# 同时检查 scripts/ 子目录中的脚本是否在 CMakeLists.txt 中注册
echo ""
echo -e "${BLUE}额外检查：scripts/ 子目录一致性${NC}"
SCRIPTS_CMAKE="scripts/CMakeLists.txt"
if [ -f "$SCRIPTS_CMAKE" ]; then
    echo "  scripts/CMakeLists.txt 存在"
    # 检查 5 个**需 .gitkeep** 的子目录(scripts/docs/ 有实文件 `gen_adr_index.py` ⇒ 不需 .gitkeep)
    for sub in build test pipeline topology stats; do
        if [ -d "scripts/$sub" ] && [ ! -f "scripts/$sub/.gitkeep" ]; then
            echo -e "  ${YELLOW}⚠️  scripts/$sub/ 缺少 .gitkeep${NC}"
        fi
    done
else
    echo -e "  ${YELLOW}⚠️  scripts/CMakeLists.txt 不存在${NC}"
fi

# AGENTS.md 结构 / 体量 / 行长守门（2026-11-05 新增）
# 职责边界: docs_sync_check.sh 校验「文档里引用的路径是否存在」;
#           agents_md_lint.py 校验「AGENTS.md 自身的目录树与体量是否失控」。
#           后者阻断 append-only 日志把 AGENTS.md 撑成第二份台账。
echo ""
echo -e "${BLUE}额外检查：AGENTS.md 结构 / 体量 / 行长${NC}"
AGENTS_LINT="scripts/test/agents_md_lint.py"
if [ -f "$AGENTS_LINT" ]; then
    # ⚠️ 必须传 --strict —— 否则 lint 发现问题仍返回 0，本闸形同虚设
    #    (2026-11-19 修正: 此前未传 --strict, AGENTS.md 漂到 98.3% 体量仍"绿")
    # --all: 同时校验 15 份子目录 AGENTS.md(体量/行长/失效引用/登记对账)
    if ! python3 "$AGENTS_LINT" --all --strict; then
        if [ "$STRICT" == "true" ]; then
            echo ""
            echo -e "${RED}❌ AGENTS.md 守门检查未通过${NC}"
            exit 1
        fi
    fi
else
    echo -e "  ${YELLOW}⚠️  $AGENTS_LINT 不存在${NC}"
fi

exit 0