#!/usr/bin/env bash
# scripts/test/cep_decl_alignment_check.sh
#   —— CEP 协议实例声明 ↔ 本仓 schema / fabric 的**对齐检查**(放行判据 C-4 的机器化)
#
# 背景(per docs/implementation/2026-10-21-cep-archforge-interface-alignment.md §6 C-4):
#   ArchForge 侧交付了协议实例声明(`32-cep-based-coherence-architecture.md` §6.1 / §6.2),
#   声明的结构由**本仓** `protocol_instance.schema.json` 约束。声明与 schema 任一侧漂移,
#   都必须**报红**而不是静默 —— 否则 C-4 就是一条「声称可自动化却无自动化」的判据。
#
# 本检查做 6 件事(逐项独立报红/报绿):
#   ① 声明 ↔ 本仓 schema(**全 13 个 required 顶层属性**,用 jsonschema 校验)
#   ② vc_id < fabric 的 vc_count + 逐网络键对称 + ordering 内层 key 的 int() 解析
#   ③ ordering_assumption[n] 的每个 vc_id ∈ vc_binding[n].values()
#   ④ vc_binding[n] 的每个消息类 ∈ 6 类规范词表
#   ⑤ network ⊆ fabric = ArchForge 已锁定网络集 + vc_count 与 ArchForge 清单一致(**双向**)
#   ⑥ 本仓 `include/tlm_legacy/cep/protocol_instances.json` 是 ArchForge 声明的**逐字段派生副本**
#      + 声明边表的端点必须落在该网络的 `vc_binding` 里(镜像漂移 ⇒ 报红)
#
# ⚠️ **依赖 `jsonschema`** —— 刻意**不降级运行**:
#   ① 的「13 个 required 属性全覆盖」用通用校验器实现才可靠;手写子集会让 11 个字段零校验。
#   ②~⑤ 是 JSON Schema **表达不了**的语义规则(per-network 槽位上界 / 包含关系 / 双向漂移),
#   故仍手写。
#   缺依赖时本脚本**报错退出(exit 2)**,不静默跳过 —— 一个会降级的闸门等于没有闸门。
#   CI 安装:.github/workflows/ci.yml 的 pip 行已含 `jsonschema`。
#
# ⚠️ **ArchForge 仓不在本仓环境时** → 检查**优雅跳过**(打印 `[SKIP]`,退出 0):
#    跨仓路径是外部条件,缺失不是本仓的缺陷。
#    但「跳过」与「跑过」必须可区分 —— 故首行显式标 `[SKIP]` / `[RUN]`。
#
# 用法:
#   bash scripts/test/cep_decl_alignment_check.sh
#   ARCHFORGE_DIR=/path/to/ArchForge bash scripts/test/cep_decl_alignment_check.sh
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT" || exit 2

ARCHFORGE="${ARCHFORGE_DIR:-/workspace/main/ArchForge}"

if [ ! -d "$ARCHFORGE" ]; then
  echo "  · [SKIP] ArchForge 仓不在本环境($ARCHFORGE)—— 跨仓声明对齐无法在本仓校验"
  echo "    (设置 ARCHFORGE_DIR=<路径> 可启用)"
  exit 0
fi

python3 - "$ROOT" "$ARCHFORGE" << 'PYEOF'
import json, os, re, sys

root, archforge = sys.argv[1], sys.argv[2]

DECL_REL = "docs/architecture/32-cep-based-coherence-architecture.md"
SCHEMA_REL = "include/tlm_legacy/cep/protocol_instance.schema.json"
FABRIC_SCHEMA_REL = "include/tlm_legacy/cep/fabric.schema.json"
FABRIC_REL = "include/tlm_legacy/cep/fabric.json"
NS_REL = "docs/architecture/22-nsa-fabric-address-spec.md"
REPO_DECL_REL = "include/tlm_legacy/cep/protocol_instances.json"
# §6.0.3 通道依赖边的权威表(与 DECL_REL 同文件,不同节)
AF_EDGES_SECTION = r"#{3,4}\s*6\.0\.3\b"

# 规范消息类词表(per ArchForge 32 号 §6.0.1,6 类;排除 CATEGORY_CREDIT / forward_data /
# snoop_completion_ack —— 后两者是已有槽位的承载实例,不单列)
MSG_CLASSES = {"request", "response", "snoop", "snoop_resp", "atomic", "query"}

errors = []  # (检查编号, 明细)


def err(chk, detail):
    errors.append((chk, detail))


def strict_equal(a, b):
    """JSON 值的**类型严格**相等(递归)。

    Python 里 `0 == False`、`1 == True`、`1 == 1.0`,裸 `!=` 会让 bool/int/float
    的类型漂移静默通过;且这种等价在**嵌套 dict/list 内部同样成立**
    (`{"supported": 0} == {"supported": False}` 为 True)⇒ 必须递归,不能只比顶层类型。
    """
    if type(a) is not type(b):
        return False
    if isinstance(a, dict):
        return set(a) == set(b) and all(strict_equal(a[k], b[k]) for k in a)
    if isinstance(a, list):
        return len(a) == len(b) and all(strict_equal(x, y) for x, y in zip(a, b))
    return a == b


# 「键不存在」与「键存在但值为 JSON null」必须可区分(`None == None` 会让两者相等)
_MISSING = object()


def read_json(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


# ── 依赖:jsonschema(缺则报错,不降级) ──
try:
    import jsonschema
except ImportError:
    print("  ✗ [RUN] 缺少 python 依赖 'jsonschema' —— 判据 C-4 的机器化**无法降级运行**")
    print("    · 安装: python3 -m pip install jsonschema")
    print("    · CI: .github/workflows/ci.yml 的 pip 安装行应含 jsonschema")
    sys.exit(2)

# ── 载入本仓 schema / fabric ──
schema = read_json(os.path.join(root, SCHEMA_REL))
fabric_schema = read_json(os.path.join(root, FABRIC_SCHEMA_REL))
fabric = read_json(os.path.join(root, FABRIC_REL))
networks = fabric.get("networks", {})

# schema 必须是 **per-network 嵌套形态** —— 否则本检查器的语义层假设不成立
props = schema.get("properties", {})
for fld in ("ordering_assumption", "vc_binding"):
    ap = props.get(fld, {}).get("additionalProperties", {})
    if ap.get("type") != "object":
        print(f"  ✗ [RUN] 本仓 schema 的 `{fld}` 不是 per-network 嵌套形态"
              f"(additionalProperties.type = {ap.get('type')!r})")
        print("    · 本检查器按 per-network 语义实现;schema 若退回扁平形态,检查器**不适用**")
        sys.exit(2)

# fabric 实例必须符合它自己的 schema
fab_errs = list(jsonschema.Draft202012Validator(fabric_schema).iter_errors(fabric))
if fab_errs:
    for e in fab_errs:
        err(5, f"[fabric 实例 ↔ fabric schema] {'/'.join(str(p) for p in e.path)}: {e.message}")

# ── 提取 ArchForge 的协议实例声明 ──
decl_path = os.path.join(archforge, DECL_REL)
if not os.path.exists(decl_path):
    print(f"  ✗ [RUN] 找不到 ArchForge 声明文档: {DECL_REL}")
    sys.exit(1)

text = open(decl_path, encoding="utf-8").read()
blocks = re.findall(r"```json\s*(\{.*?\})\s*```", text, re.S)

declarations = []
parse_failures = 0
for i, b in enumerate(blocks):
    try:
        obj = json.loads(b)
    except Exception as exc:
        # ⚠️ **不静默丢弃** —— 一份解析失败的声明 = 一份未被校验的声明 = 闸门失效
        parse_failures += 1
        err(1, f"第 {i + 1} 个 ```json fence **JSON 解析失败**:{exc}")
        continue
    if isinstance(obj, dict) and "ordering_assumption" in obj and "vc_binding" in obj:
        declarations.append(obj)

if parse_failures:
    print(f"  ✗ [RUN] ArchForge 声明块解析失败 {parse_failures} 份 —— "
          f"**未被校验的声明等于没有闸门**")
    for chk, detail in errors:
        print(f"    · {detail}")
    sys.exit(1)

if not declarations:
    print(f"  ✗ [RUN] 未从 ArchForge 声明文档提取到任何协议实例声明"
          f"(json fence 总数 {len(blocks)})")
    print(f"    · 来源: {decl_path}")
    sys.exit(1)

ids = [d.get("id", "<无 id>") for d in declarations]
dup = sorted({i for i in ids if ids.count(i) > 1})
if dup:
    err(1, f"协议实例 id 重复:{dup}")

# ══════════════════════════════════════════════════════════════════════════
# ─────────────────────────────────────────────────────────────────────────
# 权威分区(per `ADR-CEP-12 §11` 的**实例级权威分区**)
# ─────────────────────────────────────────────────────────────────────────
# `protocol_instances.json` 承载**两类**协议实例:
#   · **镜像域实例** = ArchForge 32 号 §6.1/§6.2 声明者(权威 = ArchForge,逐字段镜像)
#   · **本仓域实例** = 本仓自有口径者(权威 = 本仓,如 `chi_rnf` —— ArchForge 未声明该协议)
# 分区由**顶层 `repo_owned_instance_ids[]`** 显式登记(不靠推断)。
#
# ⚠️ 2026-10-29(Entry #96,per `ADR-CEP-12 §13`):本仓域再分**两个子类** ——
#   · **本仓自有** = `repo_owned_instance_ids[]`(ArchForge **未**声明该协议)
#   · **权威迁移** = `authority_migrations[]`(ArchForge **曾**声明、权威**已迁到**本仓)
# 二者的**⑥ 镜像义务**相同(都跳过逐字段比对)、**①~⑤ 校验义务**也相同(都覆盖);
# 但**跨仓义务**不同(迁移者有**追认债**)⇒ 必须**分名单登记 + 理由必填**(否则「随手接管」无痕)。
#
# ⇒ ①~⑤ 的**语义校验对象** = 镜像域实例 ∪ 本仓域实例(**扩面** —— 增加受检对象,
#   不是减少约束;否则本仓域实例将不受 schema / vc_count / 词表 / 网络集校验
#   ⇒ 传递性信任断裂 ⇒ 改造只放松不加强,背离本裁决的意图)。
# ⇒ ⑥ 的**镜像比对**只覆盖 `ArchForge ids ∩ repo ids`(**收窄** —— 收窄的是**镜像义务**,
#   不是**校验义务**)。
REPO_DECL_PATH = os.path.join(root, REPO_DECL_REL)
repo_doc = {}
repo_insts = {}
repo_edges = {}
repo_owned_ids = []
if not os.path.exists(REPO_DECL_PATH):
    err(6, f"本仓派生副本缺失:{REPO_DECL_REL}")
else:
    try:
        repo_doc = read_json(REPO_DECL_PATH)
    except Exception as exc:
        err(6, f"本仓派生副本 JSON 解析失败:{exc}")
        repo_doc = {}
    repo_insts = {d.get("id"): d for d in repo_doc.get("instances", []) if isinstance(d, dict)}
    repo_edges = (repo_doc.get("channel_dependency_edges") or {}).get("per_network") or {}
    _owned = repo_doc.get("repo_owned_instance_ids") or []
    if not isinstance(_owned, list):
        err(6, f"`repo_owned_instance_ids` 必须是数组(实际为 {type(_owned).__name__})")
        _owned = []
    repo_owned_ids = [x for x in _owned if isinstance(x, str)]

    # 登记 id 必须**真实存在于** instances[] —— 否则登记键自身失效(拼写错误 ⇒ 静默失守)
    for oid in repo_owned_ids:
        if oid not in repo_insts:
            err(6, f"`repo_owned_instance_ids` 登记了不存在的实例:{oid}")

    # ── 权威迁移名单(per `ADR-CEP-12 §13`)──────────────────────────────
    # 迁移名单**从 `authority_migrations[]` 派生**(不要求调用方维护第二份名单)
    _migs = repo_doc.get("authority_migrations") or []
    if not isinstance(_migs, list):
        err(6, f"`authority_migrations` 必须是数组(实际为 {type(_migs).__name__})")
        _migs = []
    migrated_ids = []
    for _m in _migs:
        if not isinstance(_m, dict):
            err(6, f"`authority_migrations` 元素必须是对象(实际为 {type(_m).__name__})")
            continue
        _mid = _m.get("instance_id")
        if not isinstance(_mid, str) or not _mid:
            err(6, f"`authority_migrations` 元素缺 `instance_id`")
            continue
        migrated_ids.append(_mid)
        # 判据 ①:迁移 id 必须存在于 instances[]
        if _mid not in repo_insts:
            err(6, f"`authority_migrations` 登记了不存在的实例:{_mid}")
        # 判据 ②:理由必填(无理由 ⇒ 「随手接管」不可追溯)
        if not str(_m.get("reason", "")).strip():
            err(6, f"`authority_migrations[{_mid}]` 缺 `reason`(迁移必须写明理由)")
        # 判据 ③:台账锚必填(裁决的台账 entry id)
        if not str(_m.get("ledger_entry", "")).strip():
            err(6, f"`authority_migrations[{_mid}]` 缺 `ledger_entry`(迁移必须锚到台账 entry)")
        # 判据 ④:ArchForge 快照锚必填(原声明的位置 ⇒ 可比对分叉)
        if not str(_m.get("archforge_snapshot", "")).strip():
            err(6, f"`authority_migrations[{_mid}]` 缺 `archforge_snapshot`(迁移必须锚到原声明快照)")
    # 判据 ⑤:同一 id 不得同时出现在两个名单(否则权威归属**二义**)
    for _mid in migrated_ids:
        if _mid in repo_owned_ids:
            err(6, f"实例 {_mid} 同时出现在 `repo_owned_instance_ids[]` 与 `authority_migrations[]`"
                   f"(权威归属二义)")

    # ⚠️ **权威迁移闸**(2026-10-29 per `ADR-CEP-12 §13` 修订):
    #    `repo_owned` id 与 ArchForge 声明**撞名** ⇒ 红 —— **除非**该 id 已登记为
    #    「权威迁移」(那是有理由 + 台账锚 + 快照锚的**显式接管**,per 用户 2026-10-29 裁决)。
    for oid in repo_owned_ids:
        if oid in ids and oid not in migrated_ids:
            err(6, f"`repo_owned_instance_ids` 与 ArchForge 声明**撞名**:{oid}"
                   f"(本仓不得接管 ArchForge 的实例 —— 若确为权威迁移,须登记进 `authority_migrations[]`)")

# ①~⑤ 的校验对象 = 镜像域声明 ∪ 本仓域实例(自有 ∪ 权威迁移)
mirror_ids = set(ids)
repo_domain_decls = [repo_insts[oid] for oid in repo_owned_ids if oid in repo_insts]
repo_domain_decls += [repo_insts[oid] for oid in migrated_ids if oid in repo_insts]
checked_decls = list(declarations) + repo_domain_decls

# ① 声明 ↔ 本仓 schema(**全 13 个 required 属性**)
# ══════════════════════════════════════════════════════════════════════════
validator = jsonschema.Draft202012Validator(schema)
for decl in checked_decls:
    decl_id = decl.get("id", "<无 id>")
    for e in validator.iter_errors(decl):
        loc = "/".join(str(p) for p in e.path)
        err(1, f"{decl_id}: {loc or '<root>'}: {e.message}")

# ══════════════════════════════════════════════════════════════════════════
# ② vc_id < vc_count + 逐网络键对称 + ordering 内层 key 的 int() 解析
# ③ ordering_assumption[n] 的每个 vc_id ∈ vc_binding[n].values()
# ④ vc_binding[n] 的每个消息类 ∈ 6 类规范词表
# ══════════════════════════════════════════════════════════════════════════
chk2, chk3, chk4 = [], [], []
for decl in checked_decls:
    decl_id = decl.get("id", "<无 id>")
    oa = decl.get("ordering_assumption", {})
    vb = decl.get("vc_binding", {})
    if not isinstance(oa, dict) or not isinstance(vb, dict):
        continue  # 形态不符已由 ① 报出,此处不重复

    # ② 逐网络键对称(per ArchForge 32 号 §6.2 纪律:每个网络必须同时出现在两个字段)
    oa_nets, vb_nets = set(oa.keys()), set(vb.keys())
    for n in sorted(oa_nets - vb_nets):
        chk2.append(f"{decl_id}.ordering_assumption.{n}: 该网络未出现在 vc_binding(键不对称)")
    for n in sorted(vb_nets - oa_nets):
        chk2.append(f"{decl_id}.vc_binding.{n}: 该网络未出现在 ordering_assumption(键不对称)")

    for n in sorted(oa_nets & vb_nets):
        net_spec = networks.get(n)
        if net_spec is None:
            continue  # ⑤ 报「网络不在 fabric」
        vc_count = net_spec.get("vc_count")
        binding = vb[n] if isinstance(vb[n], dict) else {}
        ordering = oa[n] if isinstance(oa[n], dict) else {}

        # ② vc_id < vc_count(槽位上界,来源 = fabric 实例)
        if isinstance(vc_count, int):
            for cls, vid in sorted(binding.items()):
                if isinstance(vid, int) and not isinstance(vid, bool) and vid >= vc_count:
                    chk2.append(
                        f"{decl_id}.vc_binding.{n}.{cls}: vc_id={vid} >= vc_count={vc_count}")

        # ② ordering 内层 key 一律 int() 解析;解析失败 = 该项红(不崩栈)
        parsed = {}
        for k in sorted(ordering.keys()):
            try:
                parsed[k] = int(k)
            except (TypeError, ValueError):
                chk2.append(
                    f"{decl_id}.ordering_assumption.{n}.{k}: key 非 vc_id(不可解析为整数)")
                parsed[k] = None

        # ③ ordering 的每个 vc_id ∈ vc_binding[n].values()
        bound = set(v for v in binding.values() if isinstance(v, int) and not isinstance(v, bool))
        for k, vid in sorted(parsed.items()):
            if vid is None:
                continue
            if vid not in bound:
                chk3.append(
                    f"{decl_id}.ordering_assumption.{n}.{k}: vc_id={vid} 不在 vc_binding 的值域 {sorted(bound)}")

        # ④ 消息类 ∈ 6 类规范词表
        #    注:同一 vc_id 可绑定多个消息类(per 32 号 §6.0.2 ualink VC3),**不做唯一性约束**
        for cls in sorted(binding.keys()):
            if cls not in MSG_CLASSES:
                chk4.append(
                    f"{decl_id}.vc_binding.{n}.{cls}: 消息类不在 6 类规范词表 {sorted(MSG_CLASSES)}")

for d in chk2:
    err(2, d)
for d in chk3:
    err(3, d)
for d in chk4:
    err(4, d)

# ══════════════════════════════════════════════════════════════════════════
# ⑤ network ⊆ fabric = ArchForge 已锁定网络集 + vc_count 与 ArchForge 清单一致(双向)
# ══════════════════════════════════════════════════════════════════════════
chk5 = []
used_nets = set()
for decl in checked_decls:
    for fld in ("ordering_assumption", "vc_binding"):
        v = decl.get(fld, {})
        if isinstance(v, dict):
            used_nets |= set(v.keys())

for n in sorted(used_nets):
    if n not in networks:
        chk5.append(f"声明用到网络 '{n}',但本仓 fabric 实例无此网络(NS-R1)")


def archforge_locked_networks():
    """从 ArchForge 22-nsa §0.5.4.1 解析 network_id → vc_count(仅已锁定者)。"""
    path = os.path.join(archforge, NS_REL)
    if not os.path.exists(path):
        return None, f"文件缺失: {NS_REL}"
    body = open(path, encoding="utf-8").read()
    m = re.search(r"###\s*§0\.5\.4\.1\b(.*?)(?=\n#{2,4}\s|\Z)", body, re.S)
    if not m:
        return None, f"未找到 §0.5.4.1 节(章节号或标题已变)"
    out = {}
    for line in m.group(1).splitlines():
        if not line.strip().startswith("|"):
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) < 4:
            continue
        nid = cells[0].strip("`").strip()
        if not re.fullmatch(r"[a-z0-9_]+", nid):
            continue
        dm = re.search(r"(\d+)", cells[3])
        if dm:
            out[nid] = int(dm.group(1))
    if not out:
        return None, "§0.5.4.1 表未解析出任何 network_id / vc_count"
    return out, None


def archforge_channel_edges():
    """从 ArchForge 32 号 §6.0.3 解析 network → {(from_vc, to_vc)}。

    §6.0.3 是**散文 markdown 表格**(不是 json fence),所以 ⑥ 的 json 提取器读不到它 ——
    这也是边表此前只能校验「二元组形状 + 端点已绑定」的原因。那里恰好漏掉了内容:
    改一条边的端点后,端点仍被 vc_binding 绑定、边数不变、仍无环 ⇒ 所有判据都察觉不到,
    而这正是 `A-3-2`「边表作为 ArchForge §6.0.3 派生副本」承诺的兑现机制。
    """
    path = os.path.join(archforge, DECL_REL)
    if not os.path.exists(path):
        return None, f"文件缺失: {DECL_REL}"
    body = open(path, encoding="utf-8").read()
    m = re.search(AF_EDGES_SECTION + r"(.*?)(?=\n#{2,4}\s|\Z)", body, re.S)
    if not m:
        return None, "未找到 §6.0.3 节(章节号或标题已变)"
    out = {}
    row_networks = []          # 表格里**出现过**的网络行(用于区分「格式漂移」与「副本多网络」)
    for line in m.group(1).splitlines():
        s = line.strip()
        if not s.startswith("|"):
            continue
        cells = [c.strip() for c in s.strip("|").split("|")]
        if len(cells) < 2:
            continue
        net = cells[0].strip("`").strip()
        if not re.fullmatch(r"[a-z0-9_]+", net):
            continue
        row_networks.append(net)
        edges = set()
        for em in re.finditer(r"VC(\d+)\s*→\s*VC(\d+)", cells[1]):
            edges.add((int(em.group(1)), int(em.group(2))))
        if edges:
            out[net] = edges
    if not row_networks:
        return None, "§6.0.3 表未解析出任何网络行"
    # 行存在却抽不出边 ⇒ 箭头/列格式已变(如 `VC0->VC1`)。必须报「格式漂移」而不是静默缺网 ——
    # 否则会误报成「派生副本含 ArchForge 未声明的网络边表」,把运维引去查副本。
    missing = [n for n in row_networks if n not in out]
    if missing:
        return None, (f"§6.0.3 表格行 {missing} 存在但抽不出 VC 边"
                      f"(箭头格式已变?期望 `VC<i>→VC<j>`)")
    return out, None


af_locked, af_err = archforge_locked_networks()
if af_err is not None:
    # ⚠️ **权威源解析失败 = 守卫失效** —— 不得降级为 warn
    #    (ArchForge 正在做 D-9 返工,§0.5.4.1 的节号/结构随时可能变;
    #     若此处静默跳过,`vc_count` 漂移将永不被发现 = M-2 病根的第三次复发)
    chk5.append(f"**无法解析 ArchForge 权威网络清单**({af_err})—— 反向漂移守卫失效,判红")
else:
    our_set, their_set = set(networks.keys()), set(af_locked.keys())
    for n in sorted(our_set - their_set):
        chk5.append(
            f"本仓 fabric 含网络 '{n}',ArchForge 已锁定清单无此网络(NS-R2:单点权威在 ArchForge)")
    for n in sorted(their_set - our_set):
        chk5.append(
            f"ArchForge 已锁定网络 '{n}',本仓 fabric 实例缺此网络(需同步 22-nsa §0.5.4.1)")
    for n in sorted(our_set & their_set):
        ours = networks[n].get("vc_count")
        theirs = af_locked[n]
        if ours != theirs:
            chk5.append(
                f"网络 '{n}' 的 vc_count 漂移:本仓 {ours} != ArchForge {theirs}"
                f"(22-nsa §0.5.4.1)")

for d in chk5:
    err(5, d)

# ══════════════════════════════════════════════════════════════════════
# ⑦ 静默升级声明源 × 配套 schema(**跨 schema `$ref` 机制级** + 反向 fixture)
# ══════════════════════════════════════════════════════════════════════
# 机制级保证:`silent_upgrades[].from` / `.to` 用 `$ref` 绑定到
# `protocol_instance.schema.json` 的 `perm` 枚举 ⇒ **不可能**表达第 5 个 `perm` 值
# (4 值锁,per `ADR-CEP-02` CEN-Ib11)。跨文件 `$ref` 需 `referencing` registry 解析
# —— 缺依赖即**报错不降级**(与 `jsonschema` 同处置:降级会让「机制级保证」退化成
# 「声明性」而无人察觉)。
#
# ⚠️ **分层**:本项只覆盖 **schema 层**(值域 / 必填 / 多余键)。「声明的实例 id 是否
# 存在」与「权限秩是否单调」是**数据层**判据 —— 由 `adapter_schema_contracts.hh`
# 的 AC-02 覆盖(C++ 侧,test 与 CLI 共用一份实现)。
PERM_UPGRADES_REL = "include/tlm_legacy/cep/perm_upgrades.json"
PERM_UPGRADES_SCHEMA_REL = "include/tlm_legacy/cep/perm_upgrades.schema.json"

try:
    from referencing import Registry, Resource
except ImportError:
    print("  ✗ [RUN] 缺少 python 依赖 'referencing' —— 跨 schema `$ref` **无法降级运行**")
    print("    · 安装: python3 -m pip install referencing")
    sys.exit(2)

_pu_path = os.path.join(root, PERM_UPGRADES_REL)
_pus_path = os.path.join(root, PERM_UPGRADES_SCHEMA_REL)
if not os.path.exists(_pu_path):
    err(7, f"静默升级声明源缺失:{PERM_UPGRADES_REL}")
elif not os.path.exists(_pus_path):
    err(7, f"静默升级声明 schema 缺失:{PERM_UPGRADES_SCHEMA_REL}")
else:
    try:
        _pu_doc = read_json(_pu_path)
        _pus_doc = read_json(_pus_path)
    except Exception as exc:
        err(7, f"静默升级声明源/schema JSON 解析失败:{exc}")
        _pu_doc = _pus_doc = None
    if _pu_doc is not None and _pus_doc is not None:
        # registry:按 `protocol_instance.schema.json` 的 `$id` 注册 ⇒ 相对 `$ref` 可解析
        _reg = Registry().with_resource(
            uri=schema.get("$id", SCHEMA_REL),
            resource=Resource.from_contents(schema))
        _pu_validator = jsonschema.Draft202012Validator(_pus_doc, registry=_reg)
        for _e in sorted(_pu_validator.iter_errors(_pu_doc), key=lambda e: list(e.path)):
            err(7, f"静默升级声明源违反配套 schema:{'/'.join(str(x) for x in _e.path)} {_e.message}")

        # ── 反向 fixture(证明 ⑦ **有牙**:每条都必须被 schema 挡住)────────
        def _mutate(fn):
            d = json.loads(json.dumps(_pu_doc))
            fn(d)
            return list(_pu_validator.iter_errors(d))

        def _m_from_atomic(d):
            d["perm_upgrade"]["silent_upgrades"][0]["from"] = "ATOMIC"

        def _m_to_shared(d):
            d["perm_upgrade"]["silent_upgrades"][0]["to"] = "SHARED"

        def _m_drop_from(d):
            del d["perm_upgrade"]["silent_upgrades"][0]["from"]

        def _m_extra_key(d):
            d["perm_upgrade"]["silent_upgrades"][0]["extra_key"] = "x"

        for _label, _fn in (("from=ATOMIC(第 5 个 perm 值)", _m_from_atomic),
                            ("to=SHARED(域外值)", _m_to_shared),
                            ("缺 from(必填)", _m_drop_from),
                            ("多余键 extra_key", _m_extra_key)):
            if not _mutate(_fn):
                err(7, f"反向 fixture 未被拦住:`{_label}` 竟然通过 schema 校验 ⇒ ⑦ 无牙")

# ══════════════════════════════════════════════════════════════════════════
# 输出
# ══════════════════════════════════════════════════════════════════════════
# ══════════════════════════════════════════════════════════════
# ⑥ 本仓派生副本 ↔ ArchForge 声明(**逐字段**;镜像漂移 ⇒ 红)
# ══════════════════════════════════════════════════════════════
# ⚠️ `repo_insts` / `repo_edges` 已在上方「权威分区」段读取完毕(避免重复解析 + 口径分裂)
if repo_insts:
    # ① 逐实例逐字段相等(副本不是「差不多」,是**逐字段**)
    for d in declarations:
        rid = d.get("id")
        if rid not in repo_insts:
            err(6, f"派生副本缺少 ArchForge 已声明的实例:{rid}")
            continue
        # ⚠️ **权威迁移**的 id:声明权威**已迁到本仓** ⇒ **不要求**与 ArchForge
        #    逐字段相等(per `ADR-CEP-12 §13`;与 `repo_owned` 同待遇)。
        #    ⇒ 本仓与 ArchForge 的分叉**对 ⑥ 不可见** —— 这是**已登记的代价**
        #    (跨仓追认债登记在 Entry #96)。
        if rid in migrated_ids:
            continue
        local = repo_insts[rid]
        for key in sorted(set(local) | set(d)):
            # ⚠️ `status` 是**本仓权威字段**(「本仓是否已实现」—— 不是 ArchForge 镜像面)
            #    ⇒ ⑥ 的逐字段比对**跳过** `status`,其余 **12** 键仍严格相等。
            #    (per `cpptlm-cep-moesi-gpu-adapter` design `D-ζ`;跨仓同步**不**作为前置)
            #    收窄守卫 ⇒ 必须有反向 fixture:改任一**非** `status` 键 ⇒ 仍必红。
            #    反向 fixture 见 `scripts/test/cep_decl_reverse_verify.sh` 的
            #    「破坏 10(12 个非 status 键**穷举**)」+「破坏 11(status 差异 ⇒ 正控绿)」。
            if key == "status":
                continue
            # 类型也要严格相等,且**递归**(含嵌套 dict/list 内部);
            # 键只存在于一侧时用 _MISSING 哨兵(否则两侧都 `.get()` 得 None ⇒ 漏报)
            if not strict_equal(local.get(key, _MISSING), d.get(key, _MISSING)):
                err(6, f"{rid}.{key} 与 ArchForge 不符(派生副本已漂移)")
    # ⚠️ **收窄**(per `ADR-CEP-12 §11`):未登记的额外实例仍报红;
    #    已登记的**本仓域实例**不再要求与 ArchForge 逐字段相等(权威 = 本仓)。
    extra_ids = set(repo_insts) - set(ids) - set(repo_owned_ids) - set(migrated_ids)
    if extra_ids:
        err(6, f"派生副本含 ArchForge 未声明**且未登记**的实例:{sorted(extra_ids)}"
               f"(本仓域实例须登记进 `repo_owned_instance_ids[]`,或权威迁移进 `authority_migrations[]`)")

    # ② 边表端点必须被该网络的 vc_binding 绑定(否则装配闸会以「端点未绑定」报红)
    for rid, inst in repo_insts.items():
        binding = inst.get("vc_binding", {}) or {}
        for net, elist in repo_edges.items():
            if net not in binding:
                continue
            bound = set(binding[net].values())
            for pair in elist:
                if not isinstance(pair, list) or len(pair) != 2:
                    err(6, f"{rid}:网络 {net} 的边 {pair!r} 不是二元组")
                    continue
                for vc in pair:
                    if vc not in bound:
                        err(6, f"{rid}:边端点 {net}.vc{vc} 未被 vc_binding 绑定")

    # ③ 边表**内容**与 ArchForge §6.0.3 逐边相等
    af_edges, af_edges_err = archforge_channel_edges()
    if af_edges_err is not None:
        # 同上 ⑤ 的口径:权威源解析失败 = 守卫失效,不得降级为 warn
        err(6, f"**无法解析 ArchForge §6.0.3 边表**({af_edges_err})—— 边表镜像守卫失效,判红")
    else:
        ours_by_net = {}
        for net, elist in repo_edges.items():
            ours = set()
            for pair in elist:
                if isinstance(pair, list) and len(pair) == 2:
                    ours.add((pair[0], pair[1]))
            ours_by_net[net] = ours
        for net in sorted(set(af_edges) | set(ours_by_net)):
            theirs = af_edges.get(net)
            ours = ours_by_net.get(net)
            if theirs is None:
                err(6, f"派生副本含 ArchForge §6.0.3 **未声明**的网络边表:{net}")
                continue
            if not ours:
                err(6, f"派生副本缺网络 {net} 的边表(ArchForge §6.0.3 已声明 {len(theirs)} 条)")
                continue
            for e in sorted(theirs - ours):
                err(6, f"{net}:边 VC{e[0]}→VC{e[1]} 在 ArchForge §6.0.3 **有**、派生副本 **无**(漂移)")
            for e in sorted(ours - theirs):
                err(6, f"{net}:边 VC{e[0]}→VC{e[1]} 在派生副本 **有**、ArchForge §6.0.3 **无**(自行发明)")

LABELS = {
    1: "① 声明 ↔ schema 全 13 属性(含 required/enum/嵌套结构)",
    2: "② vc_id < vc_count + 键对称 + key 解析",
    3: "③ ordering ⊆ vc_binding(逐网络)",
    4: "④ 消息类 ∈ 6 类规范词表",
    5: "⑤ network ⊆ fabric = ArchForge 已锁定集 + vc_count 双向一致",
    6: f"⑥ 派生副本逐字段 = ArchForge 声明(跳过本仓权威字段 status)+ 边表逐边 = §6.0.3 + 边端点已绑定({REPO_DECL_REL})",
    7: "⑦ 静默升级声明源 × 配套 schema(跨 schema `$ref` 机制级绑定 perm 4 值域)+ 4 条反向 fixture",
}

print("  · [RUN] ArchForge 协议实例声明 ↔ 本仓 schema/fabric 对齐检查")
print(f"    · 声明源: {os.path.join(archforge, DECL_REL)} §6.1 / §6.2")
print(f"    · 声明份数: {len(declarations)} 份 —— " + ", ".join(ids))
print(f"    · 本仓 schema: {SCHEMA_REL}")
print(f"    · 本仓 fabric: {FABRIC_REL}" +
      (f"(ArchForge 清单 {len(af_locked)} 网络)" if af_locked else "(ArchForge 清单**未解析**)"))

for chk in (1, 2, 3, 4, 5, 6, 7):
    sub = [d for c, d in errors if c == chk]
    if sub:
        print(f"    · {LABELS[chk]}: ✗ ({len(sub)} 处)")
        for d in sub:
            print(f"        - {d}")
    else:
        print(f"    · {LABELS[chk]}: ✓")

if errors:
    n_chk = len(set(c for c, _ in errors))
    print(f"  ✗ [RUN] 声明对齐检查失败:{n_chk}/7 项红,{len(errors)} 处失配")
    sys.exit(1)

print("  ✓ [RUN] 声明对齐检查通过:7 项子校验全绿"
      f"({len(declarations)} 份声明,{len(used_nets)} 个网络)")
sys.exit(0)
PYEOF
exit $?
