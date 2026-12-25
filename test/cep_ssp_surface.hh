// test/cep_ssp_surface.hh
// **合并后 SSP 声明面**的测试侧加载器(单一实现)
// (change `cep-ssp-config-surface` · 消费者迁移:⛔ 各测试**不得**各自拼路径 / 各自合并)
//
// 为什么需要它:SSP 声明面从「**单文件**」变成「**目录**」(`configs/cep/std/` + `configs/cep/user/`)
//   ⇒ 「已登记 `ssp.id` 集合」的读取点必须走**同一个** loader API(⛔ 不得继续纯文本扫描 ——
//   文本扫描在目录形态下**必然失效**,见 `test/cep_adr_parser.hh` 的历史实现)。
//
// 作者:CppTLM Team / 日期:2026-11-28
#ifndef CEP_SSP_SURFACE_HH
#define CEP_SSP_SURFACE_HH

#include <filesystem>
#include <string>

#include <nlohmann/json.hpp>

#include "tlm_legacy/cep/ssp_config_surface.hh"
#include "tlm_legacy/cep/ssp_loader.hh"

#include "cep_adr_parser.hh"

namespace cpptlm {
    namespace cep {

        /// 仓内**声明根**(绝对路径 ⇒ 与 CWD 无关)
        /// ⚠️ 传的是**根**(`configs/cep/`,内含 `std/` + `user/`)—— ⛔ 不是 `std/` 本身:
        ///   目录形态的语义是「扫 `<dir>/std/*.json` + `<dir>/user/*.json`」⇒ 根即 `<dir>`。
        inline std::filesystem::path builtin_ssps_root() {
            return repo_root() / "configs" / "cep";
        }

        /// 加载**合并后**的 SSP 声明面(目录形态)。
        /// ⛔ 解析失败 ⇒ 返回**空文档**(调用方按「未登记」处理 ⇒ 断言自红)。
        inline nlohmann::json load_merged_ssps_doc(const std::filesystem::path& dir) {
            tlm::cep::ssp_surface::Surface surf;
            const auto r = tlm::cep::ssp_surface::resolve_dir(dir.string(), surf);
            if (!r.ok) {
                return nlohmann::json::object();
            }
            return surf.doc;
        }

        /// 仓内内置声明面(合并后)
        inline nlohmann::json load_builtin_ssps_doc() {
            return load_merged_ssps_doc(builtin_ssps_root());
        }

        /// 已登记 `ssp.id` 集合(**loader API** ⇒ ⛔ 不再纯文本扫描)
        inline std::set<std::string> registered_ssp_ids(const nlohmann::json& doc) {
            return tlm::cep::ssp::registered_ssp_ids(doc);
        }

    }  // namespace cep
}  // namespace cpptlm

#endif  // CEP_SSP_SURFACE_HH
