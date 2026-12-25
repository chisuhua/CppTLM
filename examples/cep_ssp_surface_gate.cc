// examples/cep_ssp_surface_gate.cc
// SSP 声明面**定位面**(`cep.ssps` 四形态 + 10 条布局规则)的离线挂点 CLI
//
// 功能:对一个**声明源**(文件 / 目录 / 内联 JSON)跑 `tlm::cep::ssp_surface` 的解析
//       ⇒ 打印**合并后**条目数,或**固定红因码**(`SSPCFG-xx`)。
// 用途:契约闸 `scripts/test/cep_ssp_layout_check.sh` 的判据载体 ——
//       ⛔ 闸**只认红因码命中**(per 仓内纪律「rc≠0 不构成红因」)⇒ 必须有能吐码的 CLI。
//
// 退出码: 0 = PASS · 1 = 红(带红因码) · 2 = 用法错
//
// 作者: CppTLM Team / 日期: 2026-11-28
#include <cstdio>
#include <string>

#include <nlohmann/json.hpp>

#include "tlm_legacy/cep/ssp_config_surface.hh"

namespace {

void usage() {
    std::fprintf(stderr,
                 "用法: cep_ssp_surface_gate <声明源>\n"
                 "  <声明源> = 文件路径 | 目录路径 | 内联 JSON(以 '{' 开头)\n"
                 "输出: SSPCFG-OK ssps=<n> sources=<n>  或  SSPCFG-ERR <code> <detail>\n");
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        usage();
        return 2;
    }
    const std::string arg = argv[1];

    tlm::cep::ssp_surface::Surface surf;
    tlm::cep::ssp_surface::ResolveResult rr;
    // 内联 JSON：`{`（对象）或 `[`（数组 —— 数组**必红** SSPCFG-03）⇒ 都按 JSON 解析
    if (!arg.empty() && (arg[0] == '{' || arg[0] == '[')) {
        nlohmann::json doc = nlohmann::json::parse(arg, nullptr, false);
        if (doc.is_discarded()) {
            std::printf("SSPCFG-ERR SSPCFG-03 内联 JSON 畸形\n");
            return 1;
        }
        rr = tlm::cep::ssp_surface::resolve_inline(doc, surf);
    } else {
        rr = tlm::cep::ssp_surface::resolve_value(nlohmann::json(arg), surf);
    }

    if (!rr.ok) {
        std::printf("SSPCFG-ERR %s %s\n", rr.error.code.c_str(), rr.error.detail.c_str());
        return 1;
    }
    std::size_t n = 0;
    if (surf.doc.is_object() && surf.doc.contains("ssps") && surf.doc.at("ssps").is_array()) {
        n = surf.doc.at("ssps").size();
    }
    std::printf("SSPCFG-OK ssps=%zu sources=%zu\n", n, surf.sources.size());
    return 0;
}
