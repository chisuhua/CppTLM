#!/usr/bin/env bash
# scripts/test/cep_decl_reverse_verify.sh
#   —— 证明 `cep_decl_alignment_check.sh` **有牙**的反向验证
#
# 背景(per 复核回执 §8.3 M-2):「声称有自动化、实则没有」是本仓已发生过的真实失败模式
#   —— 判据 C-4 长期标「✅ 可自动化」,而该检查器从未实现,中间态因此静默存在数周。
#   故本脚本做**破坏 → 必须报红 → 恢复 → 必须报绿**的闭环,并把结果作为台账 entry 的证据。
#
# 破坏对象分两类（2026-11-24 重构 · per 台账 Entry #543 ⑨ ⇒ **两侧都是副本 ⇒ 真实仓零写入**）:
#   · 本仓声明面（fabric.json + protocol_instances.json + 2 份 schema + perm_upgrades）
#     → 改**拷贝根**里的副本(检查器也在拷贝根内跑 ⇒ 它读到的就是副本)
#   · ArchForge 的声明文档 → **改副本**(ARCHFORGE_DIR 指向临时副本)
# ⇒ 本脚本**不再改写任何仓内文件** ⇒ 被 SIGKILL 打断也**零污染**(旧形态会留下变异态 ⇒ 后续 CEP 闸假红)
#
# 用法:
#   bash scripts/test/cep_decl_reverse_verify.sh
#   ARCHFORGE_DIR=/path/to/ArchForge bash scripts/test/cep_decl_reverse_verify.sh
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT" || exit 2

CHECK="scripts/test/cep_decl_alignment_check.sh"
FABRIC="include/tlm_legacy/cep/fabric.json"
# 本仓派生副本 —— ⑥ 的 ①（逐字段）与 ③（边表逐边）都拿它比对 ArchForge 声明
REPO_DECL="include/tlm_legacy/cep/protocol_instances.json"
# ⚠️ **2026-11-24 订正**（per 台账 Entry #543 ⑨）：本脚本**已注册进 ctest**
#    （其文件头原写「刻意不注册进 ctest」—— 与事实相反）。
#    且**已改为拷贝根形态**（2026-11-24）⇒ 本脚本**不再改写任何仓内文件**
#    ⇒ 「临时改写 ⇒ 读者读到中间态 ⇒ 假红」这一类风险**已消除**。
TMP="${TMPDIR:-/tmp/opencode}/cep_decl_reverse_verify.$$"
REAL_AF="${ARCHFORGE_DIR:-/workspace/main/ArchForge}"

# ⚠️ 2026-11-24（per 台账 Entry #543 ⑨ 附带发现）：备份改用**内存**（base64）⇒
#    不依赖临时目录存活 ⇒ 临时目录被清 / 进程被打断时**仍可还原** ⇒ 冻结件不再残留变异态。
#    旧实现用 "[ -f <.bak> ] && cp" ⇒ 备份文件不在时**静默跳过** ⇒ 留下污染且无告警。
FABRIC_B64=""
REPO_DECL_B64=""
FABRIC_SHA=""
REPO_DECL_SHA=""

cleanup() {
    rm -rf "$TMP"
    # ⚠️ **零写入自证**：真实仓的两个声明面必须与运行前**逐字节一致**
    #    （本闸只改拷贝根 ⇒ 正常路径必然一致；不一致 ⇒ 响亮报错而非静默）
    if [ -n "$FABRIC_SHA" ]; then
        _fs="$(sha256sum "$FABRIC" | cut -d' ' -f1)"
        if [ "$_fs" != "$FABRIC_SHA" ]; then
            echo "✗ 零写入自证失败:$FABRIC 与运行前 hash 不一致 —— 须手动 git checkout -- $FABRIC"
        fi
    fi
    if [ -n "$REPO_DECL_SHA" ]; then
        _ds="$(sha256sum "$REPO_DECL" | cut -d' ' -f1)"
        if [ "$_ds" != "$REPO_DECL_SHA" ]; then
            echo "✗ 零写入自证失败:$REPO_DECL 与运行前 hash 不一致 —— 须手动 git checkout -- $REPO_DECL"
        fi
    fi
    return 0
}
trap cleanup EXIT

rm -rf "$TMP"; mkdir -p "$TMP/docs/architecture"
cp "$REAL_AF/docs/architecture/32-cep-based-coherence-architecture.md" "$TMP/docs/architecture/"
cp "$REAL_AF/docs/architecture/22-nsa-fabric-address-spec.md" "$TMP/docs/architecture/"
DECL="$TMP/docs/architecture/32-cep-based-coherence-architecture.md"
# ── 拷贝根（本仓侧声明面 + 检查器脚本）⇒ **真实仓零写入** ─────────────────
# ⚠️ 2026-11-24（per 台账 Entry #543 ⑨）：本闸原形态**改写真实仓内** fabric.json /
#    protocol_instances.json 再靠 trap 还原 ⇒ ① 被 SIGKILL 打断 ⇒ 冻结件残留变异态
#    ⇒ 之后冻结闸 + 多个 CEP 闸假红（2026-11-24 实测命中）；② 与其它改写同一文件的闸
#    存在还原竞态。⇒ 新形态：**改副本**（检查器也在拷贝根内跑 ⇒ 它读到的就是副本）。
CP_ROOT="$TMP/root"
mkdir -p "$CP_ROOT/scripts/test" "$CP_ROOT/include/tlm_legacy/cep"
cp "$CHECK" "$CP_ROOT/scripts/test/"
for _f in include/tlm_legacy/cep/fabric.json \
          include/tlm_legacy/cep/protocol_instances.json \
          include/tlm_legacy/cep/protocol_instance.schema.json \
          include/tlm_legacy/cep/fabric.schema.json \
          include/tlm_legacy/cep/perm_upgrades.json \
          include/tlm_legacy/cep/perm_upgrades.schema.json; do
    cp "$_f" "$CP_ROOT/$_f"
done
CP_FABRIC="$CP_ROOT/include/tlm_legacy/cep/fabric.json"
CP_REPO_DECL="$CP_ROOT/include/tlm_legacy/cep/protocol_instances.json"
FABRIC_SHA="$(sha256sum "$FABRIC" | cut -d' ' -f1)"
REPO_DECL_SHA="$(sha256sum "$REPO_DECL" | cut -d' ' -f1)"

pass=0; fail=0
run() {  # run <label> <expect: RED|GREEN> <archforge_dir>
    local out rc color
    # 在**拷贝根**内跑检查器（它按自身位置解析 ROOT ⇒ 读到的就是拷贝根里的副本）
    out="$(cd "$CP_ROOT" && ARCHFORGE_DIR="$3" bash scripts/test/cep_decl_alignment_check.sh 2>&1)"; rc=$?
    if [ $rc -ne 0 ]; then color="RED"; else color="GREEN"; fi
    if { [ "$2" = "RED" ] && [ "$color" = "RED" ]; } ||
       { [ "$2" = "GREEN" ] && [ "$color" = "GREEN" ]; }; then
        echo "  ✓ $1 → $color(期望 $2)"; pass=$((pass+1))
    else
        echo "  ✗ $1 → $color(期望 $2) —— **反向验证失败**"; fail=$((fail+1))
        echo "$out" | sed 's/^/      /' | head -14
    fi
}
edit_decl() {  # edit_decl <python 表达式片段>(text / re 已在作用域内)
    python3 - "$DECL" "$1" << 'PYEOF'
import re, sys
path, expr = sys.argv[1], sys.argv[2]
text = open(path, encoding="utf-8").read()
text = eval(expr, {"text": text, "re": re})
open(path, "w", encoding="utf-8").write(text)
PYEOF
}
restore_decl() { cp "$REAL_AF/docs/architecture/32-cep-based-coherence-architecture.md" "$DECL"; }
# 还原：**从真实仓（始终只读）拷回拷贝根** ⇒ 真实仓无需还原（零写入）
restore_fabric() { cp "$FABRIC" "$CP_FABRIC"; }
restore_repo_decl() { cp "$REPO_DECL" "$CP_REPO_DECL"; }

echo "═══ 反向验证基线 ═══"
run "基线(未破坏)" GREEN "$REAL_AF"

echo ""
echo "═══ 破坏 1:fabric.json 的 compute_noc.vc_count 4→2(槽位上界)═══"
python3 -c "
import json
p='$CP_FABRIC'; d=json.load(open(p))
d['networks']['compute_noc']['vc_count']=2
json.dump(d,open(p,'w'),ensure_ascii=False,indent=2)"
run "fabric vc_count 4→2" RED "$REAL_AF"
restore_fabric

echo ""
echo "═══ 破坏 2:fabric.json 增 ArchForge 清单外的网络 nsa_switch(反向比对)═══"
python3 -c "
import json
p='$CP_FABRIC'; d=json.load(open(p))
d['networks']['nsa_switch']={'vc_count':4}
json.dump(d,open(p,'w'),ensure_ascii=False,indent=2)"
run "fabric 增未锁定网络" RED "$REAL_AF"
restore_fabric

echo ""
echo "═══ 破坏 3:声明的 vc_binding vc_id 3→9(越界,schema maximum 3)═══"
edit_decl "text.replace('\"response\": 3, \"snoop_resp\": 3', '\"response\": 9, \"snoop_resp\": 3')"
run "vc_id 3→9" RED "$TMP"
restore_decl

echo ""
echo "═══ 破坏 4:声明的 ordering_assumption 删掉 ualink_fabric(键对称性)═══"
edit_decl "re.sub(r'\n\s*\"ualink_fabric\": \{\n\s*\"0\": \"unordered\",\n\s*\"1\": \"unordered\",\n\s*\"2\": \"unordered\",\n\s*\"3\": \"p2p_ordered\"\n\s*\}', '', text, count=1)"
run "ordering_assumption 少一个网络" RED "$TMP"
restore_decl

echo ""
echo "═══ 破坏 5:声明的 vc_binding 消息类写成 forward_data(6 类词表)═══"
edit_decl "text.replace('\"query\": 2,', '\"forward_data\": 2,')"
run "消息类 forward_data" RED "$TMP"
restore_decl

echo ""
echo "═══ 破坏 6:声明的 ordering_assumption 内层 key 非 vc_id ═══"
edit_decl "text.replace('\"0\": \"unordered\",', '\"high_pri\": \"unordered\",', 1)"
run "内层 key = high_pri" RED "$TMP"
restore_decl

echo ""
echo "═══ 破坏 7:声明的 family 改成非法值(13 个 required 属性的枚举校验)═══"
edit_decl "text.replace('\"family\": \"industrial\"', '\"family\": \"TOTALLY-BOGUS\"', 1)"
run "family 非法枚举值" RED "$TMP"
restore_decl

echo ""
echo "═══ 破坏 8:声明的 JSON 非法(解析失败必须报红,不得静默丢弃)═══"
edit_decl "text.replace('\"id\": \"moesi_gpu\",', '\"id\": \"moesi_gpu\",,', 1)"
run "声明 JSON 非法" RED "$TMP"
restore_decl

echo ""
echo "═══ 破坏 9:ArchForge 权威网络清单文件缺失(反向守卫不得静默关闭)═══"
cp "$TMP/docs/architecture/22-nsa-fabric-address-spec.md" "$TMP/22-nsa.bak"
rm -f "$TMP/docs/architecture/22-nsa-fabric-address-spec.md"
run "22-nsa 缺失" RED "$TMP"
cp "$TMP/22-nsa.bak" "$TMP/docs/architecture/22-nsa-fabric-address-spec.md"

echo ""
echo "═══ 破坏 10:ArchForge §6.0.3 边端点 VC1→VC3 改 VC1→VC2(边表**内容**漂移)═══"
# Entry #65:⑥ 此前只校验「二元组形状 + 端点已绑定 + 无环」⇒ 改一条边的端点后三项仍全绿,
#   边表内容漂移仓内无法检出。此 fixture 把「逐边相等」钉成回归保护。
edit_decl "text.replace('VC1→VC3', 'VC1→VC2', 1)"
run "§6.0.3 边端点 VC1→VC3 ⇒ VC1→VC2" RED "$TMP"
restore_decl

echo ""
echo "═══ 破坏 11:ArchForge §6.0.3 整节删除(权威源不可解析 = 守卫失效)═══"
edit_decl "re.sub(r'#{3,4}\s*6\.0\.3\b.*?(?=\n#{2,4}\s|\Z)', '', text, count=1, flags=re.S)"
run "§6.0.3 整节删除" RED "$TMP"
restore_decl

echo ""
echo "═══ 破坏 12:本仓副本 atomic.supported  false→0(嵌套 bool→int 类型漂移)═══"
# Python 里 0 == False,且该等价在嵌套 dict 内部同样成立 ⇒ 裸 `!=` 会静默放行。
# 若有人把 `strict_equal()` 改回 `!=`,本条会变 GREEN ⇒ 本 fixture 即回归保护。
python3 -c "
import json
p='$CP_REPO_DECL'; d=json.load(open(p))
d['instances'][0]['atomic']['supported']=0
json.dump(d,open(p,'w'),ensure_ascii=False,indent=2)"
run "副本 atomic.supported false→0" RED "$REAL_AF"
restore_repo_decl

echo ""
echo "═══ 破坏 13:本仓副本 compute_noc 边表多一条边 VC2→VC0(自行发明)═══"
# 反向方向:本条证明「多边」也会报红,而非只有「缺边」。
python3 -c "
import json
p='$CP_REPO_DECL'; d=json.load(open(p))
d['channel_dependency_edges']['per_network']['compute_noc'].append([2,0])
json.dump(d,open(p,'w'),ensure_ascii=False,indent=2)"
run "副本侧多一条边" RED "$REAL_AF"
restore_repo_decl

echo ""
echo "═══ 破坏 14:本仓副本的 12 个非 status 键**穷举**(⑥ 收窄守卫不得无牙)═══"
# `status` 是**本仓权威字段**(「本仓是否已实现」,非 ArchForge 镜像面)⇒ ⑥ 的逐字段
# 比对**跳过**该键、其余 **12** 键仍严格相等(per `cpptlm-cep-moesi-gpu-adapter`
# design `D-ζ`)。收窄守卫 ⇒ 必须有**穷举**反向 fixture:12 个键**逐个**改坏 ⇒ 每次
# 都必须报红**且报出该键名**(漏一个键 ⇒ 该键的镜像漂移无 fixture 钉住)。
# 穷举清单 = `protocol_instance.schema.json` 的 `required` 去掉 `status`。
# **归因**:只有 ⑥ 读本仓副本(`protocol_instances.json`)—— ①~⑤ 读的是 **ArchForge
# 声明**与本仓 `fabric.json` ⇒ 副本被改 ⇒ 闸红 ⇒ 归因于 ⑥。变异**保结构**(只改叶子
# 值)⇒ 闸报出的是「漂移」而不是崩溃。
for key in id family adapter protocol_version flow_support perm atomic consistency_labels \
           ordering_assumption vc_binding sharer_tracker combination_capabilities; do
    python3 -c "
import json, sys
key = sys.argv[1]
p = '$CP_REPO_DECL'
d = json.load(open(p))
inst = d['instances'][0]          # moesi_gpu

def newval(x):
    if isinstance(x, bool): return not x
    if isinstance(x, int):  return x + 1
    if isinstance(x, str):  return x + '-MUT'
    return 'MUT'

def mutate(node):
    # 保结构的叶子级变异:递归到第一个叶子改其值(不改形状 ⇒ 闸报「漂移」而非崩溃)
    if isinstance(node, dict):
        if not node: return node
        k = sorted(node.keys())[0]
        v = node[k]
        node[k] = mutate(v) if isinstance(v, (dict, list)) else newval(v)
        return node
    if isinstance(node, list):
        if not node: return node
        v = node[0]
        node[0] = mutate(v) if isinstance(v, (dict, list)) else newval(v)
        return node
    return newval(node)          # 标量键(id / family / adapter …)也必须被改坏

inst[key] = mutate(inst[key])
json.dump(d, open(p, 'w'), ensure_ascii=False, indent=2)" "$key"
    run "副本 $key 改坏" RED "$REAL_AF"
    restore_repo_decl
done

echo ""
echo "═══ 破坏 15:本仓副本 status 改坏(**正控** —— ⑥ 跳过 status ⇒ 必须仍绿)═══"
# 反向 fixture 的**正控**:若 ⑥ 的收窄被误改成「整条 ⑥ 都不比对」,本条仍绿 ⇒ 收窄
# 退化为「无牙」而无人察觉;若被误改成「跳过所有键」,破坏 14 会红 ⇒ 两端都被钉住。
python3 -c "
import json
p='$CP_REPO_DECL'; d=json.load(open(p))
d['instances'][0]['status']='excluded'
json.dump(d,open(p,'w'),ensure_ascii=False,indent=2)"
run "副本 status → excluded(status 是本仓权威字段 ⇒ 不参与镜像比对)" GREEN "$REAL_AF"
restore_repo_decl

echo ""
echo "═══ 破坏 16:本仓副本加一个**未登记**的额外实例(⑥ 收窄不得无牙)═══"
# `ADR-CEP-12 §11` 的实例级权威分区:本仓域实例须**显式登记**进
# `repo_owned_instance_ids[]`;未登记的额外实例 ⇒ 仍报红(否则「收窄」退化为
# 「任何实例都可混入副本」⇒ 镜像守卫被架空)。
python3 -c "
import json
p='$CP_REPO_DECL'; d=json.load(open(p))
d['instances'].append(json.loads(json.dumps(d['instances'][0])))
d['instances'][-1]['id']='unregistered_extra'
json.dump(d,open(p,'w'),ensure_ascii=False,indent=2)"
run "副本加未登记的额外实例" RED "$REAL_AF"
restore_repo_decl

echo ""
echo "═══ 破坏 17:本仓域实例违反 schema(① 扩面不得无牙)═══"
# ①~⑤ 的**扩面**:本仓域实例(`chi_rnf`)同样接受 ① schema / ② vc_count /
# ③ ordering ⊆ vc_binding / ④ 词表 / ⑤ 网络集校验 ⇒ 改坏它的 `vc_binding`
# 消息类(越出 6 类词表)⇒ 必须报红(若扩面失效 ⇒ 本仓域实例成为「schema 盲区」)。
python3 -c "
import json
p='$CP_REPO_DECL'; d=json.load(open(p))
for inst in d['instances']:
    if inst.get('id')=='chi_rnf':
        inst['vc_binding']['compute_noc']['bogus_class']=0
json.dump(d,open(p,'w'),ensure_ascii=False,indent=2)"
run "本仓域实例的 vc_binding 消息类越出 6 类词表" RED "$REAL_AF"
restore_repo_decl

echo ""
echo '═══ 破坏 18:`repo_owned_instance_ids` 与 ArchForge 声明**撞名**(权威迁移闸)═══'
# 本仓**不得**接管 ArchForge 的实例(那是 ArchForge 侧撤回声明的动作)⇒ 撞名 ⇒ 报红。
python3 -c "
import json
p='$CP_REPO_DECL'; d=json.load(open(p))
d['repo_owned_instance_ids']=['moesi_gpu']
json.dump(d,open(p,'w'),ensure_ascii=False,indent=2)"
run "repo_owned_instance_ids 登记 ArchForge 已声明的 id(撞名)" RED "$REAL_AF"
restore_repo_decl

echo ""
echo '═══ 破坏 19:`repo_owned_instance_ids` 登记不存在的实例(登记键自身须有牙)═══'
# 登记键写错 id ⇒ 登记**静默失效**(本仓域实例退化为「未登记」⇒ 但那也报红;
# 本条钉住「登记键本身」的完整性 ⇒ 不得指向不存在的实例)。
python3 -c "
import json
p='$CP_REPO_DECL'; d=json.load(open(p))
d['repo_owned_instance_ids']=['typo_nonexistent_id']
json.dump(d,open(p,'w'),ensure_ascii=False,indent=2)"
run "repo_owned_instance_ids 登记不存在的实例" RED "$REAL_AF"
restore_repo_decl

echo ""
echo '═══ 破坏 20:本仓域实例的 `status` 改坏(**正控** —— ⑥ 跳过 status)═══'
# 与破坏 15 同款正控,但作用于**本仓域实例**(证明 ⑥ 的 status 豁免对两个域一致生效)。
python3 -c "
import json
p='$CP_REPO_DECL'; d=json.load(open(p))
for inst in d['instances']:
    if inst.get('id')=='chi_rnf':
        inst['status']='excluded'
json.dump(d,open(p,'w'),ensure_ascii=False,indent=2)"
run "本仓域实例 status → excluded(status 是本仓权威字段 ⇒ 不参与镜像比对)" GREEN "$REAL_AF"
restore_repo_decl

echo ""
echo '═══ 破坏 21:权威迁移的 `reason` 置空 ⇒ 迁移登记必红(per ADR-CEP-12 §13 判据 ②)═══'
# 迁移**必须**写明理由 —— 否则「随手接管 ArchForge 的实例」无痕(跨仓义务被稀释)
python3 -c "
import json
p='$CP_REPO_DECL'; d=json.load(open(p))
d['authority_migrations']=[{'instance_id':'mesif','reason':'合成(毒化用)','ledger_entry':'Entry #SYNTH','archforge_snapshot':'ArchForge 32 号:529(合成)'}]
d['authority_migrations'][0]['reason']=''
json.dump(d,open(p,'w'),ensure_ascii=False,indent=2)"
run "权威迁移的 reason 置空" RED "$REAL_AF"
restore_repo_decl

echo ""
echo "═══ 破坏 22:权威迁移登记不存在的实例 id ⇒ 必红(判据 ①)═══"
python3 -c "
import json
p='$CP_REPO_DECL'; d=json.load(open(p))
d['authority_migrations']=[{'instance_id':'mesif','reason':'合成(毒化用)','ledger_entry':'Entry #SYNTH','archforge_snapshot':'ArchForge 32 号:529(合成)'}]
d['authority_migrations'][0]['instance_id']='typo_nonexistent'
json.dump(d,open(p,'w'),ensure_ascii=False,indent=2)"
run "权威迁移登记不存在的实例 id" RED "$REAL_AF"
restore_repo_decl

echo ""
echo '═══ 破坏 23:同一 id 同时在 `repo_owned_instance_ids[]` 与 `authority_migrations[]` ⇒ 必红(判据 ⑤)═══'
python3 -c "
import json
p='$CP_REPO_DECL'; d=json.load(open(p))
d['authority_migrations']=[{'instance_id':'mesif','reason':'合成(毒化用)','ledger_entry':'Entry #SYNTH','archforge_snapshot':'ArchForge 32 号:529(合成)'}]
d['repo_owned_instance_ids']=d.get('repo_owned_instance_ids',[])+['mesif']
json.dump(d,open(p,'w'),ensure_ascii=False,indent=2)"
run "同一 id 同时出现在两个名单(权威归属二义)" RED "$REAL_AF"
restore_repo_decl

echo ""
echo '═══ 破坏 24:权威迁移缺 `ledger_entry` ⇒ 必红(判据 ③)═══'
python3 -c "
import json
p='$CP_REPO_DECL'; d=json.load(open(p))
d['authority_migrations']=[{'instance_id':'mesif','reason':'合成(毒化用)','ledger_entry':'Entry #SYNTH','archforge_snapshot':'ArchForge 32 号:529(合成)'}]
d['authority_migrations'][0]['ledger_entry']=''
json.dump(d,open(p,'w'),ensure_ascii=False,indent=2)"
run "权威迁移缺 ledger_entry(台账锚)" RED "$REAL_AF"
restore_repo_decl

echo ""
echo '═══ 破坏 25:未登记迁移的 `repo_owned` id 与 ArchForge 撞名 ⇒ 必红(权威迁移闸)═══'
python3 -c "
import json
p='$CP_REPO_DECL'; d=json.load(open(p))
d['repo_owned_instance_ids']=['mesif']   # 撞名且**未**登记迁移
d['authority_migrations']=[]              # ⇒ 迁移名单为空 ⇒ 闸必须 fire
json.dump(d,open(p,'w'),ensure_ascii=False,indent=2)"
run "repo_owned 撞名且未登记迁移" RED "$REAL_AF"
restore_repo_decl

echo ""
echo '═══ 破坏 26:权威迁移的 `archforge_snapshot` 置空 ⇒ 必红(判据 ④)═══'
python3 -c "
import json
p='$CP_REPO_DECL'; d=json.load(open(p))
d['authority_migrations']=[{'instance_id':'mesif','reason':'合成(毒化用)','ledger_entry':'Entry #SYNTH','archforge_snapshot':'ArchForge 32 号:529(合成)'}]
d['authority_migrations'][0]['archforge_snapshot']=''
json.dump(d,open(p,'w'),ensure_ascii=False,indent=2)"
run "权威迁移缺 archforge_snapshot(原声明锚)" RED "$REAL_AF"
restore_repo_decl

echo ""
echo "═══ 恢复后复验 ═══"
run "本仓 + 真仓 全恢复" GREEN "$REAL_AF"
run "副本 全恢复" GREEN "$TMP"

echo ""
echo "══════════════════════════════════════"
echo "反向验证:${pass} 条通过 / ${fail} 条失败"
[ "$fail" -eq 0 ] || exit 1
