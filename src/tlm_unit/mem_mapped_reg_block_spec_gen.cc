// src/tlm_unit/mem_mapped_reg_block_spec_gen.cc
// RegBlock 寄存器表生成器（独立可执行，仅 ON 构建；模板反射取值，不链 libcpphdl.a/LLVM/桥库）。
// 真源：src/tlm_unit/mem_mapped_reg_block_spec_cpphdl.hh（CppHDL ch::ch_dev::ChRegSpec）。
// 契约：docs/adr/ADR-X.28-regblock-spec-single-source-generated-table.md D28-2/D28-3/D28-4。
// 用法：cpptlm_mem_mapped_reg_block_spec_gen --write <path> | --check <path>
//   退出码：0 成功/一致；1 陈旧或候选缺失；2 用法错误；3 生成失败
// 作者 CppTLM Team / 日期 2026-12-30

#include "mem_mapped_reg_block_spec_cpphdl.hh"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>

#if !defined(REGBLOCK_SPEC_GEN_TMP_DIR)
#define REGBLOCK_SPEC_GEN_TMP_DIR "."
#endif

#if defined(_WIN32)
#include <process.h>
#else
#include <unistd.h>
#endif

namespace {

constexpr char kTrue[] = "true";
constexpr char kFalse[] = "false";

const char* bool_text(bool v) { return v ? kTrue : kFalse; }

std::string hex_upper(uint64_t v) {
    if (v == 0) {
        return "0";
    }
    std::string digits = "0123456789ABCDEF";
    std::string out;
    while (v != 0) {
        out.push_back(digits[v & 0xF]);
        v >>= 4;
    }
    std::reverse(out.begin(), out.end());
    return out;
}

std::string hex_fixed(uint64_t v, unsigned width) {
    std::string s = hex_upper(v);
    if (s.size() < width) {
        s.insert(0, width - s.size(), '0');
    }
    return s;
}

template <class Spec> std::string render_reg_block_spec() {
    constexpr uint64_t base = static_cast<uint64_t>(Spec::window.base);
    constexpr uint64_t size = static_cast<uint64_t>(Spec::window.size);
    constexpr std::size_t count = std::tuple_size_v<typename Spec::entries>;

    std::ostringstream out;
    out << "// include/tlm_unit/mem_mapped_reg_block_spec.hh\n"
           "// GENERATED FILE — DO NOT EDIT.\n"
           "// 由 CppHDL RegSpec 真源生成（本文件非真源；契约 "
           "docs/adr/ADR-X.28-regblock-spec-single-source-generated-table.md）。\n"
           "// 真源路径: src/tlm_unit/mem_mapped_reg_block_spec_cpphdl.hh\n"
           "// 生成命令: cpptlm_mem_mapped_reg_block_spec_gen --write "
           "include/tlm_unit/mem_mapped_reg_block_spec.hh\n"
           "// 命名空间: tlm_unit::mem_mapped（与 L2/L3/Backend 同域）。\n"
           "#ifndef TLM_UNIT_MEM_MAPPED_REG_BLOCK_SPEC_HH\n"
           "#define TLM_UNIT_MEM_MAPPED_REG_BLOCK_SPEC_HH\n"
           "\n"
           "#include <array>\n"
           "#include <cstddef>\n"
           "#include <cstdint>\n"
           "\n"
           "namespace tlm_unit::mem_mapped {\n"
           "\n"
           "enum class RegBlockAccess : unsigned { RO = 0, RW = 1, W1C = 2 };\n"
           "\n"
           "struct RegBlockSpecEntry {\n"
           "    uint32_t offset;\n"
           "    unsigned width;\n"
           "    uint64_t reset;\n"
           "    unsigned access_code;  // 0=RO / 1=RW / 2=W1C\n"
           "    bool read_side_effect;\n"
           "    bool write_side_effect;\n"
           "};\n"
           "\n"
           "inline constexpr uint64_t kMemMappedRegBlockWindowBase = 0x"
        << hex_upper(base) << "ull;\n"
        << "inline constexpr unsigned kMemMappedRegBlockWindowSize = 0x" << hex_upper(size)
        << ";\n"
        << "inline constexpr std::size_t kMemMappedRegBlockRegCount = " << count << ";\n"
        << "\n"
           "struct MemMappedRegBlockTable {\n"
           "    uint64_t window_base;\n"
           "    unsigned window_size;\n"
           "    std::array<RegBlockSpecEntry, kMemMappedRegBlockRegCount> entries;\n"
           "};\n"
           "\n"
           "inline constexpr MemMappedRegBlockTable kMemMappedRegBlockTable = {\n"
           "    kMemMappedRegBlockWindowBase,\n"
           "    kMemMappedRegBlockWindowSize,\n"
           "    {{\n";

    auto emit_entry = [&out]<std::size_t I>() {
        using E = std::tuple_element_t<I, typename Spec::entries>;
        out << "        {0x" << hex_fixed(static_cast<uint64_t>(E::offset), 2) << ", "
            << static_cast<unsigned>(E::width) << ", 0x"
            << hex_upper(static_cast<uint64_t>(E::reset)) << "ull, "
            << static_cast<unsigned>(E::access) << ", " << bool_text(E::read_side_effect)
            << ", " << bool_text(E::write_side_effect) << "},\n";
    };
    [&out, &emit_entry]<std::size_t... I>(std::index_sequence<I...>) {
        (emit_entry.template operator()<I>(), ...);
    }(std::make_index_sequence<count>{});

    out << "    }},\n"
           "};\n"
           "\n"
           "namespace detail {\n"
           "\n"
           "constexpr uint64_t reg_block_mask(unsigned width) {\n"
           "    if (width >= 64) {\n"
           "        return ~uint64_t{0};\n"
           "    }\n"
           "    if (width == 0) {\n"
           "        return 0;\n"
           "    }\n"
           "    return (uint64_t{1} << width) - 1;\n"
           "}\n"
           "\n"
           "constexpr bool reg_block_table_valid(const MemMappedRegBlockTable& t) {\n"
           "    if (t.window_size == 0 || (t.window_size & (t.window_size - 1)) != 0) {\n"
           "        return false;\n"
           "    }\n"
           "    if ((t.window_base & (static_cast<uint64_t>(t.window_size) - 1)) != 0) {\n"
           "        return false;\n"
           "    }\n"
           "    for (std::size_t i = 0; i < t.entries.size(); ++i) {\n"
           "        const auto& e = t.entries[i];\n"
           "        if (e.offset % 4 != 0 || e.width == 0 || e.width > 32) {\n"
           "            return false;\n"
           "        }\n"
           "        if (e.access_code > 2) {\n"
           "            return false;\n"
           "        }\n"
           "        const uint64_t si = e.offset;\n"
           "        const uint64_t ei = si + (e.width + 7) / 8;\n"
           "        for (std::size_t j = i + 1; j < t.entries.size(); ++j) {\n"
           "            const auto& o = t.entries[j];\n"
           "            const uint64_t sj = o.offset;\n"
           "            const uint64_t ej = sj + (o.width + 7) / 8;\n"
           "            if (si < ej && sj < ei) {\n"
           "                return false;\n"
           "            }\n"
           "        }\n"
           "    }\n"
           "    return true;\n"
           "}\n"
           "\n"
           "static_assert(reg_block_table_valid(kMemMappedRegBlockTable),\n"
           "              \"tlm_unit::mem_mapped: kMemMappedRegBlockTable violates RegSpec "
           "constraints\");\n"
           "\n"
           "}  // namespace detail\n"
           "\n"
           "}  // namespace tlm_unit::mem_mapped\n"
           "\n"
           "#endif  // TLM_UNIT_MEM_MAPPED_REG_BLOCK_SPEC_HH\n";
    return out.str();
}

std::string generate() {
    return render_reg_block_spec<tlm_unit::mem_mapped::MemMappedRegBlockTestSpec>();
}

bool read_file_bytes(const std::string& path, std::string& out) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return false;
    }
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}

int do_write(const std::string& path) {
    const std::filesystem::path target(path);
    const std::filesystem::path parent = target.parent_path();
    if (!parent.empty() && !std::filesystem::exists(parent)) {
        std::cerr << "ERROR: parent directory does not exist: " << parent.string() << "\n";
        return 2;
    }
    try {
        const std::string content = generate();
        const std::filesystem::path tmp = target.string() + ".tmp." + std::to_string(::getpid());
        {
            std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
            if (!out) {
                std::cerr << "ERROR: cannot write temp file: " << tmp.string() << "\n";
                return 2;
            }
            out.write(content.data(), static_cast<std::streamsize>(content.size()));
            out.flush();
            if (!out) {
                std::cerr << "ERROR: write failed: " << tmp.string() << "\n";
                std::filesystem::remove(tmp);
                return 2;
            }
        }
        std::filesystem::rename(tmp, target);
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "GENERATION FAILED: " << e.what() << "\n";
        return 3;
    }
}

int do_check(const std::string& path) {
    std::string candidate;
    if (!read_file_bytes(path, candidate)) {
        std::cerr << "MISSING CANDIDATE: " << path << "\n";
        return 1;
    }
    std::string generated;
    try {
        generated = generate();
    } catch (const std::exception& e) {
        std::cerr << "GENERATION FAILED: " << e.what() << "\n";
        return 3;
    }
    if (generated == candidate) {
        return 0;
    }
    // --check 只读：临时输出写到构建目录专属子目录（本次独有文件名，结束清理），绝不写源码树。
    try {
        const std::filesystem::path tmpdir(REGBLOCK_SPEC_GEN_TMP_DIR);
        std::filesystem::create_directories(tmpdir);
        static unsigned counter = 0;
        ++counter;
        const std::filesystem::path tmp =
            tmpdir / ("check_" + std::to_string(::getpid()) + "_" + std::to_string(counter) + ".tmp");
        {
            std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
            out.write(generated.data(), static_cast<std::streamsize>(generated.size()));
        }
        std::filesystem::remove(tmp);
    } catch (const std::exception&) {
        // 临时目录不可用时仍按陈旧/不一致报告（不改变退出码）。
    }
    std::cerr << "STALE: " << path << " differs from generated output\n";
    return 1;
}

void usage() {
    std::cerr << "usage: cpptlm_mem_mapped_reg_block_spec_gen --write <path> | --check <path>\n";
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        usage();
        return 2;
    }
    const std::string mode = argv[1];
    const std::string path = argv[2];
    if (path.rfind("--", 0) == 0) {
        usage();
        return 2;
    }
    if (mode == "--write") {
        return do_write(path);
    }
    if (mode == "--check") {
        return do_check(path);
    }
    usage();
    return 2;
}
