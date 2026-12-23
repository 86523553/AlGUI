#pragma once

#include <algui/algui_extras.h>

#include "easy_source_text.h"

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace algui::code_editor {

struct Span {
    size_t first, last;
    alg_color color;
};
struct Cell {
    std::string text;
    float weight;
    alg_color background;
    bool editable;
    std::vector<Span> spans;
    int group = -1; // Group ID is stored in column zero of each member row.
    // The anchor holds its extent. Covered cells hold offsets back to the anchor.
    int span_rows = 1, span_cols = 1;
    float cached_width = 0.0f;
    uint32_t width_gen = 0;
};
struct SourceBlock {
    int kind;
    std::string start, end, branch, fallback;
};
enum class SourceRole { Plain, Start, End, Branch, Fallback };
enum class FlowKind { Path, Loop, IfElse, Switch };
inline FlowKind flow_kind_for_block(const SourceBlock& b) {
    if (b.kind == ALGUI_CODE_BLOCK_LOOP) return FlowKind::Loop;
    if (b.kind == ALGUI_CODE_BLOCK_SWITCH) return FlowKind::Switch;
    if (!b.fallback.empty()) return FlowKind::IfElse;
    return FlowKind::Path;
}
struct Flow {
    int first, last, depth;
    bool dashed;
    bool folded = false;
    FlowKind kind = FlowKind::Path;
    int true_last = -1, otherwise = -1, continuation = -1;
    bool else_folded = false;
    int32_t arrival = ALGUI_CODE_ARRIVAL_AUTO;
    float start_y_offset = 0, end_y_offset = 0;
    float otherwise_y_offset = 0;
    uint8_t accent = 0; // 0=默认流程线色, 1=暖橙(.尝试/.出错), 2=粉紫(.并发)
    std::vector<int> branches{}; // Additional switch conditions and the default body entry.
};
struct SourceLine {
    std::string original;
    std::string prefix;
    std::vector<std::string> fields;
    int row;
    size_t original_field_count = 0;
    bool legacy_assembly = false;
    bool legacy_sub = false;
    bool legacy_sub_package = false;
    bool quote_aware = false;
    // 第一条 .属性 折叠进宿主声明行的“属性名/属性值”内联列，避免打断统一声明表
    int inline_attr_source_line = -1;
    bool folded_inline_attr = false;
    std::string inline_attr_orig_name;
    std::string inline_attr_orig_val;
    // “.判断开始”在编辑器中显示为“判断”。
    std::string source_directive_word;
    std::string display_directive_word;
};
enum class Declaration {
    None,
    Assembly,
    Class,
    AssemblyVar,
    Sub,
    Param,
    Local,
    Global,
    DataType,
    Member,
    DllCmd,
    DllLib,
    DllApi,
    DllParam,
    Constant,
    Resource,
    Attribute,
};
inline bool assembly_row(Declaration kind) {
    return kind == Declaration::Assembly || kind == Declaration::Class;
}
inline bool dll_row(Declaration kind) {
    return kind == Declaration::DllCmd || kind == Declaration::DllLib ||
           kind == Declaration::DllApi || kind == Declaration::DllParam;
}
inline bool dll_span_row(Declaration kind) {
    return kind == Declaration::DllLib || kind == Declaration::DllApi;
}
inline bool decl_supports_inline_attr(Declaration kind) {
    switch (kind) {
        case Declaration::Assembly:
        case Declaration::Class:
        case Declaration::AssemblyVar:
        case Declaration::Sub:
        case Declaration::Param:
        case Declaration::Local:
        case Declaration::Global:
        case Declaration::DataType:
        case Declaration::Member:
        case Declaration::DllCmd:
        case Declaration::DllParam:
            return true;
        default:
            return false;
    }
}
inline Declaration decl_effective_kind(Declaration kind, Declaration host_kind) {
    return (kind == Declaration::Attribute && host_kind != Declaration::None) ? host_kind : kind;
}
inline int decl_attr_name_cell(Declaration eff_kind) {
    switch (eff_kind) {
        case Declaration::DataType:    return 2;
        case Declaration::Assembly:
        case Declaration::Class:
        case Declaration::Sub:
        case Declaration::Param:
        case Declaration::DllCmd:      return 3;
        case Declaration::AssemblyVar:
        case Declaration::Local:
        case Declaration::Global:
        case Declaration::Member:
        case Declaration::DllParam:    return 4;
        case Declaration::Attribute:   return 0;
        default:                       return -1;
    }
}
inline int decl_attr_value_cell(Declaration eff_kind) {
    const int n = decl_attr_name_cell(eff_kind);
    return n >= 0 ? (n + 1) : -1;
}
inline int decl_remark_cell(Declaration eff_kind) {
    switch (eff_kind) {
        case Declaration::Constant:
        case Declaration::Resource:    return 3;
        case Declaration::DataType:    return 4;
        case Declaration::Assembly:
        case Declaration::Class:
        case Declaration::Sub:
        case Declaration::Param:
        case Declaration::DllCmd:      return 5;
        case Declaration::AssemblyVar:
        case Declaration::Local:
        case Declaration::Global:
        case Declaration::Member:
        case Declaration::DllParam:    return 6;
        default:                       return -1;
    }
}
inline bool is_array_spec_column(Declaration kind, int col) {
    return col == 3 && (kind == Declaration::Local || kind == Declaration::AssemblyVar ||
                        kind == Declaration::Global || kind == Declaration::Member);
}
inline bool is_decl_name_column(Declaration kind, int col) {
    return col == 0 && kind != Declaration::None && kind != Declaration::Attribute && !dll_span_row(kind);
}
inline bool is_decl_type_column(Declaration kind, int col) {
    return col == 1 && (kind == Declaration::Class || kind == Declaration::AssemblyVar ||
                        kind == Declaration::Sub || kind == Declaration::Param ||
                        kind == Declaration::Local || kind == Declaration::Global ||
                        kind == Declaration::Member || kind == Declaration::DllCmd ||
                        kind == Declaration::DllParam);
}
struct DeclarationRow {
    Declaration kind = Declaration::None;
    Declaration host_kind = Declaration::None;
    int table = -1;
    bool heading = false;
    bool starts_page = false;
    int number = 0;
    bool directive = false;
    bool sub_folded = false;
    // 合成空落点行（blank_landing，editable == false）在 source_lines 中的精确物化插入点与缩进层级
    size_t synthetic_insert_line = std::string::npos;
    int    synthetic_indent_level = -1;
};
using ColumnWidths = std::array<float, 8>;
struct SourceDocument {
    bool source_bom = false;
    std::vector<SourceLine> source_lines;
    std::vector<DeclarationRow> declarations;
    std::vector<ColumnWidths> table_widths;
    std::vector<std::vector<Cell>> rows;
    std::vector<Flow> flows;
    std::vector<int> indents;
    std::vector<uint32_t> row_flags;
};

bool is_decl_ident_codepoint(uint32_t cp);
std::string normalize_array_spec_input(std::string_view input, bool strip_outer_quotes = false);
bool is_valid_array_spec(std::string_view value);
bool is_valid_decl_name(std::string_view value);
const SourceBlock* source_marker(const std::vector<SourceBlock>& grammar, std::string_view text,
                                 SourceRole& role);
bool parse_code_source(std::string_view text, SourceDocument& document, int32_t& line_number,
                       const std::vector<SourceBlock>& grammar);
int32_t invalid_source_cell(const SourceDocument& document, const std::vector<SourceBlock>& grammar,
                            int row, int col, std::string_view value);
std::string serialize_source(const SourceDocument& document, int row = -1, int col = -1,
                             std::string_view draft = {});

} // namespace algui::code_editor
