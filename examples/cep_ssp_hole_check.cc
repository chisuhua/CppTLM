// examples/cep_ssp_hole_check.cc
// **SSP 声明的全域静态洞检**（change `cep-ssp-e2e-demo` · design §D-4）
//
// 判据：
//   对 `states × events` 的**每一格**都独立解释一次：
//     · 声明可解析（`check_ssp_document` E1~E16 全绿）
//     · `checked_cells == declared_cells == states × events > 0`
//     · 洞命中集合为空（`judgeable == false` 的格 ⇒ 洞）
//
// ⚠️ **为什么不依赖 `ssp_event_maps.json`**：该文件的真值被定义为「手写引擎 dispatch 的
//   逐条转写」；用户自定义协议**没有**手写 dispatch 可转写 ⇒ 用它会让判据零流（空真）。
//   静态逐格判据是**声明面性质**：与 trace 无关，因此「洞 = 0」对**任意**事件序列成立。
//
// 红因码（固定）：
//   `SSPE2E-01` 洞命中（judgeable=false 的格）
//   `SSPE2E-02` 声明面不可解析 / ssp 未登记
//   `SSPE2E-03` 参数误用（缺参 / 文件不可读）
//
// 作者: CppTLM Team / 日期: 2026-11-29
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "tlm_legacy/cep/ssp_interpreter.hh"
#include "tlm_legacy/cep/ssp_loader.hh"

int main(int argc, char** argv) {
    if (argc < 3) {
        std::fprintf(stderr, "  ✗ [SSPE2E-03] usage: %s <ssp-doc.json> <ssp-id>\n", argv[0]);
        return 2;
    }
    nlohmann::json doc;
    {
        std::ifstream in(argv[1]);
        if (!in) {
            std::fprintf(stderr, "  ✗ [SSPE2E-03] 声明文件不可读: %s\n", argv[1]);
            return 2;
        }
        try {
            in >> doc;
        } catch (const std::exception& exc) {
            std::fprintf(stderr, "  ✗ [SSPE2E-02] 声明 JSON 畸形: %s (%s)\n", argv[1], exc.what());
            return 2;
        }
    }
    const std::string ssp_id = argv[2];

    const auto check = tlm::cep::ssp::check_ssp_document(doc);
    if (!check.ok) {
        std::fprintf(stderr, "  ✗ [SSPE2E-02] %s: %s\n", check.code.c_str(), check.detail.c_str());
        return 2;
    }
    const auto* ssp = tlm::cep::ssp::find_ssp_entry(doc, ssp_id);
    if (ssp == nullptr) {
        std::fprintf(stderr, "  ✗ [SSPE2E-02] 声明面未登记 ssp: %s\n", ssp_id.c_str());
        return 2;
    }

    std::size_t declared = 0;
    std::size_t checked = 0;
    std::vector<std::string> holes;
    for (const auto& state : (*ssp)["states"]) {
        const std::string s = state.get<std::string>();
        for (const auto& event : (*ssp)["events"]) {
            ++declared;
            const std::string ev = event.at("name").get<std::string>();
            const auto r = tlm::cep::ssp::interpret_ssp(doc, ssp_id, s, {ev});
            if (!r.ok) {
                std::fprintf(stderr, "  ✗ [SSPE2E-02] 解释失败 state=%s event=%s: %s\n", s.c_str(),
                             ev.c_str(), r.error.c_str());
                return 2;
            }
            ++checked;  // 每格都**真的**解释过一次（不是"看起来有值"）
            if (!r.judgeable || r.violation_count > 0u) holes.push_back(s + "/" + ev);
        }
    }

    nlohmann::json out = {
        {"ssp_id", ssp_id},
        {"declared_cells", declared},
        {"checked_cells", checked},
        {"holes", holes},
    };
    std::printf("%s\n", out.dump(2).c_str());

    if (declared == 0 || checked != declared) {
        std::fprintf(stderr, "  ✗ [SSPE2E-02] 检查格数不完整: checked=%zu declared=%zu\n", checked,
                     declared);
        return 2;
    }
    if (!holes.empty()) {
        std::fprintf(stderr, "  ✗ [SSPE2E-01] 洞命中 %zu / 声明格 %zu（首格: %s）\n", holes.size(),
                     declared, holes.front().c_str());
        return 1;
    }
    return 0;
}
