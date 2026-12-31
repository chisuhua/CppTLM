#!/bin/bash
# CEP 对外文档引用校验
#
# 背景（2026-10-22）:
#   `ADR-CEP-05 §10` 被写作「α 失效判据 2 的所在节」,但判据 2 实际在 **§7**
#   (§10 是「关联 ADR / OpenSpec」)。该笔误从初始 commit(`7195f7f7`)起扩散到 **24 处**、
#   跨越 3 个 commit 无人发现 —— 且出现在**要发给 ArchForge 的对外文档**里。
#   根因:本仓有**锚点机制**管 `file:line`(33 锚点全绿),但**节号引用无任何机器校验**。
#
# 两层校验（分工明确,互补）:
#   [3] 自动检测 —— 「<别名> §N」的**目标节必须存在**。
#       来源 = 文档自身派生,**不存在漏登记**问题。
#       抓得住:节号错别字、别名解析到错文件、目标文件删节。
#       ⚠️ **抓不住**:`ADR-CEP-05 §10` 这种「节存在、但语义指错」(§10 确实存在)。
#   [4] 语义断言注册表 —— 目标节**标题必须含期望关键词** + 文档侧字面量仍在。
#       来源 = 人工断言(见 cep_doc_ref_registry.tsv)。
#       抓得住:上面那个「节存在但语义指错」的原始 bug 类。
#       ⚠️ **依赖人工登记**,未登记 = 零覆盖(覆盖度见 [4b])。
#
# 为什么用白名单而非纯自动解析:
#   实测用 glob `NN-*.md` 自动解析会把 `07 号` 错解成 ArchForge `07-memory-system.md`
#   (而文档指的是本仓 `07-coherence-exploration-platform.md`,含 §5.1.1 工业硬件协议族)。
#   **错解比不解更危险** —— 会给出虚假的通过。故别名到文件的映射必须显式登记
#   (见 cep_doc_ref_aliases.tsv)。
#
# 用法:
#   bash scripts/test/cep_doc_ref_check.sh            # 检查并打印报告
#   bash scripts/test/cep_doc_ref_check.sh --strict   # 有问题返回非零
#   ARCHFORGE_DIR=/path/to/ArchForge bash scripts/test/cep_doc_ref_check.sh
#
# 设计依据:台账 `obj-cep-platform §11` Entry #12 ④ 的机制缺口登记
#   —— 「对外文档的节号引用必须与行号引用同等校验」。

set -e

RED='\033[0;31m'; GREEN='\033[0;32m'; YELLOW='\033[1;33m'; BLUE='\033[0;34m'; NC='\033[0m'
STRICT=false
[ "${1:-}" = "--strict" ] && STRICT=true

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
cd "$ROOT"
ARCHFORGE="${ARCHFORGE_DIR:-/workspace/main/ArchForge}"

echo -e "${BLUE}╔══════════════════════════════════════════════════════╗${NC}"
echo -e "${BLUE}║   CEP 对外文档引用校验 v2.0                          ║${NC}"
echo -e "${BLUE}╚══════════════════════════════════════════════════════╝${NC}"
echo ""

FAILED=0
pass() { echo -e "  ${GREEN}✓${NC} $1"; }
fail() { echo -e "  ${RED}✗${NC} $1"; FAILED=$((FAILED + 1)); }
warn() { echo -e "  ${YELLOW}!${NC} $1"; }

# 受检的文档（新增时在此登记）
# ① 对外文档（发给 ArchForge 的）—— 引用错误会**直接**误导对方
# ② 契约面（ADR / 架构 / tasks / 台账）—— 状态不一致会**内部矛盾**
#    ② 的加入源于 2026-10-22 复审:AC-9 要求「无『已触发 / 未触发』矛盾」,
#    但当时的门禁只覆盖 ① → 契约面的矛盾**无人能自动发现**。
DOCS=(
  "docs/implementation/2026-10-22-cep-archforge-response-checklist.md"
  "docs/implementation/2026-10-21-cep-archforge-response-receipt.md"
  "docs/implementation/2026-10-22-cep-stage0-external-review-summary.md"
  "docs/implementation/2026-10-22-cep-poc-spike-spec.md"
  "docs/adr/ADR-CEP-05-stub-cache-core-interface.md"
  "docs/adr/ADR-CEP-11-protocol-version-locking.md"
  "docs/adr/ADR-CEP-12-protocol-engine-capability-map.md"
  "docs/adr/ADR-CEP-13-coherence-domain-ownership.md"
  "docs/architecture/07-coherence-exploration-platform.md"
  # 2026-11-11(per 批 3 按层拆分):8 篇子文档纳入受检面 ——
  #   ⛔ 否则拆分后新文档**零机器检查**(治理倒退);它们的节号引用与路径引用同样必须可达。
  "docs/architecture/cep/stub-cache-core.md"
  "docs/architecture/cep/coherence-interface.md"
  "docs/architecture/cep/protocol-engine.md"
  "docs/architecture/cep/directory-ordering.md"
  "docs/architecture/cep/collective-plane.md"
  "docs/architecture/cep/fabric-transport.md"
  "docs/architecture/cep/simulation-and-experiment.md"
  "docs/architecture/cep/core-traffic-gen.md"
  "openspec/changes/archive/2026-10-23-cpptlm-cep-umbrella/tasks.md"
  ".rddf/roadmap/objectives/obj-cep-platform.md"
)

# grep -P 支持性探测(用于 CJK 前边界;BSD grep 无 -P → 降级 + warn)
GREP_P_OK=0
if echo "x" | grep -qP "x" 2>/dev/null; then GREP_P_OK=1; fi

ALIASES="$SCRIPT_DIR/cep_doc_ref_aliases.tsv"
REGISTRY="$SCRIPT_DIR/cep_doc_ref_registry.tsv"
for f in "$ALIASES" "$REGISTRY"; do
  [ -f "$f" ] || { fail "数据文件缺失: $f"; exit 1; }
done

# ── VIRTUAL_PATHS（per `docs_sync_check.sh` 先例）──
# 这些路径**有意**不在本仓，或不是「可判存在的单一路径」:
#   · 跨仓（ArchForge 侧）—— 由「[附] 跨仓引用」段单独校验
#   · 设计示意（尚未创建的目标产物，如 Stage 1 才建的 `coherence_protocol.hh`）
#   · 花括号展开 / 多路径合写 / 目录列表 —— 无法作为单一路径判存在
# ⚠️ 新增条目必须写清理由 —— 这个白名单是「有意例外」的登记处，不是消音器。
VIRTUAL_PATHS=(
  # ── 2026-11-24（I2 阶段 2 改名 · 台账 Entry #540）：旧名路径在**历史 Entry** 与
  #    **冻结面移出声明行**中的引用 —— 台账 append-only 不可回改；且「冻结面移出」声明行
  #    **必须**写旧路径（`cep_freeze_check.sh` C-1b 硬要求）⇒ 闸侧豁免（现行路径 = 新名）。
  "include/tlm_legacy/cep/litmus_falsifier.hh"  # 已改名 ⇒ include/tlm_legacy/cep/compound_graph_falsifier.hh（台账 Entry #513/#538 历史引述 + Entry #540 移出声明）
  "openspec/specs/cep-litmus-falsification/spec.md"  # capability 已改名并退役 ⇒ openspec/specs/cep-compound-graph-falsification/spec.md（Entry #513/#540 历史/移出声明）
  "scripts/test/cep_litmus_falsification_check.sh"  # 已改名 ⇒ scripts/test/cep_compound_graph_falsification_check.sh（Entry #513 历史引述）
  "openspec/changes/cep-litmus-falsifier-compound-graph-rename/"  # 本 unit 的 change 目录**已归档**（2026-11-24；归档件不入库）⇒ Entry #540 ⑨ 关联行的 active 路径形态
  "ArchForge:docs/microarchitecture/pcie-endpoint.md"  # **跨仓 · 待建产物**(2026-11-19,per 台账 Entry #497 · ADR-DGPU-15 §D3):该文件是 ArchForge 侧「EP 键面契约」的**交付物**,由 backlog `cpptlm-ep-key-surface-reconciliation` 产出(待 planner 立项)⇒ 现阶段**本就不存在**;⚠️ 引用带 `ArchForge:` 前缀 ⇒ 走跨仓路径校验分支(对方仓在位时仍会判「文件不存在」⇒ 本条豁免)—— 契约落地后应**删除本条豁免**
  "include/core/param_rules.hh"  # **已删除**(2026-11-19,per 台账 Entry #492 —— change `cpptlm-module-param-migrate-batch2` 的 T4 退役 ParamRules 机制)⇒ 台账该 Entry 记录的是「删了什么」,引用的必然是已不存在的路径;⛔ 台账 append-only 不可回改 ⇒ 闸侧豁免（`ParamType` 已迁入 `include/core/param_parser.hh`）
  "include/tlm_legacy/cep/ssps.json"  # **已迁出**(2026-11-28,change `cep-ssp-config-surface` · 台账 Entry #566):SSP 声明面改为**目录形态** `configs/cep/{std,user}/`,旧单件物理删除（⛔ 不留双真源）⇒ `ADR-CEP-11` 的 SU 行与台账历史 Entry 的引用**不可回改**（ADR/台账 append-only）⇒ 闸侧豁免（现行路径 = `configs/cep/std/`）
  "docs/roadmap/cep-interface-alignment"            # 跨仓:ArchForge 侧文档
  "docs/architecture/32-cep-based-coherence"        # 跨仓:ArchForge 侧文档
  "docs/adr/ADR-SOC-25"                             # 跨仓:ArchForge 侧 ADR
  "include/core/coherence_protocol.hh"              # 设计示意:Stage 1 才新建(本仓 0 命中,per 回执 §5)
  "include/framework/cohif_noc_bridge.hh"  # **笔误路径**(2026-11-08,per 台账 Entry #284):SU·八 关联段把桥的路径目录写错(实为 include/tlm_legacy/cep/cohif_noc_bridge.hh)⇒ 已由 SU·九 更正登记;⛔ SU·八 已签发不可回改 ⇒ 闸侧豁免
  "openspec/changes/cpptlm-cep-stub-cache-chstream-surface"  # 队列 #15 **已归档**(2026-11-09,per 台账 Entry #305;delta 已合并进 openspec/specs/cep-stub-cache-core/spec.md + openspec/specs/cep-stub-cache-chstream-surface/spec.md)⇒ 台账/ADR/07 号 历史 Entry 的路径引用(归档前路径)
  "docs/definitely-not-exists-xyz.md"                # **虚构路径**(2026-11-07,per 台账 Entry #281):Entry #279 §④ 的**决定性变异**描述里引用的「具体坏路径」样本 ⇒ 它**本就不存在**(变异要证明的正是「具体坏路径必红」)⇒ 非真实引用;⛔ **不可**被读作待建文件
  "openspec/changes/cpptlm-cep-ualink-inc-state-spec"  # 队列 #14 规约层 **已归档**(2026-11-04;delta 已合并进 openspec/specs/cep-ualink-inc-state-spec/spec.md)⇒ 台账历史 Entry 的路径引用
  "openspec/changes/cpptlm-cep-ualink-inc"            # 队列 #14 **实现层** **已归档**(2026-11-04;delta 已合并进 openspec/specs/cep-ualink-inc/spec.md + 2 份契约 main spec)⇒ 台账历史 Entry 的路径引用
  "openspec/changes/cpptlm-cep-tilelink-t3-mapping-survey"  # T3 映射锚点普查 **已归档**(2026-11-06,✅ 已完成归档语义 · 无 delta 合并)⇒ 台账历史 Entry(#241/#242/#243)的路径引用
  "openspec/changes/cpptlm-cep-tilelink-runtime-engine"  # TileLink-C 运行时引擎 **已归档**(2026-11-06,✅ 已完成归档语义 · delta 合并进 openspec/specs/cep-tilelink-runtime-engine/spec.md)⇒ 07 号 SU/台账历史 Entry(#243/#246/#247)的路径引用
  "openspec/changes/cpptlm-cep-basis-source-kind-and-cell-free"  # 来源类型可机器判 **已归档**(2026-11-06,✅ 已完成归档语义 · delta 合并进 openspec/specs/cep-basis-source-kind/spec.md)⇒ 台账历史 Entry(#251/#252/#253/#254)的路径引用
  "openspec/changes/cpptlm-cep-source-kind-contract-alignment"  # 契约对齐 **已归档**(2026-11-06,✅ 已完成归档语义 · delta 合并进 openspec/specs/cep-ualink-inc-state-spec/spec.md)⇒ 台账历史 Entry(#255/#256)的路径引用
  "openspec/changes/cpptlm-cep-ualink-instance-assembly"  # UALink 实例级装配 **已归档**(2026-11-06,✅ 已完成归档语义 · delta 合并进 openspec/specs/cep-instance-assembly/spec.md)⇒ 台账历史 Entry(#258/#260)的路径引用
  "openspec/changes/cpptlm-cep-moesi-gpu-l4-e2e"  # MOESI-GPU L4 E2E **已归档**(2026-11-06,✅ 已完成归档语义 · delta 合并进 openspec/specs/cep-moesi-gpu-l4-e2e/spec.md)⇒ 台账历史 Entry(#259/#260)的路径引用
  "openspec/changes/cpptlm-cep-instance-assembly-contract-alignment"  # 契约对齐 **已归档**(2026-11-07,✅ 已完成归档语义 · MODIFIED 合并进 openspec/specs/cep-instance-assembly/spec.md)⇒ 台账历史 Entry(#261/#262)的路径引用
  "openspec/specs/cep-refkind-coverage/spec.md"  # RefKind 覆盖登记面 —— **归档后生成**(change cpptlm-cep-dcoh-nvlink-refkind-migration 的 delta 目标路径;归档前该 main spec 尚不存在 ⇒ 台账先行引用)
  "openspec/specs/cep-ualink-coherence-engine/spec.md"  # UALink 记账级专用承载引擎 —— **归档后生成**(change cpptlm-cep-ualink-coherence-engine 的 delta 目标路径;归档前该 main spec 尚不存在 ⇒ 台账先行引用)
  "openspec/changes/cpptlm-cep-refkind-carrier-whitelist-contract"  # 白名单契约对齐 **已归档**(2026-11-07,✅ 已完成归档语义 · MODIFIED 合并进 openspec/specs/cep-refkind-coverage/spec.md)⇒ 台账历史 Entry(#272/#273)的路径引用
  "openspec/changes/cpptlm-cep-dcoh-nvlink-refkind-migration"  # RefKind 迁移 **已归档**(2026-11-07,✅ 已完成归档语义 · delta 合并进 openspec/specs/cep-refkind-coverage/spec.md)⇒ 台账历史 Entry(#266/#267)的路径引用
  "openspec/changes/cpptlm-cep-ualink-coherence-engine"  # UALink 引擎 **已归档**(2026-11-07,✅ 已完成归档语义 · delta 合并进 openspec/specs/cep-ualink-coherence-engine/spec.md)⇒ 台账历史 Entry(#270/#271)的路径引用
  "openspec/changes/archive/2026-11-07-cpptlm-cep-refkind-carrier-whitelist-contract"  # 白名单契约对齐归档件 —— **归档后路径**(台账 Entry #272/#273 引用)
  "docs/architecture/14-coherence-parity-baseline"    # **历史路径**(2026-11-11 归位;⛔ **不带 .md** ⇒ 子串匹配同时覆盖带/不带后缀两种形态):该文件已迁至
                                                      #   `docs/architecture/cep/parity-baseline.md`(per 台账 Entry #341)⇒ 台账
                                                      #   **历史 Entry 的 append-only 引用**与 Entry #341 的迁移对照表仍写旧路径
                                                      #   (历史不可改写)⇒ 登记为死路径豁免(⛔ 新路径**不豁免**)
  "include/ src/"                                   # 多路径合写(非单一路径)
  "include/ src/ test/"                             # 同上
  # —— 通配 / 省略号 / 目录列表:不是「可判存在的单一路径」——
  "docs/adr/ADR-CEP-*.md"                           # 通配(族名)
  # T3 映射锚点摘要已产出(2026-11-06,per 台账 Entry #241 立项 / Entry #242 实施回执):
  #   change `cpptlm-cep-tilelink-t3-mapping-survey` 的产出物 ⇒ 本文件现为真实存在路径(0 命中状态消除)
  "docs/adr/ADR-DGPU-06/08/09/11/12"                # 多编号合写
  "docs/adr/ADR-CEP-05-...md"                       # 省略号(散文引用)
  "docs/adr/ADR-CEP-11-...md"                       # 同上
  "docs/adr/ADR-CEP-12-...md"                       # 同上
  "docs/adr/ADR-CEP-13-...md"                       # 同上
  "docs/adr/ADR-CEP-00-...md"                       # 同上
  "openspec/.../tasks.md"                          # 省略号(散文引用,per obj §4.7.3 载体分工表的通用写法)
  "docs/research/…"                                # 省略号(散文引用)—— 台账 Entry #90 ④b 记录过同类误伤
  "include/cudart/"                                  # **已物理删除**(HSK-6,commit 369cf71,2027-02-09):整个目录不存在 —— 台账 Entry #441 残余 **R-10**(superseded spec 存在性裁定)与 **R-12**(悬空引用)的登记处
  "include/cudart/abi_guards.h"                      # **已物理删除**:同上 —— R-12:`openspec/specs/pcie-slice-prerequisites/spec.md:14` 的跨仓 ABI 静态断言锚点已随 HSK-6 删除
  "include/cudart/cpptlm_bridge.h"                   # **已物理删除**:同上 —— R-10:`cpptlm-d1-p1-pipeline-scoreboard` 的 SUPERSEDED 锚点
  "docs/soc_arch/architecture/19-pcie-ip-microarchitecture.md"  # **已迁 ArchForge**(仓内仅占位 README,per AGENTS.md §STRUCTURE)—— R-14:`pcie-ip-integration` 的 Requirement 要求交付该文档
  "docs/soc_arch/architecture/00-overview.md"                 # **已迁 ArchForge**(仓内仅占位 README)—— R-15:`v1-architecture` 引用的总架构蓝图
  "experimental/run-<ts>-<tag>/<hN>/"              # **目录布局示意**(2026-11-10,per 批 1 前置审查):含 `<ts>`/`<tag>`/`<hN>`
                                                      #   三段**占位符** ⇒ 不是「可判存在的单一路径」(实际 run 目录名逐次不同)
                                                      #   ⇒ 由 07 号 §12.4「仓内实际布局与契约有三处差异」① 引用
                                                      #   ⚠️ **登记理由**:它是**布局形态的描述**,不是指向某个具体产物的引用
                                                      #   ⇒ 豁免不掩盖「产物缺失」—— 产物齐备性由 `cep_e2e_reconcile_check.sh` 独立判
  "openspec/changes/archive/2026-10-28-…/"          # 省略号(散文引用)—— 同上
  "docs/architecture/07-*.md"                        # 通配
  "include/tlm_legacy/cep/.gitkeep"                        # 占位文件
  "include/tlm_legacy/cep/mesif_state_spec.hh"              # Phase 2 才新建(规约层载体;per 台账 Entry #98 的单一真源裁决)
  "openspec/changes/archive/"                        # **新**归档件默认不入库(per `.gitignore`;历史 3 次 force-add
                                                    #   例外,已跟踪 114 件)⇒ **尚未 force-add** 的归档路径在
                                                    #   干净 clone 中不可判 ⇒ 整目录豁免(已跟踪的归档件仍可逐个判)
  "include/tlm_legacy/cep/null_protocol_engine.hh"          # ADR-CEP-07 决策 4 草图的**落点路径**;
                                                    #   实现落 protocol_engine_base.hh(路径偏离已登记)
  "include/tlm_legacy/pcie/pcie_endpoint_tlm.h"            # 冻结/待迁路径
  "tools/aggregate.py"                              # 设计示意
  "tools/recommend.py"                              # 设计示意
  "docs/architecture/07-...md"                      # 省略号(散文引用)
  "openspec/changes/<name>/"                        # 占位写法
  "openspec/changes/cpptlm-cep-chi-rnf-subset/"     # 队列 #8 已于 2026-10-28 **完成归档**(Entry #95)
                                                    #   ⇒ 目录移至**不入库**的
                                                    #   `openspec/changes/archive/2026-10-28-cpptlm-cep-chi-rnf-subset/`
                                                    #   ⇒ 活文档里的**历史/时态锚定**引用按「归档路径」处理
                                                    #   (per AGENTS.md「VIRTUAL_PATHS」约定)
  "openspec/changes/cpptlm-cep-mesif-state-spec/"  # 队列 #9 的**第 0 个 change** 已于 2026-10-29
                                                    #   **完成归档**(Entry #101)⇒ 目录移至**不入库**的
                                                    #   `openspec/changes/archive/2026-10-29-cpptlm-cep-mesif-state-spec/`
                                                    #   ⇒ 活文档里的**历史**路径引用按「归档路径」处理
  "openspec/changes/cpptlm-cep-mesif-adapter/"      # 队列 #9 的**实现层** change 已于 2026-10-30
                                                    #   **完成归档**(Entry #105 / #106)⇒ 目录移至**不入库**的
                                                    #   `openspec/changes/archive/2026-10-30-cpptlm-cep-mesif-adapter/`
                                                    #   ⇒ 台账 Entry #105 的**时态锚定**引用按「归档路径」处理;
                                                    #   长期地址 = `openspec/specs/cep-mesif-adapter/`
                                                    #   + `openspec/specs/cep-hierarchical-directory/`
  "openspec/changes/cpptlm-cep-tilelink-state-spec/"  # 队列 #11 的**第 0 个 change** 已于 2026-11-02
                                                    #   **完成归档**(Entry #143)⇒ change 目录移至**不入库**的
                                                    #   `openspec/changes/archive/2026-11-02-cpptlm-cep-tilelink-state-spec/`
                                                    #   ⇒ 活文档里的**历史/时态锚定**引用按「归档路径」处理
                                                    #   (per AGENTS.md「VIRTUAL_PATHS」约定)
  "openspec/changes/cpptlm-cep-nvlink-sharp/"  # 队列 #13 的**实现层** change
                                                    #   已于 2026-11-03 **完成归档**(Entry #190)⇒ 目录移至
                                                    #   **不入库**的 `openspec/changes/archive/2026-11-03-cpptlm-cep-nvlink-sharp/`
                                                    #   ⇒ 活文档里的**历史/时态锚定**引用按「归档路径」处理;
                                                    #   长期地址 = `openspec/specs/cep-nvlink-sharp/`
  "openspec/changes/cpptlm-cep-nvlink-sharp-state-spec/"  # 队列 #13 的**规约层** change
                                                    #   已于 2026-11-03 **完成归档**(Entry #186)⇒ 目录移至
                                                    #   **不入库**的 `openspec/changes/archive/2026-11-03-cpptlm-cep-nvlink-sharp-state-spec/`
                                                    #   ⇒ 活文档里的**历史/时态锚定**引用按「归档路径」处理;
                                                    #   长期地址 = `openspec/specs/cep-nvlink-sharp-state-spec/`
  "openspec/changes/cpptlm-cep-cxl-dcoh-symmetric-state-spec/"  # 队列 #12 的**规约层** change
                                                    #   已于 2026-11-02 **完成归档**(Entry #159)⇒ 目录移至
                                                    #   **不入库**的 `openspec/changes/archive/2026-11-02-cpptlm-cep-cxl-dcoh-symmetric-state-spec/`
                                                    #   ⇒ 活文档里的**历史/时态锚定**引用按「归档路径」处理
  "openspec/changes/cpptlm-cep-canonical-flow-parser-scope/"  # 组 1 的 change 已于 2026-11-02
                                                    #   **完成归档**(Entry #152)⇒ 目录移至**不入库**的
                                                    #   `openspec/changes/archive/2026-11-02-cpptlm-cep-canonical-flow-parser-scope/`
                                                    #   ⇒ 活文档里的**历史/时态锚定**引用按「归档路径」处理
  "openspec/changes/cpptlm-cep-tilelink-tree-manager/"  # 队列 #11 的**实现层** change 已于 2026-11-02
                                                    #   **完成归档**(Entry #147)⇒ 目录移至**不入库**的
                                                    #   `openspec/changes/archive/2026-11-02-cpptlm-cep-tilelink-tree-manager/`
                                                    #   ⇒ 活文档里的**历史/时态锚定**引用按「归档路径」处理
  "openspec/changes/cpptlm-cep-cohif-carrier/"      # 队列 #7 已于 2026-10-28 **完成归档**
                                                    #   (Entry #90)⇒ change 目录移至**不入库**的
                                                    #   `openspec/changes/archive/2026-10-28-cpptlm-cep-cohif-carrier/`
                                                    #   ⇒ 活文档里的**历史**路径引用按「归档路径」处理
                                                    #   (per AGENTS.md「VIRTUAL_PATHS」约定:提及已删除/
                                                    #    归档文件时登记条目,而非删改历史段落)
  "openspec/changes/archive/2026-10-20-*/"          # 通配
  "openspec/changes/cpptlm-cep-umbrella"            # 已归档 change 的**原路径**(2026-10-23 归档)—— 历史快照指向归档前位置
  "openspec/changes/cpptlm-cep-poc-spike"           # 同上(2026-10-25 归档 → 2026-10-25-cpptlm-cep-poc-spike);历史叙述(规格文档 §/台账 Entry)指向归档前位置
  "openspec/changes/cpptlm-cep-stub-cache-core"        # 同上(2026-10-25 归档 → 2026-10-25-cpptlm-cep-stub-cache-core);历史叙述(台账 Entry #58/#60 的产出物清单)指向归档前位置
  "openspec/changes/cpptlm-cep-directory-ordering-plane"   # 同上(2026-10-25 归档 → 2026-10-25-cpptlm-cep-directory-ordering-plane);历史叙述(obj 台账 Entry #62/#63、ADR-CEP-00/#04 的 Status Update、improvement 草稿)指向归档前位置 —— **双态注册**(归档日治理第 4 步)
  "openspec/changes/cpptlm-cep-invariant-gate-teeth"  # 同上(2026-11-12 归档 → 2026-11-12-cpptlm-cep-invariant-gate-teeth);台账 Entry #367/#368 的归档登记指向归档前位置 —— **append-only 台账不可回改** ⇒ 豁免其「active 路径」形态;⛔ 该子串**不匹配**归档后路径(`openspec/changes/archive/2026-11-12-...`)⇒ 归档件本身仍被逐条检查
  "openspec/changes/cpptlm-cep-b3b2-archive-form"  # C6 **已归档**(2026-11-13,✅ 已完成归档语义 · delta 合并进 openspec/specs/cep-b3b2-archive-form/)⇒ 台账 Entry #384/#385 的路径引用(归档前 active 路径;⚠️ 与 C3/C4 同型)
  "openspec/changes/cpptlm-cep-dod-reading-consistency"  # C4 **已归档**(2026-11-12,✅ 已完成归档语义 · delta 合并进 openspec/specs/cep-dod-reading-consistency/spec.md)⇒ 台账 Entry #373/#374 的路径引用(归档前 active 路径;⚠️ 与 C3 同型)
  "openspec/changes/cpptlm-module-param-effect-landing"  # **已归档**(2026-11-18,✅ 已完成归档语义 · delta **新建** openspec/specs/module-param-effect-landing/spec.md,per 台账 Entry #485)⇒ 台账 Entry #476/#484 与册子 §1.5 的路径引用(**归档前 active 路径**;append-only 台账不可回改)⇒ 豁免;⛔ 该子串不匹配归档后路径(`openspec/changes/archive/2026-11-18-...`)⇒ 归档件本身仍被逐条检查
  "openspec/changes/cpptlm-module-param-effect-landing/proposal.md"  # 同上(Entry #476 的 change 四件套引用);归档件在 `openspec/changes/archive/2026-11-18-cpptlm-module-param-effect-landing/proposal.md`
  # —— 2026-10-26(Entry #66)队列 #5:设计示意,**builder 阶段才创建** ——
  "include/bundles/collective_bundles_tlm.hh"             # 设计示意:P3 才有真实传输通道时新建(per ADR-CEP-03 Status Update 的 Bundle 化推迟登记)
  "openspec/changes/cpptlm-cep-collective-plane-base"     # 同上(2026-10-26 归档 → 2026-10-26-cpptlm-cep-collective-plane-base);历史叙述(obj 台账 Entry #66~#69、improvement 草稿)指向归档前位置 —— **双态注册**(归档日治理第 4 步)
  "include/tlm_legacy/cep/perm_upgrades.json"                    # 设计示意:队列 #6 `cpptlm-cep-moesi-gpu-adapter` 的**静默升级声明源**,由 **builder 阶段**产出(per ADR-CEP-12 Status Update 2026-10-26 的落点裁决)
  "include/tlm_legacy/cep/perm_upgrades.schema.json"             # 同上(配套 schema)**设计示意**
  # —— 2026-10-27(Entry #74)队列 #7 `cpptlm-cep-cohif-carrier`:设计示意,**尚未签发 / 尚未创建** ——
  "include/bundles/cep_coherence_bundles_tlm.hh"              # 设计示意:CohIf 业务 Bundle(5 条 RN-side 流),builder 阶段才创建
  "include/tlm_legacy/cep/protocol_engine_base.hh"                   # 设计示意:ProtocolEngine 基类 + ChStream 端口面,builder 阶段才创建
  "include/framework/protocol_bridge.hh"                      # 设计示意:ProtocolBridgeEr + ProtocolBridge<InB,OutB,Ordered>,builder 阶段才创建
  "docs/research/cep-adr-19-cohif-carrier-draft.md"            # 历史路径:ADR-CEP-19 的**签发前草案形态**(2026-10-27 签发后已移除;obj 台账 Entry #74 的历史引述指向该路径)
  "openspec/specs/…"                                      # 省略号写法(obj 台账 Entry #71 ⑫ R-7 的**路径订正对照**)
  "openspec/changes/…/specs/…"                            # 省略号写法(同上)
  "openspec/changes/cpptlm-cep-stub-cache-core/specs/cep-vc-mapping-contract/spec.md"  # 同上(该 delta spec 已合并进 openspec/specs/cep-vc-mapping-contract/spec.md)
  "openspec/changes/cpptlm-cep-stub-cache-core/specs/cep-stub-cache-core/spec.md"  # 同上(该 delta spec 已合并进 openspec/specs/cep-stub-cache-core/spec.md)
  "openspec/changes/cpptlm-cep-poc-spike/specs/cep-poc-spike-verification/spec.md"  # 同上(该 delta spec 已合并进 openspec/specs/cep-poc-spike-verification/spec.md);现址见 openspec/changes/archive/2026-10-23-cpptlm-cep-umbrella
  "openspec/changes/cpptlm-cep-cxl-nonsymmetric-state-spec/"  # 队列 #10 第 0 个 change 的**转正时活跃路径**(2026-11-01 已归档 ⇒ 该目录不存在);台账 Entry #123 的历史引述指向该路径(append-only 保留);现址 = openspec/specs/cep-cxl-nonsymmetric-state-spec/spec.md(归档件不入库,per .gitignore)
  # —— 通配 / 族名(2026-10-23 Entry #29 引入):不是「可判存在的单一路径」——
  "docs/implementation/*"                           # 历史快照族通配(台账 Entry #29 ② 引述)
  "openspec/changes/**/specs/cep-core-contracts/spec.md"  # 冻结清单 glob(兼容 active/archived 两态)
  "openspec/changes/archive/**/*.md"                # 归档区通配(台账 Entry #29 ③ 引述)
  "openspec/changes/archive/*cpptlm-cep-umbrella/**/*.md"  # 归档区定向通配(同上)
  "openspec/changes/archive/*/cpptlm-cep-umbrella/**/*.md" # 同上(**旧写法**:归档目录名带日期前缀,此写法匹配 0 —— 已在 Entry #30 修正)
  "openspec/changes/archive/*cpptlm-cep-umbrella/specs/cep-core-contracts/spec.md"  # 冻结 glob(同上)
  "openspec/specs/cep-core-contracts/*.md"          # main spec 通配(同上)
  "tools/*.py"                                      # 工具族通配(台账 Entry #29 ④ 引述)
  "docs/adr-dgpu-05-09-driver-business-arch"      # **非路径**:它是**本地分支名**(2026-11-13,per 台账 Entry #400 §④ 的「未 push 其它分支」登记)⇒ 形如路径但不指向文件;⛔ 台账 append-only 不可回改 ⇒ 闸侧豁免
  "docs/designs-migration-dgpu-arch-v2.2"          # **非路径**:同上(本地分支名,台账 Entry #400 §④)
  "openspec/cep-ssp-l3-wiring"                     # **非路径**:本地分支名(台账 Entry #578 的「实施分支 `openspec/cep-ssp-l3-wiring`」⇒ 台账是 append-only,⛔ 不改历史行;闸侧豁免)
  "openspec/cep-ssp-l3-judgeability"               # **非路径**:本地分支名(台账 Entry #583 的「实施分支 `openspec/cep-ssp-l3-judgeability`」· 已归档删除 ⇒ 闸侧豁免;台账 append-only)
  "openspec/changes/cpptlm-cep-flow-support-assertions"  # change **已归档**(2026-11-15,✅ 已完成归档语义 · delta 合并进 `openspec/specs/cep-core-contracts/spec.md`;归档名 `2026-11-15-cpptlm-cep-flow-support-assertions`)⇒ 台账历史 Entry **#427**(立项面「change 目录」行 + ⑧ 关联)与 **#428**(实施回执)引用的是**归档前活路径**;⛔ 台账 append-only 不可回改 ⇒ 闸侧豁免
  "openspec/changes/cpptlm-cep-adr-verification-carriers"  # change **已归档**(2026-11-15,✅ 已完成归档语义 · delta 合并进 `openspec/specs/cep-sharer-tracker-base/spec.md` + `openspec/specs/cep-invariant-gate/spec.md`;归档名 `2026-11-15-cpptlm-cep-adr-verification-carriers`)⇒ 台账历史 Entry **#431**(立项面 ⑤ 验收判据行 + ⑧ 关联)引用的是**归档前活路径**;⛔ 台账 append-only 不可回改 ⇒ 闸侧豁免
  "openspec/changes/cpptlm-cep-spec-strict-compliance"  # change **已归档**(2026-11-15,✅ 已完成归档语义 · delta 合并进 5 份 main spec;归档名 `2026-11-15-cpptlm-cep-spec-strict-compliance`)⇒ 台账 Entry **#434**(⑨ 关联)引用的是**归档前活路径**;⛔ 台账 append-only 不可回改 ⇒ 闸侧豁免
  "openspec/changes/cpptlm-nictlm-credit-flit-filter"  # change **已归档**(2026-11-18,✅ 已完成归档语义 · delta 合并进 `openspec/specs/cep-nictlm-credit-filter/spec.md`;归档名 `2026-11-18-cpptlm-nictlm-credit-flit-filter`)⇒ 台账历史 Entry **#461**(立项面「change 目录」行 + ⑦ 关联)/ **#466**(立项回执 + ⑦ 关联)/ **#468**(实施回执的「工作树改动」行)引用的是**归档前活路径**;⛔ 台账 append-only 不可回改 ⇒ 闸侧豁免
  "docs/cep/"  # **不存在目录 · 审计反例**(2026-11-19,per 台账 Entry #502):Entry #502 记录「`docs/architecture/07-*.md` 的 `../cep/X.md` 相对深度写错 ⇒ 解析到**不存在的** `docs/cep/`」⇒ 该目录**本就不存在**(正解是 `./cep/X.md`);⛔ 不可被读作待建目录;该相对链接已在本 Entry 授权的产物 commit 中修正,本条豁免只覆盖**台账里的反例描述**
  "docs/architecture/adr/"  # **不存在目录 · 审计反例**(2026-11-19,per 台账 Entry #502):Entry #502 记录「`docs/architecture/cep/*.md` 的 `../adr/X.md` 相对深度写错 ⇒ 解析到**不存在的** `docs/architecture/adr/`」⇒ 该目录**本就不存在**(正解是 `../../adr/X.md`);同上,反例描述豁免
  "openspec/changes/cpptlm-cep-tilelink-home-state-driver"  # change **已归档**(2026-11-21,✅ 已完成归档语义 · delta 合并进 `openspec/specs/cep-evidence-tier2-observation/spec.md`;归档名 `2026-11-21-cpptlm-cep-tilelink-home-state-driver`)⇒ `07 号` 的 SU(Entry #516 授权)关联段引用的是**立项时活路径**;⛔ 该 SU 与台账 append-only 均不可回改 ⇒ 闸侧豁免
  # ── 2026-12-25（`include/tlm` → `include/tlm_legacy` 目录改名 · 台账 Entry #584）：
  #    历史文档（ADR / 台账 / 归档 tasks）append-only 不可回改，仍引旧路径；现行路径 = 新树。
  #    ⚠️ 此处只登记「旧路径在**新树也不存在**」的 4 个；在新树存在的由下方路径别名回落覆盖。
  "include/tlm/cep/.gitkeep"                     # 占位文件（旧路径历史引述；新树无此件）
  "include/tlm/cep/litmus_falsifier.hh"          # 已改名 ⇒ include/tlm_legacy/cep/compound_graph_falsifier.hh（历史引述）
  "include/tlm/cep/null_protocol_engine.hh"      # ADR-CEP-07 决策 4 草图的落点路径（实现落 protocol_engine_base.hh）
  "include/tlm/cep/ssps.json"                    # 已迁出 ⇒ configs/cep/{std,user}/（Entry #566 物理删除）
  "openspec/changes/cpptlm-adr-ref-convergence-spec"  # change **已归档**(2027-01-01,✅ 已完成归档语义 · delta 合并进 15 份 main spec;归档名 `2027-01-01-cpptlm-adr-ref-convergence-spec`)⇒ 台账历史 Entry 的归档前路径引用
)

is_virtual_path() {
  local p="$1"
  for vp in "${VIRTUAL_PATHS[@]}"; do
    [[ "$p" == *"$vp"* ]] && return 0
  done
  return 1
}

# 提取「像单一路径」的引用：
#   · 排除花括号展开 `a.{b,c}.json`
#   · 排除含空格的多路径合写
#   · 排除行号区间 `:60-62`（只取单一行号 `:N`）
extract_path_refs() {
  grep -oE '`(docs|include|scripts|openspec|tools|experimental)/[^`]*`' "$1" 2>/dev/null \
    | tr -d '`' \
    | grep -vE '[{}]' \
    | grep -vE '[[:space:]]' \
    | grep -vE ':\*' \
    | grep -vE ':[0-9]+-' \
    | grep -vE '\*' \
    | grep -vE '<[^>]+>' \
    | sort -u
    # ⚠️ **glob 模式豁免**(2026-11-07,per 台账 Entry #279):含 `*` 的反引号引用
    #    (例 `scripts/test/cep_*.sh`)**不是**「某个具体文件」的引用
    #    ⇒ 不做字面存在性检查;否则文档里的 glob 会被误判成「引用不存在的文件」。
    #    ⛔ 豁免只针对 **glob 形态**;具体路径仍 100% 逐条检查。
    # ⚠️ **模板占位路径**(2026-11-12,per 台账 Entry #366):含 `<...>` 的反引号引用
    #    (例 `openspec/changes/<name>`)是**模板占位**,**不是**「某个具体文件」的引用
    #    ⇒ 与 `*` glob 形态同理,不做字面存在性检查。
    #    ⚠️ VIRTUAL_PATHS 早已登记该占位符的**带尾斜杠**规范写法 `openspec/changes/<name>/`
    #    ⇒ 本条覆盖的是**同一占位符的无尾斜杠写法**,⛔ 不是新增豁免类别。
}

# 在目标文件里找 §<sec> 的标题行；找不到则输出空
section_line() {
  local file="$1" sec="$2" esc
  esc="${sec//./\\.}"
  grep -nE "^#+ §?${esc}[ .:]" "$file" 2>/dev/null | head -1 || true
}

echo -e "${BLUE}[1/4] 对外文档存在性${NC}"
for d in "${DOCS[@]}"; do
  [ -f "$d" ] && pass "$d" || fail "对外文档缺失: $d"
done

echo ""
echo -e "${BLUE}[2/4] 本仓 path / path:line 引用可达性${NC}"
BAD_PATH=0; VIRT_SKIPPED=0
for d in "${DOCS[@]}"; do
  [ -f "$d" ] || continue
  while IFS= read -r ref; do
    [ -z "$ref" ] && continue
    if is_virtual_path "$ref"; then VIRT_SKIPPED=$((VIRT_SKIPPED + 1)); continue; fi
    f="${ref%%:*}"; ln="${ref#*:}"
    [ "$ln" = "$f" ] && ln=""
    if [ ! -e "$f" ]; then
      # 2026-12-25（Entry #584）路径改名别名：旧树 `include/tlm/...` 的历史引用
      #   若能解析到现行 `include/tlm_legacy/...` ⇒ 视为可达（仅在旧路径不存在时回落）。
      #   ⛔ 不豁免「旧路径打错」—— 新树也不存在仍判红。
      if [[ "$f" == include/tlm/* ]] && [ -e "include/tlm_legacy/${f#include/tlm/}" ]; then
        f="include/tlm_legacy/${f#include/tlm/}"
      else
        fail "$(basename "$d"): 引用不存在的文件 $f"; BAD_PATH=$((BAD_PATH + 1)); continue
      fi
    fi
    if [ -n "$ln" ] && [ "$ln" -eq "$ln" ] 2>/dev/null; then
      # 2026-11-10(per 裁定表 v3.2 §十一 S1):**台账**是 append-only,行号天然是「时点值」
      #   ⇒ 目标文件收缩后越界是**预期行为**,只判路径存在,不打越界红。
      #   实测(2026-11-10):批 1 后 07 号 2763 → 1578 行,DOCS 数组内**恰好 1 处**越界
      #   = 台账的 `docs/architecture/07-coherence-exploration-platform.md:2337`
      #   ⇒ 豁免台账后 DOCS 内零越界;其余 10 个文件的行号检查**完全不变**(不新增假阴性)。
      #   ⛔ 只豁免台账,不做「按文件类型分流」的大改 —— 原规格的「活文档」桶新增的
      #   `AGENTS.md` / `docs/*/README.md` 与「快照」桶新增的 4 类目录**均不在 DOCS 数组内**
      #   ⇒ 改不到实际生效的判定面,只会引入新的假阴性(详见裁定表 §十一 S1 的证据表)。
      case "$d" in
        .rddf/roadmap/objectives/*) : ;;   # 时点快照:行号越界不判(路径存在仍判)
        *)
          total=$(wc -l < "$f")
          if [ "$ln" -gt "$total" ]; then
            fail "$(basename "$d"): $f:$ln 越界（共 $total 行）"; BAD_PATH=$((BAD_PATH + 1))
          fi
          ;;
      esac
    fi
  done < <(extract_path_refs "$d")
done
[ "$BAD_PATH" -eq 0 ] && pass "全部 path / path:line 引用可达（VIRTUAL_PATHS 跳过 $VIRT_SKIPPED 处:跨仓/示意/合写）"

echo ""
echo -e "${BLUE}[3/4] 自动检测:「<别名> §N」的目标节必须存在（文档自身派生,无漏登记）${NC}"
if [ "$GREP_P_OK" != "1" ]; then
  warn "[DEGRADED] 本环境 grep 不支持 -P → 已降级为「无 CJK 前边界」匹配（可能对「答复回执」产生假阳性）"
fi
# 别名表:root<TAB>file<TAB>alias。别名按长度降序,避免短名吃掉长名（如 `22 号` 吃掉 `22-nsa`）。
DETECTED=()          # 元素: root|file|sec|doc|alias|lineno
BAD_DETECT=0
# 候选行预过滤（2026-10-27,性能）:匹配**必然含 `§`** ⇒ 不含 `§` 的行不可能命中,
# 且匹配从不跨行 ⇒ 只在「含 §」的行上跑别名正则**语义等价**。
# 收益:`obj-cep-platform.md` 5357 行里只有 641 行含 `§`,而别名有 64 个 ⇒
# 逐别名扫全文是 stage 3 的主要耗时(实测 ~77s → ~10s)。
# 验证方式:改动前后**输出逐行相同**(含 DETECTED 计数与全部结论行)。
CAND_DIR="$(mktemp -d)"
trap 'rm -rf "$CAND_DIR"' EXIT
while IFS=$'\t' read -r a_root a_file a_alias; do
  case "$a_root" in \#*|"") continue ;; esac
  a_root="$(echo "$a_root" | tr -d ' \r')"
  a_file="$(echo "$a_file" | tr -d '\r')"
  a_alias="$(echo "$a_alias" | tr -d '\r')"
  [ -z "$a_alias" ] && continue
  # 目标文件缺席（如 ArchForge 仓不在本环境）→ 该别名整体跳过
  case "$a_root" in archforge) a_base="$ARCHFORGE" ;; *) a_base="$ROOT" ;; esac
  [ -e "$a_base/$a_file" ] || continue
  # 别名内的正则特殊字符转义（`.` 常见于 `remaining-batches.md`）
  # ⚠️ 匹配要求别名后为**非字母数字**边界 —— 否则 `ADR-CEP-00` 会吃掉 `ADR-CEP-00A`
  #    （截断匹配 → 解析到**错文件** → 假阴性/假阳性）
  a_esc="$(printf '%s' "$a_alias" | sed 's/[.[\*^$()+?{}|]/\\&/g')"
  for d in "${DOCS[@]}"; do
    [ -f "$d" ] || continue
    cand="$CAND_DIR/$(printf '%s' "$d" | tr '/' '_')"
    [ -f "$cand" ] || { grep '§' "$d" > "$cand" 2>/dev/null || true; }
    # 边界规则:
    #   后边界 → `ADR-CEP-00` 不会吃掉 `ADR-CEP-00A`
    #   前边界 → `回执` 不会匹配到「**答复**回执」的尾部(那是对方文件)
    # 前边界需排除**汉字** → 用 Perl 字符类 \p{Han}(仅 GNU grep -P 支持)
    if [ "$GREP_P_OK" = "1" ]; then
      _m="$(grep -oP "(?<![\p{Han}A-Za-z0-9])${a_esc}(?![A-Za-z0-9])(?:[^§\`|]{0,3})§[0-9]+(?:\.[0-9]+)*" "$cand" 2>/dev/null || true)"
    else
      # 降级:无 CJK 前边界 → 「答复回执」会被当成本仓「回执」(可能假阳性)
      _m="$(grep -oE "${a_esc}([^A-Za-z0-9§\`|][^§\`|]{0,3})§[0-9]+(\.[0-9]+)*" "$cand" 2>/dev/null || true)"
    fi
    while IFS= read -r m; do
      [ -z "$m" ] && continue
      sec="$(printf '%s' "$m" | grep -oE '§[0-9]+(\.[0-9]+)*$' | tr -d '§')"
      [ -z "$sec" ] && continue
      DETECTED+=("$a_root|$a_file|$sec|$d|$a_alias|")
    done <<< "$_m"
  done
done < "$ALIASES"

for entry in "${DETECTED[@]}"; do
  IFS='|' read -r e_root e_file e_sec e_doc _ _ <<< "$entry"
  # 自引用（文档引用自己的节）不算外部引用
  [ "$e_root" = "local" ] && [ "$e_file" = "$e_doc" ] && continue
  case "$e_root" in archforge) e_base="$ARCHFORGE" ;; *) e_base="$ROOT" ;; esac
  if [ -z "$(section_line "$e_base/$e_file" "$e_sec")" ]; then
    fail "$(basename "$e_doc") 引用的 $(basename "$e_file") §$e_sec **不存在**"
    BAD_DETECT=$((BAD_DETECT + 1))
  fi
done
[ "$BAD_DETECT" -eq 0 ] && pass "自动检测 ${#DETECTED[@]} 处「<别名> §N」引用 —— 目标节全部存在"

echo ""
echo -e "${BLUE}[4/4] 语义断言:目标节标题含期望关键词 + 文档侧字面量仍在（抓「节存在但语义指错」）${NC}"
# 格式见 cep_doc_ref_registry.tsv（6 列制表符分隔）
# ⚠️ 已知边界（勿高估）:
#   ① 字面量校验是**存在性**而非**计数性** —— 同一节号在文档出现 N 次,只改 M<N 次
#      （其余仍在）时**不会**红。但本机制仍能抓住它要抓的那类 bug（当初 §10 是**统一**写错的
#      → 修正后的 `§7` 在文档里**一处都不存在** → 会红）。
#   ② **登记时必须以目标文件的实际标题为准,不得以文档字面量为准** ——
#      若照抄笔误文档登记（§10/关联 ADR）,则 (a)(b) 双双全绿 = 精确复刻原始事故。
REG_TOTAL=$(grep -vcE '^[[:space:]]*(#|$)' "$REGISTRY" || true)
# 列数预检:注册表是**手工维护**的 TSV,少打一个 tab 会让 `lit` 读成空
# → `[ -n "$lit" ]` 为假 → 该行的防漂移校验**静默消失**（无任何报错）。
# 故在循环前对**原始行**做一次列数校验（在循环内用 read 拆完再数是数不出来的）。
BADCOL="$(awk -F'\t' '!/^[[:space:]]*#/ && NF>0 && (NF<6 || NF>7) {printf "  行 %d: %d 列\n", NR, NF}' "$REGISTRY" || true)"
if [ -n "$BADCOL" ]; then
  fail "注册表存在列数非 6/7 的行（应为 root/file/sec/kw/doc/lit[/forbid]）:"
  printf '%s\n' "$BADCOL"
  BAD_SEC_ABORT=1
fi
BAD_SEC=0; DRIFT=0; N_DRIFT_REG=0; N_FORBID_REG=0; SKIPPED_X=0
while IFS=$'\t' read -r root file sec kw doc lit forbid; do
  case "$root" in \#*|"") continue ;; esac
  # 归一化:仅压缩空白,不用 xargs（xargs 遇未配对引号会 rc!=0,在 set -e 下直接崩）
  norm() { printf '%s' "$1" | tr -s '[:space:]' ' ' | sed 's/^ //; s/ $//'; }
  root="$(norm "$root")"; file="$(norm "$file")"; sec="$(norm "$sec")"
  kw="$(norm "$kw")"; doc="$(norm "$doc")"; lit="$(norm "$lit")"
  forbid="$(norm "$forbid")"
  [ "$doc" = "-" ] && doc=""; [ "$lit" = "-" ] && lit=""; [ "$forbid" = "-" ] && forbid=""

  case "$root" in archforge) base="$ARCHFORGE" ;; *) base="$ROOT" ;; esac
  full="$base/$file"
  if [ ! -f "$full" ]; then
    if [ "$root" = "archforge" ]; then warn "[SKIP] 跨仓断言目标缺席: $file"; SKIPPED_X=$((SKIPPED_X + 1)); continue; fi
    fail "断言目标文件不存在: $file"; BAD_SEC=$((BAD_SEC + 1)); continue
  fi
  # (a) 目标文件确有 §sec,且标题含 kw（用 grep -F 避免 kw 内的 glob 字符被当模式）
  line="$(section_line "$full" "$sec")"
  if [ -z "$line" ]; then
    fail "$(basename "$file") 无 §$sec"; BAD_SEC=$((BAD_SEC + 1)); continue
  fi
  title="${line#*:}"
  if ! printf '%s' "$title" | grep -qF -- "$kw"; then
    fail "$(basename "$file") §$sec 实为「$(printf '%s' "${title:0:50}")」—— 期望标题含「$kw」"
    BAD_SEC=$((BAD_SEC + 1))
  fi
  # (b) 文档侧字面量仍在（防文档漂移）
  if [ -n "$doc" ] && [ -n "$lit" ]; then
    N_DRIFT_REG=$((N_DRIFT_REG + 1))
    if [ ! -f "$doc" ]; then
      fail "漂移校验的文档不存在: $doc"; DRIFT=$((DRIFT + 1))
    elif ! grep -qF -- "$lit" "$doc"; then
      fail "$(basename "$doc") 找不到字面量「$lit」—— 文档可能已漂移（注册表指 $file §$sec）"
      DRIFT=$((DRIFT + 1))
    fi
  fi
  # (c) 负向断言:该文档中**不得**出现的过时字面量（防**状态回退**）
  #    ⚠️ 只对**明确过时**的字面量用负向断言 —— 含「曾 / 已失效 / 已补齐」等限定语的
  #       **历史留痕**不适用（它们是合法的）。
  if [ -n "$forbid" ] && [ -n "$doc" ]; then
    N_FORBID_REG=$((N_FORBID_REG + 1))
    if [ ! -f "$doc" ]; then
      fail "负向断言的文档不存在: $doc"; DRIFT=$((DRIFT + 1))
    elif grep -qF -- "$forbid" "$doc"; then
      fail "$(basename "$doc") 仍含过时字面量「$forbid」—— 状态可能已回退"
      DRIFT=$((DRIFT + 1))
    fi
  fi
done < "$REGISTRY"
[ "$BAD_SEC" -eq 0 ] && pass "全部语义断言成立（$((REG_TOTAL - SKIPPED_X)) 条生效 / ${REG_TOTAL} 条登记）"
[ "$DRIFT" -eq 0 ] && pass "全部登记项在文档侧的字面量仍存在（防漂移 $N_DRIFT_REG 条）"
[ "$DRIFT" -eq 0 ] && pass "负向断言全部成立（$N_FORBID_REG 条:过时字面量未复现）"

echo ""
echo -e "${BLUE}[4b] 覆盖度自检 —— 自动检测到的引用中,哪些尚无语义断言${NC}"
# 语义断言是**人工白名单**:未登记 = 只有「存在性」保障,没有「语义正确」保障。
# 本段如实报出这个差额（advisory,不判红）—— 补断言是**增量工作**,不该阻断 CI。
# ⚠️ 刻意**不**自动生成断言:断言的 `kw` 是**人工判断**（「该节应当讲什么」）,
#    自动生成只能照抄标题 = 恒真 = 零信息（且照抄笔误文档会精确复刻原始事故）。
# 匹配用 **file + sec 精确** —— 登记 `§5` **不**覆盖 `§5.1`(子节标题是另一回事)。
# ⚠️ 注册表**预索引**一次（键 `file|sec`）。曾经的写法是「每条引用 × 每条登记」逐对
#    重读 TSV + 2 次命令替换（`tr`/`sed`）⇒ 483 × 42 ≈ 2 万对、约 8 万次 fork，
#    实测 > 300s 未完（闸实质失效:超时 = 无结论）。预索引后为纯内存查表，语义相同。
declare -A REG_SEC_INDEX=()
while IFS=$'\t' read -r r_root r_file r_sec _ _ _; do
  case "$r_root" in \#*|"") continue ;; esac
  r_file="$(printf '%s' "$r_file" | tr -s '[:space:]' ' ' | sed 's/^ //; s/ $//')"
  r_sec="$(printf '%s' "$r_sec" | tr -s '[:space:]' ' ' | sed 's/^ //; s/ $//')"
  REG_SEC_INDEX["$r_file|$r_sec"]=1
done < "$REGISTRY"
UNASSERTED=(); N_HAVE_ASSERT=0
for entry in "${DETECTED[@]}"; do
  IFS='|' read -r e_root e_file e_sec e_doc _ _ <<< "$entry"
  [ "$e_root" = "local" ] && [ "$e_file" = "$e_doc" ] && continue
  if [ -n "${REG_SEC_INDEX["$e_file|$e_sec"]+x}" ]; then N_HAVE_ASSERT=$((N_HAVE_ASSERT + 1))
  else UNASSERTED+=("$(basename "$e_file") §$e_sec"); fi
done
N_DISTINCT=$(printf '%s\n' "${UNASSERTED[@]:-}" | sort -u | grep -c . || true)
echo "  外部引用 $(( ${#DETECTED[@]} )) 处 → 有「语义正确」保障 $N_HAVE_ASSERT 处 / 仅「存在性」保障 ${#UNASSERTED[@]} 处"
if [ "${#UNASSERTED[@]}" -eq 0 ]; then
  pass "全部自动检测到的引用都有语义断言（最强保障）"
else
  warn "出现 ${#UNASSERTED[@]} 处未断言引用（涉及 $N_DISTINCT 个不同的 文件§节）—— 前 6 个:"
  printf '      %s\n' "${UNASSERTED[@]}" | sort -u | head -6
  [ "$N_DISTINCT" -gt 6 ] && echo "      …（其余 $((N_DISTINCT - 6)) 个组合略；补断言见 cep_doc_ref_registry.tsv）"
fi

echo ""
# ── 跨仓「待建产物」豁免（per VIRTUAL_PATHS 同构；2026-11-19）──
#   对方仓**尚未创建**的目标产物（被引用为交付物）⇒ 引用必然「不存在」⇒ 需登记处。
CROSSREPO_VIRTUAL_PATHS=(
  "docs/microarchitecture/pcie-endpoint.md"  # **待建产物**(2026-11-19,per 台账 Entry #497 · ADR-DGPU-15 §D3):ArchForge 侧「EP 键面契约」的交付物,由 backlog `cpptlm-ep-key-surface-reconciliation` 产出(待 planner 立项)⇒ 契约落地后应删除本条豁免
)

echo -e "${BLUE}[附] 跨仓 path 引用（ArchForge:）—— 对方仓缺席则 SKIP,不判红${NC}"
if [ -d "$ARCHFORGE" ]; then
  BAD_X=0; EMPTY_X=0
  for d in "${DOCS[@]}"; do
    [ -f "$d" ] || continue
    while IFS= read -r ref; do
      [ -z "$ref" ] && continue
      p="${ref#ArchForge:}"
      f="${p%%:*}"; ln="${p#*:}"
      [ "$ln" = "$f" ] && ln=""
      # 空前缀（如 `` `ArchForge:` 同上 **§6.0.1** ``）= 承接上文,非可判引用 → 只提示
      if [ -z "$f" ]; then EMPTY_X=$((EMPTY_X + 1)); continue; fi
      if [ ! -e "$ARCHFORGE/$f" ]; then
        # ── 跨仓「待建产物」豁免（2026-11-19，per 台账 Entry #497 · ADR-DGPU-15 §D3）──
        #   ArchForge 侧**尚未创建**的目标产物（例: EP 键面契约文档）⇒ 引用它必然「不存在」
        #   ⇒ 需与 VIRTUAL_PATHS 同构的登记处，否则「待建」永远判红。
        #   ⚠️ 新增条目必须写清理由；产物落地后应删除本条豁免。
        _cx_skip=0
        for _cvp in "${CROSSREPO_VIRTUAL_PATHS[@]}"; do
          [ "$_cvp" = "$f" ] && { _cx_skip=1; break; }
        done
        if [ "$_cx_skip" -eq 1 ]; then
          warn "$(basename "$d"): ArchForge 侧待建产物（已登记豁免）$f"
          continue
        fi
        fail "$(basename "$d"): ArchForge 侧文件不存在 $f"; BAD_X=$((BAD_X + 1)); continue
      fi
      if [ -n "$ln" ]; then
        total=$(wc -l < "$ARCHFORGE/$f")
        [ "$ln" -gt "$total" ] && { fail "$(basename "$d"): ArchForge:$f:$ln 越界（共 $total 行）"; BAD_X=$((BAD_X + 1)); }
      fi
    done < <(grep -oE '`ArchForge:[^`]*`' "$d" 2>/dev/null | tr -d '`' | sort -u)
  done
  [ "$BAD_X" -eq 0 ] && pass "跨仓引用全部可达（ArchForge 仓在位: $ARCHFORGE）"
  [ "$EMPTY_X" -gt 0 ] && warn "$EMPTY_X 处「ArchForge:」为承接上文的空前缀（非可判引用,已跳过）"
else
  warn "[SKIP] ArchForge 仓不在本环境（$ARCHFORGE）—— 跨仓引用与跨仓语义断言无法校验（非本仓缺陷）"
fi

echo ""
echo -e "${BLUE}[5/5] 台账内「07 号:N」行号锚点可达性（死目标登记表豁免）${NC}"
# 2026-11-10(per 台账 Entry #334 ⑤ + metis P1-7):
#   `07 号:N` **散文形态**不被 [2/4] 的 path:line 检查覆盖(extract_path_refs 只认
#   反引号包裹的真实路径)⇒ 台账锚点一旦悬空**无人发现**。
#   实测腐化证据:台账 obj:3918 与 docs/implementation/2026-10-22-cep-poc-spike-spec.md:226
#   都写「`07 号:684` = 📐 契约已定义,🛠️ 未实现」,而 684 实为「simulation_mode ✅ 已落地」
#   ⇒ **引用早已失效**。本检查 + 死目标登记表 = 重定向表的防腐蚀机制。
LEDGER=".rddf/roadmap/objectives/obj-cep-platform.md"
TRUTH7="docs/architecture/07-coherence-exploration-platform.md"
DEADTSV="$SCRIPT_DIR/cep_doc_ref_dead_anchors.tsv"
if [ ! -f "$LEDGER" ] || [ ! -f "$TRUTH7" ]; then
  warn "台账或 07 号 不存在 —— 本项 SKIP（不判红）"
elif [ ! -f "$DEADTSV" ]; then
  fail "死目标登记表缺失: $DEADTSV"
else
  TOTAL7=$(wc -l < "$TRUTH7")
  DEAD_N=0
  while IFS=$'\t' read -r _anch _dest; do
    case "$_anch" in ''|\#*|锚点) continue ;; esac
    DEAD_N=$((DEAD_N + 1))
  done < "$DEADTSV"
  ANCHORS=$(grep -oE '07 号[:：][0-9]+' "$LEDGER" 2>/dev/null | sed -E 's/.*[^0-9]//' | sort -un)
  ANCH_CNT=0; ANCH_OK=0; ANCH_DEAD=0; BAD_ANCHOR=0
  for a in $ANCHORS; do
    ANCH_CNT=$((ANCH_CNT + 1))
    if [ "$a" -le "$TOTAL7" ]; then ANCH_OK=$((ANCH_OK + 1)); continue; fi
    if grep -qE "^${a}[[:space:]]" "$DEADTSV"; then ANCH_DEAD=$((ANCH_DEAD + 1)); continue; fi
    fail "台账引用 07 号:$a 越界（共 $TOTAL7 行）且**不在**死目标登记表 $DEADTSV 中"
    BAD_ANCHOR=$((BAD_ANCHOR + 1))
  done
  [ "$BAD_ANCHOR" -eq 0 ] && pass "台账内 ${ANCH_CNT} 个「07 号:N」锚点全部可达（${ANCH_OK} 个行号有效 + ${ANCH_DEAD} 个死目标已登记豁免 / 登记表 ${DEAD_N} 条）"
fi

echo ""
echo "════════════════════════════════════════════════════════"
if [ "$FAILED" -eq 0 ]; then
  echo -e "${GREEN}✅ CEP 对外文档引用校验全部通过${NC}"
  exit 0
else
  echo -e "${RED}❌ CEP 对外文档引用校验发现 $FAILED 处问题${NC}"
  [ "$STRICT" = true ] && exit 1
  exit 0
fi
