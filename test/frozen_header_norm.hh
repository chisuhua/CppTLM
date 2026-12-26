// test/frozen_header_norm.hh
//
// 冻结面「零 diff」判据的**形态归一化**helper（change `cpptlm-deprecation-attribute-enforcement`）
//
// ── 为什么需要 ────────────────────────────────────────────────────────────
//   C++ 属性语法要求 `[[deprecated(...)]]` **跟在被修饰实体声明之后**：
//       ✅ class [[deprecated("...")]] Foo
//       ❌ [[deprecated("...")]] class Foo   ⇒ GCC 静默忽略该属性（-Wattributes）
//   本 change 把 3 处旧写法修正为正确写法（**语义零变更**：仍是同一个「已废弃」声明，
//   只是让编译器真正执行它 —— 见 proposal In-Scope 1）。
//
//   但「冻结头零 diff」判据比较的是**文件内容** ⇒ 单纯的**属性位置**差异会被判红
//   ⇒ 需要一处**形态**归一化，使「仅属性位置修正」不算语义改动。
//
// ── 归一化的确切范围（判别力边界）────────────────────────────────────────
//   ✅ 被容忍：**`[[deprecated(ARGS)]]` 属性块与 `class`/`struct` 关键字的相对位置**
//              （含二者之间的空格/制表符）—— 仅此一种形态差异。
//   ❌ 仍判红：属性**文本**变化（含 ARGS）· 类名变化 · 签名/实现/注释变化 ·
//              其它任何字符差异。
//
// ── 互补闸（本 helper 的已知盲区）─────────────────────────────────────────
//   ⚠️ 归一化后「属性位置写法**回归**到旧形态」在本判据里**不可见**
//      （两种形态归一化后相同）⇒ 由专设闸兜底：
//        `scripts/test/deprecated_attribute_position_check.sh`
//        （ctest: deprecated_attribute_position_check / _selftest）
//      两闸互补：本 helper 管「冻结头内容语义」，专设闸管「deprecated 写法形态」。
//
// 用途：仅供**冻结面判据**使用 ——
//   `test/test_cep_engine_and_numbering_contract.cc`（INV-CEP-07-IC5 §②）
//   `test/test_cep_module_factory_seam.cc`（"3 个 PCIe frozen headers 零 diff"）
//   两者的 `modified_since()` 在比较内容前先过本归一化。

#ifndef FROZEN_HEADER_NORM_HH
#define FROZEN_HEADER_NORM_HH

#include <regex>
#include <string>

namespace cpptlm_test {

// 把 `[[deprecated(ARGS)]] class|struct X` 与 `class|struct [[deprecated(ARGS)]] X`
// 两种形态统一为 `class|struct [[deprecated(ARGS)]] X`（含其后单个空格）。
//   · ARGS 原样保留（属性文本变化仍会被判红）。
//   · 只识别 `deprecated` 属性；其它属性（如 `[[nodiscard]]`）不参与。
//   · 幂等：对已归一化的文本再跑一次结果不变。
inline std::string normalize_deprecated_attr_position(const std::string& s) {
    // 分支①：属性在前 —— `[[deprecated(ARGS)]] class X` ⇒ `class [[deprecated(ARGS)]] X`
    static const std::regex attr_first(
        R"(\[\[(deprecated\b[^\]]*)\]\][ \t]*(class|struct)[ \t]*)");
    // 分支②：属性在后 —— `class [[deprecated(ARGS)]] X` ⇒ `class [[deprecated(ARGS)]] X`（规范化空白）
    //   ⚠️ 必须**先**跑分支②：否则分支①的输出 `class [[...]] X` 会被分支②再次命中（幂等，无害），
    //      但先跑分支②可保证「旧写法」不被分支②误伤（旧写法里 `class` 后接的是类名，不是属性）。
    static const std::regex attr_after(R"((class|struct)[ \t]*\[\[(deprecated\b[^\]]*)\]\][ \t]*)");
    std::string out = std::regex_replace(s, attr_after, "$1 [[$2]] ");
    return std::regex_replace(out, attr_first, "$2 [[$1]] ");
}

} // namespace cpptlm_test

#endif // FROZEN_HEADER_NORM_HH
