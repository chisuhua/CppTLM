// include/tlm_legacy/cep/ssp_config_surface.hh
// **SSP 声明面的「定位面」** —— `cep.ssps` 四形态解析 + 10 条布局规则 + 合并 + 逐件 provenance
//
// 存在理由(change `cep-ssp-config-surface` · 台账 Entry #566 · 裁决 `SYN-D1` v2):
//   `cep.ssps` 现状是 **0 形态**(只有硬编码常量 `kDefaultSspsPath`) ⇒ 用户**没有任何合法入口**
//   放自己的 SSP。本文件提供该入口,并把「放哪 / 怎么算合法 / 冻结边界在哪」变成**可机判**。
//
// 职责边界(⛔ 禁双实现):
//   · 本文件 = **文件系统面**(四形态分发 · 10 条布局规则 · 合并 · 逐件 provenance · 红因码);
//   · `ssp_loader.hh` = **语义面**(文档形状 / id 合法性 / source 值域 · 红因码 `E1`~`E16`);
//   · `instance_assembly_loader.hh` = **接线面**(把 config 的 `cep.ssps` 接到本文件;
//     ⛔ 不得在此重复实现规则)。
//
// 四形态(裁决 `SYN-D1` §①):
//   1) 字符串 → **文件**   2) 字符串 → **目录**(⭐ 第四形态:扫 `<dir>/std/*.json` + `<dir>/user/*.json`)
//   3) **对象**(内联)       4) **缺省**(落 `configs/cep/`)
//   ⛔ 内联**数组** ⇒ 红(`SSPCFG-03`):`ssp_loader` 要求 `schema` 字面量 + `ssps` 非空数组。
//
// 红因码族 `SSPCFG-01..12`(⛔ **不复用**已占满的 `E1`~`E16`;前缀化先例 = `SSPENG-01..05`):
//   判据**只认红因签名命中** —— ⛔ 不得以「退出码非零」当通过依据。
//
// 作者:CppTLM Team / 日期:2026-11-28
#ifndef CPPT_LM_CEP_SSP_CONFIG_SURFACE_HH
#define CPPT_LM_CEP_SSP_CONFIG_SURFACE_HH

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

namespace tlm::cep::ssp_surface {

namespace fs = std::filesystem;

/// 缺省声明根(相对仓库根;与既有 `kDefaultSspsPath` 同为 **CWD 相对** ⇒ 跨工作目录不可读 = 外部条件)
inline constexpr const char* kDefaultSspsDir = "configs/cep/";

/// 只认这两个子目录(裁决规则 1)
inline constexpr const char* kSubdirStd = "std";
inline constexpr const char* kSubdirUser = "user";

/// `user/` 下的辅助文件白名单(⛔ 非 `.json`;git 不保存空目录 ⇒ 需占位文件)
inline constexpr const char* kAuxiliaryFiles[] = {".gitkeep", "README.md"};

namespace detail {

/// 读一个 JSON 文件;失败返回 false 并给出原因。
inline bool read_json_file(const std::string& path, nlohmann::json& out, std::string& err) {
    std::ifstream in(path);
    if (!in) {
        err = "文件不可读: " + path;
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    try {
        out = nlohmann::json::parse(ss.str());
    } catch (const std::exception& exc) {
        err = "JSON 畸形: " + path + " (" + exc.what() + ')';
        return false;
    }
    return true;
}

/// 路径是否含 `.` / `..` 段(规则 10:字面路径必须与冻结 glob **字面**匹配,
/// 否则同一份声明能以**不在冻结集内**的字面路径被加载 ⇒ 冻结被绕过)。
inline bool has_dot_segment(const fs::path& p) {
    for (const auto& part : p) {
        if (part == "." || part == "..") {
            return true;
        }
    }
    return false;
}

/// `canonical_file` 是否在 `canonical_root` 之内(**两侧都 realpath 后比较** ⇒
/// 容器 `/workspace`→`/mnt`、CI `/home/runner/work`、macOS `/tmp`→`/private/tmp`
/// 这类**仓路径自身含 symlink** 的环境不得造成假红)。
inline bool is_within(const fs::path& canonical_root, const fs::path& canonical_file) {
    auto rit = canonical_root.begin();
    auto fit = canonical_file.begin();
    for (; rit != canonical_root.end(); ++rit, ++fit) {
        if (fit == canonical_file.end()) {
            return false;
        }
        if (*rit != *fit) {
            return false;
        }
    }
    return true;
}

/// 目录项按文件名排序(⇒ 判据**确定性**:同一 fixture 每次报同一个红因码)。
inline std::vector<fs::directory_entry> sorted_entries(const fs::path& dir, std::error_code& ec) {
    std::vector<fs::directory_entry> out;
    for (const auto& e : fs::directory_iterator(dir, ec)) {
        out.push_back(e);
    }
    std::sort(out.begin(), out.end(), [](const fs::directory_entry& a, const fs::directory_entry& b) {
        return a.path().filename().string() < b.path().filename().string();
    });
    return out;
}

inline bool is_auxiliary_file(const std::string& name) {
    for (const char* aux : kAuxiliaryFiles) {
        if (name == aux) {
            return true;
        }
    }
    return false;
}

/// 红因码全表(测试用:齐备性 + 互不重复)。
inline std::vector<std::string> all_codes() {
    return {"SSPCFG-01", "SSPCFG-02", "SSPCFG-03", "SSPCFG-04", "SSPCFG-05", "SSPCFG-06",
            "SSPCFG-07", "SSPCFG-08", "SSPCFG-09", "SSPCFG-10", "SSPCFG-11", "SSPCFG-12"};
}

/// 码是否属于本族(⛔ 既有 `E*` 码不属于本族 ⇒ 不得混用)。
inline std::string code_of(const std::string& s) {
    const auto all = all_codes();
    return std::find(all.begin(), all.end(), s) != all.end() ? s : std::string();
}

}  // namespace detail

/// 布局红因(码 + 人读详情 + 触发文件)。
struct LayoutError {
    std::string code;    ///< `SSPCFG-09`
    std::string detail;  ///< 人读
    std::string file;    ///< 触发文件(相对路径);无则空
};

/// 解析结果载体。
struct Surface {
    nlohmann::json doc;               ///< 合并后文档(所有消费者吃**整份**)
    bool source_error = false;        ///< **显式**形态失败 ⇒ 判红
    bool unavailable = false;         ///< **缺省**形态根不可读 ⇒ 不阻断(外部条件)
    bool root_missing = false;        ///< 给定根不存在 / 不可读(⇒ 缺省形态据此判不阻断)
    LayoutError error;                ///< 红因(source_error 时有效)
    std::vector<std::string> sources; ///< 逐件来源文件
    nlohmann::json provenance;         ///< `id` → `{file, subdir}`
};

/// 解析返回值。
struct ResolveResult {
    bool ok = false;
    LayoutError error;
};

namespace detail {

inline ResolveResult fail(const LayoutError& e) { return {false, e}; }

/// 单个声明文档的条目数组(⛔ 形状不合 ⇒ 空数组;形状判定归**语义面** `ssp_loader`)。
inline const nlohmann::json* items_of(const nlohmann::json& doc) {
    if (!doc.is_object() || !doc.contains("ssps") || !doc.at("ssps").is_array()) {
        return nullptr;
    }
    return &doc.at("ssps");
}

}  // namespace detail

// ── 文件形态 ────────────────────────────────────────────────────────────────
inline ResolveResult resolve_file(const std::string& path, Surface& out) {
    const fs::path p(path);
    if (detail::has_dot_segment(p)) {
        return detail::fail({"SSPCFG-10",
                              "声明文件路径含 '.'/'..' 段(字面路径将不匹配冻结 glob): " + path, path});
    }
    nlohmann::json doc;
    std::string err;
    if (!detail::read_json_file(path, doc, err)) {
        out.source_error = true;
        return detail::fail({"SSPCFG-12", err, path});
    }
    if (detail::items_of(doc) == nullptr) {
        // 形状不合 ⇒ 红(与目录 / 内联形态**同口径**;⛔ 不得静默放过)
        out.source_error = true;
        return detail::fail({"SSPCFG-12", "声明件形状不合(须含 `ssps` 数组): " + path, path});
    }
    out.doc = doc;
    out.sources.push_back(path);
    return {true, {}};
}

// ── 内联形态 ────────────────────────────────────────────────────────────────
inline ResolveResult resolve_inline(const nlohmann::json& doc, Surface& out) {
    if (!doc.is_object()) {
        out.source_error = true;
        return detail::fail({"SSPCFG-03",
                              "内联 SSP 声明必须是对象(实际为 " + std::string(doc.type_name()) +
                                  ");⛔ 数组无 `schema` 字面量 ⇒ 必红",
                              ""});
    }
    if (detail::items_of(doc) == nullptr) {
        // 形状不合 ⇒ 红(与目录形态同口径;⛔ 不得静默放过 ⇒ 否则「已登记集合」静默为空)
        out.source_error = true;
        return detail::fail({"SSPCFG-12", "内联 SSP 声明形状不合(须含 `ssps` 数组)", ""});
    }
    out.doc = doc;
    out.sources.emplace_back("<inline>");
    return {true, {}};
}

// ── 目录形态(⭐ 第四形态)────────────────────────────────────────────────────
inline ResolveResult resolve_dir(const std::string& dir, Surface& out) {
    const fs::path given(dir);
    // 规则 10:给定根的字面路径不得含 '.'/'..' 段(否则字面路径与冻结 glob 对不上)
    if (detail::has_dot_segment(given)) {
        return detail::fail({"SSPCFG-10",
                              "声明根路径含 '.'/'..' 段(字面路径将不匹配冻结 glob): " + dir, dir});
    }

    std::error_code ec;
    const fs::path root = fs::canonical(given, ec);
    if (ec || !fs::is_directory(root, ec)) {
        out.root_missing = true;
        return detail::fail({"SSPCFG-12", "声明根不存在或不是目录: " + dir, dir});
    }

    // ① 枚举根下条目(排序 ⇒ 判据确定性)
    bool saw_std = false;
    std::vector<std::pair<std::string, fs::path>> files;  // (子目录, 路径)

    for (const auto& entry : detail::sorted_entries(root, ec)) {
        const std::string name = entry.path().filename().string();
        if (name == kSubdirStd || name == kSubdirUser) {
            if (name == kSubdirStd) {
                saw_std = true;
            }
            // 规则 2:`std`/`user` 若是 symlink ⇒ 其内容不在给定根的字面路径下 ⇒ 逃逸
            if (fs::is_symlink(entry.path(), ec)) {
                return detail::fail({"SSPCFG-04",
                                      "声明子目录是符号链接(内容不在给定根内): " + entry.path().string(),
                                      entry.path().string()});
            }
            if (!fs::is_directory(entry.path(), ec)) {
                return detail::fail({"SSPCFG-02",
                                      "只认 `std/` 与 `user/` 两个**子目录**: " + entry.path().string(),
                                      entry.path().string()});
            }
            for (const auto& f : detail::sorted_entries(entry.path(), ec)) {
                const std::string fname = f.path().filename().string();
                // 规则 3:条目是 symlink ⇒ 红(冻结按路径匹配、内容却指向外部)
                if (fs::is_symlink(f.path(), ec)) {
                    return detail::fail({"SSPCFG-05", "声明条目是符号链接: " + f.path().string(),
                                          f.path().string()});
                }
                // 规则 1:不递归 ⇒ 子目录 ⇒ 红(⛔ 不静默忽略)
                if (f.is_directory(ec)) {
                    return detail::fail({"SSPCFG-11", "声明子目录不递归(子目录判红): " + f.path().string(),
                                          f.path().string()});
                }
                // 辅助文件白名单(仅 `user/`;`std/` 下的非 `.json` ⇒ 红)
                if (name == kSubdirUser && detail::is_auxiliary_file(fname)) {
                    continue;
                }
                // 扩展名必须**恰好** `.json`(⛔ `.JSON` 也红 ⇒ 否则会被 glob 漏掉)
                if (f.path().extension().string() != ".json") {
                    return detail::fail({"SSPCFG-06", "声明条目扩展名必须是 `.json`: " + f.path().string(),
                                          f.path().string()});
                }
                // 规则 2:realpath 必须在给定根内
                const fs::path canon = fs::canonical(f.path(), ec);
                if (ec || !detail::is_within(root, canon)) {
                    return detail::fail({"SSPCFG-04", "声明条目逃出给定根: " + f.path().string(),
                                          f.path().string()});
                }
                // 规则 10:相对根的路径不得含 '.'/'..' 段,且必须恰为 `<sub>/<file>`
                const fs::path rel = canon.lexically_relative(root);
                if (detail::has_dot_segment(rel) || rel.begin() == rel.end() ||
                    rel.begin()->string() != name || std::distance(rel.begin(), rel.end()) != 2) {
                    return detail::fail({"SSPCFG-10",
                                          "声明条目相对根的路径形态非法(须恰为 `<std|user>/<file>`): " +
                                              rel.string(),
                                          f.path().string()});
                }
                files.emplace_back(name, f.path());
            }
        } else {
            // 规则 8:其它子目录 / 根级 `.json` ⇒ 红(⛔ 不静默忽略)
            if (fs::is_directory(entry.path(), ec)) {
                return detail::fail({"SSPCFG-02", "出现 `std/` 与 `user/` 之外的子目录: " +
                                                      entry.path().string(),
                                      entry.path().string()});
            }
            std::string ext = entry.path().extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(),
                           [](unsigned char c) { return static_cast<char>(::tolower(c)); });
            if (ext == ".json") {
                return detail::fail({"SSPCFG-02", "`configs/cep/` 根级不得有 `.json`: " +
                                                      entry.path().string(),
                                      entry.path().string()});
            }
            // 根级非 `.json` 文件(占位 / 说明)⇒ 忽略
        }
    }

    // 规则 6:`std/` 缺失 ⇒ 红
    if (!saw_std) {
        return detail::fail({"SSPCFG-01", "声明根下缺少 `std/` 子目录: " + dir, dir});
    }

    // ② 解析每件(先 `std` 后 `user`,各自按文件名排序 ⇒ 合并顺序确定)
    std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) {
        if (a.first != b.first) {
            return (a.first == kSubdirStd) && (b.first != kSubdirStd);
        }
        return a.second.filename().string() < b.second.filename().string();
    });

    nlohmann::json merged = nlohmann::json::object();
    std::vector<std::string> ids;
    std::size_t std_items = 0;

    for (const auto& [subdir, path] : files) {
        nlohmann::json doc;
        std::string err;
        if (!detail::read_json_file(path.string(), doc, err)) {
            out.source_error = true;
            return detail::fail({"SSPCFG-12", err, path.string()});
        }
        const std::string rel = path.string();
        out.sources.push_back(rel);

        const nlohmann::json* items = detail::items_of(doc);
        if (items == nullptr) {
            // 形状不合(缺 `ssps` 数组 / `ssps` 非数组)⇒ **红**(`SSPCFG-12`):
            // ⛔ 不得静默跳过 —— 否则该件的条目**不进合并文档** ⇒ 「已登记集合」静默少一份
            //   ⇒ `[IAG-09]` 会以「ssp not declared」**误归因**(真实原因是声明件坏了)。
            out.source_error = true;
            return detail::fail({"SSPCFG-12",
                                  "声明件形状不合(须含 `ssps` 数组): " + rel, rel});
        }
        if (merged.empty()) {
            merged["schema"] = doc.value("schema", "");
            if (doc.contains("_note")) {
                merged["_note"] = doc.at("_note");
            }
            merged["ssps"] = nlohmann::json::array();
        }
        for (const auto& item : *items) {
            // 规则 7:`source` 按**条目**判定(⛔ 不是文件)
            const bool has_source = item.is_object() && item.contains("source");
            if (subdir == kSubdirStd && has_source && item.at("source") == "user_defined") {
                return detail::fail({"SSPCFG-07",
                                      "`std/` 条目不得声明 `source: user_defined`: " + rel, rel});
            }
            if (subdir == kSubdirUser && !has_source) {
                return detail::fail({"SSPCFG-08", "`user/` 条目必须声明 `source: user_defined`: " + rel,
                                      rel});
            }
            if (subdir == kSubdirStd) {
                ++std_items;
            }
            // 规则 9:跨文件 `id` 重复 ⇒ 红(⛔ 同文档内重复归既有 `E2`)
            if (item.is_object() && item.contains("id") && item.at("id").is_string()) {
                const std::string id = item.at("id").get<std::string>();
                if (std::find(ids.begin(), ids.end(), id) != ids.end()) {
                    return detail::fail({"SSPCFG-09", "跨文件 `id` 重复: " + id, rel});
                }
                ids.push_back(id);
                out.provenance[id] = {{"file", rel}, {"subdir", subdir}};
            }
            merged["ssps"].push_back(item);
        }
    }

    // 规则 6:`std/` 解析出 0 个 SSP ⇒ 红
    if (std_items == 0) {
        return detail::fail({"SSPCFG-01", "`std/` 解析出 0 个 SSP 条目: " + dir, dir});
    }

    out.doc = merged;
    return {true, {}};
}

// ── 四形态分发 ──────────────────────────────────────────────────────────────
inline ResolveResult resolve_value(const nlohmann::json& value, Surface& out) {
    if (value.is_string()) {
        const std::string path = value.get<std::string>();
        std::error_code ec;
        const fs::path p(path);
        const auto st = fs::status(p, ec);
        if (ec || !fs::exists(st)) {
            out.source_error = true;
            return detail::fail({"SSPCFG-12", "显式声明源不存在: " + path, path});
        }
        if (fs::is_directory(p, ec)) {
            return resolve_dir(path, out);
        }
        if (fs::is_regular_file(p, ec)) {
            return resolve_file(path, out);
        }
        out.source_error = true;
        return detail::fail({"SSPCFG-12", "显式声明源既不是文件也不是目录: " + path, path});
    }
    if (value.is_object()) {
        return resolve_inline(value, out);
    }
    out.source_error = true;
    return detail::fail({"SSPCFG-03",
                          "`cep.ssps` 类型非法(实际为 " + std::string(value.type_name()) +
                              ");⛔ 仅支持字符串(文件/目录)或对象(内联)",
                          ""});
}

}  // namespace tlm::cep::ssp_surface

#endif  // CPPT_LM_CEP_SSP_CONFIG_SURFACE_HH
