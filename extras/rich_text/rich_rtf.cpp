#include "rich_rtf.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <unordered_map>

#ifdef _WIN32
#include "rich_win32.h"
#else
#include <iconv.h>
#endif

namespace algrich {
namespace {

constexpr int32_t kMaxDimension = 8192;
constexpr float kTwipsPerDip = 15.0f;

unsigned octet(char ch) { return static_cast<unsigned char>(ch); }

int hex_digit(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

bool alpha(char ch) { return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z'); }
bool digit(char ch) { return ch >= '0' && ch <= '9'; }
bool space(char ch) { return ch == ' ' || ch == '\r' || ch == '\n' || ch == '\t'; }

void append_utf8(std::string& out, uint32_t cp) {
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        out.push_back(static_cast<char>(0xc0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
    } else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xe0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
    } else {
        out.push_back(static_cast<char>(0xf0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3f)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3f)));
    }
}

std::string decode_bytes(const std::string& bytes, int codepage) {
    if (std::all_of(bytes.begin(), bytes.end(), [](char ch) { return octet(ch) < 128; })) {
        return bytes;
    }
#ifdef _WIN32
    if (auto decoded = win32::decode_codepage(bytes, codepage); !decoded.empty()) return decoded;
#else
    const std::string name = codepage == 65001 ? "UTF-8" : "CP" + std::to_string(codepage);
    iconv_t converter = iconv_open("UTF-8", name.c_str());
    if (converter != reinterpret_cast<iconv_t>(-1)) {
        std::string result(bytes.size() * 4, '\0');
        char* input = const_cast<char*>(bytes.data());
        size_t remaining = bytes.size();
        char* output = result.data();
        size_t available = result.size();
        const auto status = iconv(converter, &input, &remaining, &output, &available);
        iconv_close(converter);
        if (status != static_cast<size_t>(-1)) {
            result.resize(result.size() - available);
            return result;
        }
    }
#endif
    std::string result;
    for (char ch : bytes) append_utf8(result, octet(ch) < 128 ? octet(ch) : 0xfffd);
    return result;
}

int charset_codepage(int charset) {
    switch (charset) {
        case 77: return 10000;
        case 128: return 932;
        case 129: return 949;
        case 130: return 1361;
        case 134: return 936;
        case 136: return 950;
        case 161: return 1253;
        case 162: return 1254;
        case 163: return 1258;
        case 177: return 1255;
        case 178: return 1256;
        case 186: return 1257;
        case 204: return 1251;
        case 222: return 874;
        case 238: return 1250;
        case 255: return 437;
        default: return 0;
    }
}

struct PixelSize { uint32_t w = 0, h = 0; };

PixelSize png_size(std::string_view data) {
    if (data.size() < 33 || data.substr(0, 8) != "\x89PNG\r\n\x1a\n" ||
        data.substr(12, 4) != "IHDR") return {};
    auto number = [&](size_t at) {
        uint32_t value = 0;
        for (size_t i = 0; i < 4; ++i) value = (value << 8) | octet(data[at + i]);
        return value;
    };
    return {number(16), number(20)};
}

PixelSize jpeg_size(std::string_view data) {
    if (data.size() < 4 || data.substr(0, 2) != "\xff\xd8") return {};
    auto number = [&](size_t at) { return (octet(data[at]) << 8) | octet(data[at + 1]); };
    for (size_t i = 2; i + 3 < data.size();) {
        if (octet(data[i++]) != 0xff) return {};
        while (i < data.size() && octet(data[i]) == 0xff) ++i;
        if (i + 2 >= data.size()) return {};
        const unsigned tag = octet(data[i++]);
        const size_t length = number(i);
        if (tag == 0xda || tag == 0xd9 || length < 2 || length > data.size() - i) return {};
        if (tag >= 0xc0 && tag <= 0xcf && tag != 0xc4 && tag != 0xc8 && tag != 0xcc) {
            if (length < 8) return {};
            return {number(i + 5), number(i + 3)};
        }
        i += length;
    }
    return {};
}

RichFormatPatch patch_for(const RichFormat& format) {
    return {.has_font_size = format.font_size > 0, .font_size = format.font_size,
            .has_font_family = !format.font_family.empty(), .font_family = format.font_family,
            .has_bold = format.bold > 0, .bold = format.bold,
            .has_italic = format.italic > 0, .italic = format.italic,
            .has_underline = format.underline > 0, .underline = format.underline,
            .has_strike = format.strike > 0, .strike = format.strike,
            .has_fg = format.fg.a != 0, .fg = format.fg};
}

RichParaFormatPatch patch_for(const RichParaFormat& format) {
    return {.has_align = true, .align = format.align,
            .has_indent_left = true, .indent_left = format.indent_left,
            .has_indent_right = true, .indent_right = format.indent_right};
}

enum class Destination { Text, Fonts, Colors, Picture, Skip };

struct State {
    Destination destination = Destination::Text;
    RichFormat format;
    RichParaFormat para;
    int font = -1;
    int uc = 1;
    bool ignorable = false;
};

struct Font {
    std::string name;
    int codepage = 0;
};

struct Picture {
    std::string data;
    enum Kind { Unknown, Png, Jpeg } kind = Unknown;
    int owner = 0;
    int high = -1;
    float width = 0, height = 0;
    int scale_x = 100, scale_y = 100;
    bool invalid = false;
};

struct FormatSpan { int32_t start, end; RichFormat format; };
struct ParaSpan { int32_t start; RichParaFormat format; };

class Reader {
public:
    Reader(std::string_view input, size_t limit) : input_(input), limit_(limit) {}

    bool parse(RichDoc& out) {
        if (input_.size() > kRtfLimit || !input_.starts_with("{\\rtf")) return false;
        while (pos_ < input_.size()) {
            const char ch = input_[pos_++];
            if (stack_.empty() && ch != '{') {
                if (!space(ch)) return false;
                continue;
            }
            if (ch == '{') {
                flush_bytes();
                fallback_ = 0;
                if (stack_.size() >= 128 || (stack_.empty() && seen_header_)) return false;
                stack_.push_back(state_);
            } else if (ch == '}') {
                flush_bytes();
                fallback_ = 0;
                if (state_.destination == Destination::Picture && picture_.owner == depth()) end_picture();
                if (stack_.size() == 1 && state_.destination == Destination::Text) {
                    flush_surrogate();
                    paragraphs_.push_back({para_start_, state_.para});
                }
                state_ = std::move(stack_.back());
                stack_.pop_back();
            } else if (ch == '\\') {
                if (!control()) return false;
            } else if (ch != '\r' && ch != '\n') {
                literal(ch);
            }
            if (failed_) return false;
        }
        if (!stack_.empty() || !seen_header_) return false;
        RichDoc doc;
        doc.assign(text_);
        for (const auto& span : formats_) doc.set_format_bytes(span.start, span.end, patch_for(span.format));
        for (const auto& span : paragraphs_) doc.set_para_format(span.start, span.start, patch_for(span.format));
        for (auto& image : images_) doc.set_inline_image(image.start, std::move(image.image));
        out = std::move(doc);
        return true;
    }

private:
    int depth() const { return static_cast<int>(stack_.size()); }
    int font_index() const { return state_.font >= 0 ? state_.font : default_font_; }

    int encoding() const {
        const auto font = fonts_.find(font_index());
        return font == fonts_.end() || font->second.codepage == 0 ? codepage_ : font->second.codepage;
    }

    void append(std::string_view text) {
        if (text.empty()) return;
        if (state_.destination == Destination::Fonts) {
            if (state_.font >= 0) {
                auto& name = fonts_[state_.font].name;
                if (text.size() <= 255 - name.size()) name.append(text);
            }
            return;
        }
        if (text.size() > limit_ - text_.size()) {
            failed_ = true;
            return;
        }
        auto format = state_.format;
        if (const auto font = fonts_.find(font_index()); font != fonts_.end()) format.font_family = font->second.name;
        const int32_t start = static_cast<int32_t>(text_.size());
        text_.append(text);
        const int32_t end = static_cast<int32_t>(text_.size());
        if (!formats_.empty() && formats_.back().format == format) {
            formats_.back().end = end;
        } else if (formats_.size() < 4096) {
            formats_.push_back({start, end, std::move(format)});
        } else {
            failed_ = true;
        }
    }

    void emit(uint32_t codepoint) {
        std::string bytes;
        append_utf8(bytes, codepoint);
        append(bytes);
    }

    void flush_surrogate() {
        if (surrogate_ == 0) return;
        surrogate_ = 0;
        emit(0xfffd);
    }

    void unicode(int value) {
        const auto unit = static_cast<uint16_t>(value);
        if (unit >= 0xdc00 && unit <= 0xdfff && surrogate_ != 0) {
            const uint32_t cp = 0x10000 + (surrogate_ - 0xd800) * 0x400 + unit - 0xdc00;
            surrogate_ = 0;
            emit(cp);
            return;
        }
        flush_surrogate();
        if (unit >= 0xd800 && unit <= 0xdbff) surrogate_ = unit;
        else emit(unit == 0 || (unit >= 0xdc00 && unit <= 0xdfff) ? 0xfffd : unit);
    }

    void flush_bytes() {
        if (pending_.empty()) return;
        std::string decoded = decode_bytes(pending_, encoding());
        pending_.clear();
        flush_surrogate();
        append(decoded);
    }

    void literal(char ch) {
        switch (state_.destination) {
            case Destination::Text:
                if (fallback_ > 0) --fallback_;
                else if (ch != '\0') pending_.push_back(ch);
                break;
            case Destination::Fonts:
                if (fallback_ > 0) --fallback_;
                else if (ch == ';') flush_bytes();
                else if (state_.font >= 0 && ch != '\0') pending_.push_back(ch);
                break;
            case Destination::Colors:
                if (ch == ';') {
                    colors_.push_back(color_);
                    color_ = {};
                }
                break;
            case Destination::Picture: {
                if (space(ch)) break;
                const int nibble = hex_digit(ch);
                if (nibble < 0 || picture_.data.size() >= kRichImageLimit) {
                    picture_.invalid = true;
                } else if (picture_.high < 0) {
                    picture_.high = nibble;
                } else {
                    picture_.data.push_back(static_cast<char>(picture_.high * 16 + nibble));
                    picture_.high = -1;
                }
                break;
            }
            case Destination::Skip: break;
        }
    }

    void special(uint32_t cp) {
        if (state_.destination != Destination::Text) return;
        if (fallback_ > 0) {
            --fallback_;
            return;
        }
        flush_bytes();
        flush_surrogate();
        emit(cp);
    }

    bool control() {
        if (pos_ >= input_.size()) return false;
        const char ch = input_[pos_++];
        if (!alpha(ch)) {
            if (ch == '\'') {
                if (input_.size() - pos_ < 2) return false;
                const int high = hex_digit(input_[pos_++]);
                const int low = hex_digit(input_[pos_++]);
                if (high < 0 || low < 0) return false;
                literal(static_cast<char>(high * 16 + low));
            } else if (ch == '\\' || ch == '{' || ch == '}') {
                literal(ch);
            } else if (ch == '*') {
                state_.ignorable = true;
            } else if (ch == '~') {
                special(0xa0);
            } else if (ch == '-' || ch == '_') {
                special(ch == '-' ? 0xad : 0x2011);
            }
            return true;
        }

        const size_t start = pos_ - 1;
        while (pos_ < input_.size() && alpha(input_[pos_])) ++pos_;
        const auto word = input_.substr(start, pos_ - start);
        bool negative = false;
        if (pos_ + 1 < input_.size() && input_[pos_] == '-' && digit(input_[pos_ + 1])) {
            negative = true;
            ++pos_;
        }
        const bool has_value = pos_ < input_.size() && digit(input_[pos_]);
        int value = 0;
        while (pos_ < input_.size() && digit(input_[pos_])) {
            value = std::min(100000000, value * 10 + input_[pos_++] - '0');
        }
        if (negative) value = -value;
        if (pos_ < input_.size() && input_[pos_] == ' ') ++pos_;
        if (word == "bin") return binary(value, has_value);
        if (state_.destination == Destination::Skip) return true;
        if (fallback_ > 0 && (state_.destination == Destination::Text ||
                              state_.destination == Destination::Fonts)) {
            --fallback_;
            return true;
        }
        flush_bytes();
        const bool ignorable = std::exchange(state_.ignorable, false);
        if (word == "shppict") return true;
        if (ignorable || word == "nonshppict" || word == "stylesheet" || word == "info" ||
            word == "object" || word == "generator" || word == "header" || word == "footer" ||
            word == "listtable" || word == "listoverridetable" || word == "fldinst") {
            state_.destination = Destination::Skip;
            return true;
        }
        if (state_.destination == Destination::Picture) {
            picture_word(word, value);
        } else if (word == "fonttbl") {
            state_.destination = Destination::Fonts;
        } else if (word == "colortbl") {
            state_.destination = Destination::Colors;
        } else if (state_.destination == Destination::Fonts) {
            if (word == "f" && value >= 0 && fonts_.size() < 4096) {
                state_.font = value;
                fonts_.try_emplace(value);
            } else if (state_.font >= 0 && (word == "fcharset" || word == "cpg")) {
                fonts_[state_.font].codepage = word == "cpg" ? value : charset_codepage(value);
            } else if (word == "u" || word == "uc") {
                text_word(word, value, has_value);
            }
        } else if (state_.destination == Destination::Colors) {
            const auto channel = static_cast<uint8_t>(std::clamp(value, 0, 255));
            if (word == "red") color_.r = channel;
            else if (word == "green") color_.g = channel;
            else if (word == "blue") color_.b = channel;
            else return true;
            color_.a = 255;
        } else {
            text_word(word, value, has_value);
        }
        return true;
    }

    bool binary(int length, bool has_length) {
        if (!has_length || length < 0 || static_cast<size_t>(length) > input_.size() - pos_) return false;
        const auto bytes = input_.substr(pos_, static_cast<size_t>(length));
        pos_ += bytes.size();
        if (state_.destination == Destination::Picture) {
            if (picture_.high >= 0 || bytes.size() > kRichImageLimit - picture_.data.size()) {
                picture_.invalid = true;
            } else {
                picture_.data.append(bytes);
            }
        } else if (state_.destination == Destination::Text && fallback_ > 0) {
            --fallback_;
        }
        return true;
    }

    void picture_word(std::string_view word, int value) {
        if (word == "pngblip") picture_.kind = Picture::Png;
        else if (word == "jpegblip") picture_.kind = Picture::Jpeg;
        else if (word == "picwgoal") picture_.width = value / kTwipsPerDip;
        else if (word == "pichgoal") picture_.height = value / kTwipsPerDip;
        else if (word == "picscalex") picture_.scale_x = std::clamp(value, 1, 1000);
        else if (word == "picscaley") picture_.scale_y = std::clamp(value, 1, 1000);
    }

    void end_picture() {
        if (picture_.kind == Picture::Unknown) return;
        if (picture_.invalid || picture_.high >= 0 || images_.size() >= 512) {
            failed_ = true;
            return;
        }
        const float width = picture_.width * picture_.scale_x / 100.0f;
        const float height = picture_.height * picture_.scale_y / 100.0f;
        auto image = make_rich_image(std::move(picture_.data), width, height);
        if (!image || image->jpeg != (picture_.kind == Picture::Jpeg)) {
            failed_ = true;
            return;
        }
        flush_surrogate();
        const int32_t start = static_cast<int32_t>(text_.size());
        append(kInlineObject);
        images_.push_back({start, std::move(image)});
    }

    void text_word(std::string_view word, int value, bool has_value) {
        if (word == "rtf") seen_header_ = depth() == 1 && has_value && value == 1;
        else if (word == "ansi") codepage_ = 1252;
        else if (word == "ansicpg" && value > 0) codepage_ = value;
        else if (word == "mac") codepage_ = 10000;
        else if (word == "pc") codepage_ = 437;
        else if (word == "pca") codepage_ = 850;
        else if (word == "deff") default_font_ = value;
        else if (word == "uc") state_.uc = std::clamp(value, 0, 32);
        else if (word == "u" && has_value && value >= -32768 && value <= 65535) {
            unicode(value);
            fallback_ = state_.uc;
        } else if (word == "plain") {
            flush_surrogate();
            state_.format = {};
            state_.font = -1;
        } else if (word == "f") {
            state_.font = value;
        } else if (word == "fs" && value > 0) {
            state_.format.font_size = std::min(value, 1024) * (2.0f / 3.0f);
        } else if (word == "cf") {
            state_.format.fg = value >= 0 && static_cast<size_t>(value) < colors_.size()
                ? colors_[static_cast<size_t>(value)] : alg_color{};
        } else if (word == "b" || word == "i" || word == "ul" || word == "ulnone" || word == "strike") {
            const int flag = word != "ulnone" && (!has_value || value != 0) ? 1 : kFormatInherit;
            if (word == "b") state_.format.bold = flag;
            else if (word == "i") state_.format.italic = flag;
            else if (word == "strike") state_.format.strike = flag;
            else state_.format.underline = flag;
        } else if (word == "pard") state_.para = {};
        else if (word == "ql") state_.para.align = RichAlign::Left;
        else if (word == "qc") state_.para.align = RichAlign::Center;
        else if (word == "qr") state_.para.align = RichAlign::Right;
        else if (word == "qj") state_.para.align = RichAlign::Justify;
        else if (word == "li") state_.para.indent_left = value / kTwipsPerDip;
        else if (word == "ri") state_.para.indent_right = value / kTwipsPerDip;
        else if (word == "par" || word == "line") {
            special('\n');
            paragraphs_.push_back({para_start_, state_.para});
            para_start_ = static_cast<int32_t>(text_.size());
        } else if (word == "tab") special('\t');
        else if (word == "emdash") special(0x2014);
        else if (word == "endash") special(0x2013);
        else if (word == "bullet") special(0x2022);
        else if (word == "lquote") special(0x2018);
        else if (word == "rquote") special(0x2019);
        else if (word == "ldblquote") special(0x201c);
        else if (word == "rdblquote") special(0x201d);
        else if (word == "pict") {
            picture_ = {};
            picture_.owner = depth();
            state_.destination = Destination::Picture;
        }
    }

    std::string_view input_;
    size_t limit_;
    size_t pos_ = 0;
    State state_;
    std::vector<State> stack_;
    std::unordered_map<int, Font> fonts_;
    std::vector<alg_color> colors_;
    alg_color color_{};
    std::string pending_;
    std::string text_;
    std::vector<FormatSpan> formats_;
    std::vector<ParaSpan> paragraphs_;
    std::vector<RichImageRun> images_;
    Picture picture_;
    int codepage_ = 1252;
    int default_font_ = -1;
    int fallback_ = 0;
    int32_t para_start_ = 0;
    uint16_t surrogate_ = 0;
    bool seen_header_ = false;
    bool failed_ = false;
};

}  // namespace

std::shared_ptr<const RichImage> make_rich_image(std::string encoded, float width, float height) {
    if (encoded.empty() || encoded.size() > kRichImageLimit || !std::isfinite(width) ||
        !std::isfinite(height) || width < 0 || height < 0) return {};
    PixelSize size = png_size(encoded);
    const bool jpeg = size.w == 0;
    if (jpeg) size = jpeg_size(encoded);
    if (size.w == 0 || size.h == 0 || size.w > kMaxDimension || size.h > kMaxDimension ||
        static_cast<uint64_t>(size.w) * size.h > 32 * 1024 * 1024) return {};
    if (width == 0 && height == 0) {
        width = static_cast<float>(size.w);
        height = static_cast<float>(size.h);
    } else if (width == 0) {
        width = height * size.w / size.h;
    } else if (height == 0) {
        height = width * size.h / size.w;
    }
    if (width > kMaxDimension || height > kMaxDimension) return {};
    return std::make_shared<const RichImage>(RichImage{std::move(encoded), width, height, jpeg});
}

bool read_rtf(std::string_view rtf, RichDoc& out, size_t text_limit) {
    // Some clipboard owners include a C terminator. Binary picture bytes can
    // contain NULs, so only remove padding after the complete stream.
    while (!rtf.empty() && rtf.back() == '\0') rtf.remove_suffix(1);
    return Reader(rtf, text_limit).parse(out);
}

namespace {

void append_unit(std::string& out, uint16_t unit) {
    out += "\\u" + std::to_string(unit < 0x8000 ? unit : static_cast<int>(unit) - 0x10000) + "?";
}

void append_rtf_char(std::string& out, uint32_t cp) {
    if (cp == '\t') out += "\\tab ";
    else if (cp == '\r' || cp == '\n') out += "\\par\n";
    else if (cp >= 32 && cp <= 126) {
        if (cp == '\\' || cp == '{' || cp == '}') out.push_back('\\');
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0xffff) {
        append_unit(out, static_cast<uint16_t>(cp));
    } else {
        cp -= 0x10000;
        append_unit(out, static_cast<uint16_t>(0xd800 + (cp >> 10)));
        append_unit(out, static_cast<uint16_t>(0xdc00 + (cp & 0x3ff)));
    }
}

uint32_t rgb(alg_color color) {
    return (static_cast<uint32_t>(color.r) << 16) |
           (static_cast<uint32_t>(color.g) << 8) | color.b;
}

std::string encode_font_name(const std::string& utf8, int codepage) {
#ifdef _WIN32
    return win32::encode_codepage(utf8, codepage);
#else
    const std::string name = "CP" + std::to_string(codepage);
    iconv_t converter = iconv_open(name.c_str(), "UTF-8");
    if (converter == reinterpret_cast<iconv_t>(-1)) return {};
    std::string result(utf8.size() * 2, '\0');
    char* input = const_cast<char*>(utf8.data());
    size_t remaining = utf8.size();
    char* output = result.data();
    size_t available = result.size();
    const auto status = iconv(converter, &input, &remaining, &output, &available);
    iconv_close(converter);
    if (status == static_cast<size_t>(-1)) return {};
    result.resize(result.size() - available);
    return result;
#endif
}

void append_font_name(std::string& out, const std::string& name) {
    std::string encoded = name;
    if (std::any_of(name.begin(), name.end(), [](char ch) { return octet(ch) >= 128; })) {
        constexpr int charsets[] = {0, 128, 134, 136, 129, 204, 238, 161, 162, 177, 178, 186, 222, 163};
        for (int charset : charsets) {
            const int codepage = charset == 0 ? 1252 : charset_codepage(charset);
            encoded = encode_font_name(name, codepage);
            if (!encoded.empty()) {
                out += "\\fcharset" + std::to_string(charset);
                break;
            }
        }
    }
    out.push_back(' ');
    constexpr char hex[] = "0123456789abcdef";
    for (char ch : encoded) {
        if (octet(ch) >= 128) {
            out += "\\'";
            out.push_back(hex[octet(ch) >> 4]);
            out.push_back(hex[octet(ch) & 15]);
        } else if (ch >= 32 && ch != ';') {
            append_rtf_char(out, octet(ch));
        }
    }
}

void append_picture(std::string& out, const RichImage& image) {
    out += image.jpeg ? "{\\pict\\jpegblip" : "{\\pict\\pngblip";
    const PixelSize pixels = image.jpeg ? jpeg_size(image.bytes) : png_size(image.bytes);
    out += "\\picw" + std::to_string(pixels.w) + "\\pich" + std::to_string(pixels.h);
    out += "\\picwgoal" + std::to_string(std::lround(image.width * kTwipsPerDip));
    out += "\\pichgoal" + std::to_string(std::lround(image.height * kTwipsPerDip)) + "\n";
    constexpr char hex[] = "0123456789abcdef";
    for (char ch : image.bytes) {
        out.push_back(hex[octet(ch) >> 4]);
        out.push_back(hex[octet(ch) & 15]);
    }
    out.push_back('}');
}

}  // namespace

std::string write_rtf(const RichDoc& doc) {
    std::string out = "{\\rtf1\\ansi\\ansicpg1252\\deff0\\uc1";
    std::unordered_map<std::string, size_t> fonts;
    std::unordered_map<uint32_t, size_t> colors;
    std::string color_table = "{\\colortbl;";
    out += "{\\fonttbl";
    for (int32_t i = 0; i < doc.run_count(); ++i) {
        const auto& format = doc.run_format(i);
        const auto font = fonts.try_emplace(format.font_family, fonts.size());
        if (font.second) {
            out += "{\\f" + std::to_string(font.first->second) + "\\fnil";
            append_font_name(out, format.font_family);
            out += ";}";
        }
        if (format.fg.a > 0 && colors.try_emplace(rgb(format.fg), colors.size() + 1).second) {
            color_table += "\\red" + std::to_string(format.fg.r) + "\\green" +
                           std::to_string(format.fg.g) + "\\blue" + std::to_string(format.fg.b) + ";";
        }
    }
    out += "}" + color_table + "}\n";

    int32_t run = 0, run_start = 0, run_end = 0, para = 0;
    auto image = doc.images().begin();
    const auto& text = doc.text();
    for (int32_t p = 0; p < doc.size();) {
        if (para < doc.para_count() && p == doc.para_start(para)) {
            const auto& format = doc.para_format(para++);
            constexpr const char* alignments[] = {"\\ql", "\\qc", "\\qr", "\\qj"};
            out += "\\pard";
            out += alignments[static_cast<int>(format.align)];
            out += "\\li" + std::to_string(std::lround(format.indent_left * kTwipsPerDip));
            out += "\\ri" + std::to_string(std::lround(format.indent_right * kTwipsPerDip)) + " ";
        }
        if (p == run_end) {
            const auto& format = doc.run_format(run);
            doc.run_range(run++, &run_start, &run_end);
            out += "\\plain\\f" + std::to_string(fonts.at(format.font_family));
            if (format.font_size > 0) out += "\\fs" + std::to_string(std::lround(format.font_size * 1.5f));
            if (format.bold > 0) out += "\\b";
            if (format.italic > 0) out += "\\i";
            if (format.underline > 0) out += "\\ul";
            if (format.strike > 0) out += "\\strike";
            if (format.fg.a > 0) out += "\\cf" + std::to_string(colors.at(rgb(format.fg)));
            out.push_back(' ');
        }
        if (image != doc.images().end() && image->start == p) {
            if (image->image->bytes.size() * 2 + 160 > kRtfLimit - out.size()) return {};
            append_picture(out, *image->image);
            ++image;
            p += static_cast<int32_t>(kInlineObject.size());
        } else {
            const uint32_t cp = decode_codepoint(text, static_cast<size_t>(p));
            p = static_cast<int32_t>(next_codepoint(text, static_cast<size_t>(p)));
            if (cp == '\r' && p < doc.size() && text[static_cast<size_t>(p)] == '\n') ++p;
            append_rtf_char(out, cp);
        }
        if (out.size() >= kRtfLimit) return {};
    }
    out.push_back('}');
    return out;
}

}  // namespace algrich
