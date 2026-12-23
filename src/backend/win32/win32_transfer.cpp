#include "backend/win32/win32_transfer.h"
#include "../../../extras/rich_text/rich_win32.h"

#include <shlobj.h>
#include <wincodec.h>
#include <wrl/client.h>

#include <algorithm>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string_view>

namespace alg {
namespace {

using Microsoft::WRL::ComPtr;

std::wstring to_wide(std::string_view text, UINT codepage = CP_UTF8) {
    const int size = static_cast<int>(text.size());
    const int n = MultiByteToWideChar(codepage, MB_ERR_INVALID_CHARS, text.data(), size, nullptr, 0);
    std::wstring out(n, L'\0');
    if (n) MultiByteToWideChar(codepage, MB_ERR_INVALID_CHARS, text.data(), size, out.data(), n);
    return out;
}

std::string to_utf8(std::wstring_view text) {
    const int size = static_cast<int>(text.size());
    const int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), size, nullptr, 0,
                                      nullptr, nullptr);
    std::string out(n, '\0');
    if (n) WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), size, out.data(), n,
                               nullptr, nullptr);
    return out;
}

UINT format_for(const std::string& mime) {
    if (mime == "text/plain" || mime == "text/plain;charset=utf-8") return CF_UNICODETEXT;
    if (mime == "application/x-algui-files") return CF_HDROP;
    if (mime == "image/x-dib") return CF_DIB;
    if (mime == "image/png") return RegisterClipboardFormatW(L"PNG");
    if (mime == "text/rtf" || mime == "application/rtf") return RegisterClipboardFormatW(L"Rich Text Format");
    if (mime == "text/html") return RegisterClipboardFormatW(L"HTML Format");
    return RegisterClipboardFormatW(to_wide(mime).c_str());
}

struct OpenClipboardScope {
    bool open = false;
    explicit OpenClipboardScope(HWND owner) {
        for (int attempt = 0; attempt < 8; ++attempt) {
            if (OpenClipboard(owner)) { open = true; break; }
            Sleep(5);
        }
    }
    ~OpenClipboardScope() { if (open) CloseClipboard(); }
};

using GlobalBlock = std::unique_ptr<std::remove_pointer_t<HGLOBAL>, decltype(&GlobalFree)>;

GlobalBlock copy_block(std::string_view bytes) {
    GlobalBlock block(GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, bytes.size()), GlobalFree);
    void* ptr = block ? GlobalLock(block.get()) : nullptr;
    if (!ptr) return {nullptr, GlobalFree};
    std::memcpy(ptr, bytes.data(), bytes.size());
    GlobalUnlock(block.get());
    return block;
}

// GlobalSize can include allocator padding. Keep the original lengths separately
// so native consumers still receive unmodified PNG, DIB and custom MIME data.
struct ByteCount { uint32_t format; uint32_t bytes; };

UINT sizes_format() {
    static const UINT id = RegisterClipboardFormatW(L"AlGUI.Clipboard.ByteCounts.v1");
    return id;
}

std::string read_block(UINT fmt) {
    if (!fmt || !IsClipboardFormatAvailable(fmt)) return {};
    HGLOBAL block = GetClipboardData(fmt);
    size_t bytes = block ? GlobalSize(block) : 0;
    if (!bytes || bytes > kTransferLimit + 4096) return {};
    if (IsClipboardFormatAvailable(sizes_format())) {
        HGLOBAL sizes = GetClipboardData(sizes_format());
        const size_t count = sizes ? GlobalSize(sizes) / sizeof(ByteCount) : 0;
        if (count && count <= 68) {
            if (auto* meta = static_cast<const ByteCount*>(GlobalLock(sizes))) {
                for (size_t i = 0; i < count; ++i) {
                    if (meta[i].format == fmt && meta[i].bytes <= bytes) {
                        bytes = meta[i].bytes;
                        break;
                    }
                }
                GlobalUnlock(sizes);
            }
        }
    }
    std::string out(bytes, '\0');
    if (const void* src = GlobalLock(block)) {
        std::memcpy(out.data(), src, bytes);
        GlobalUnlock(block);
        return out;
    }
    return {};
}

// CF_HTML offsets are decimal UTF-8 byte counts from the start of the header.
std::string html_record(std::string_view fragment) {
    constexpr std::string_view before = "<html><body><!--StartFragment-->";
    constexpr std::string_view after = "<!--EndFragment--></body></html>";
    constexpr char format[] = "Version:1.0\r\nStartHTML:%010zu\r\nEndHTML:%010zu\r\n"
                              "StartFragment:%010zu\r\nEndFragment:%010zu\r\n";
    char header[160];
    const size_t head = std::snprintf(header, sizeof(header), format, size_t{}, size_t{}, size_t{}, size_t{});
    const size_t begin = head + before.size(), end = begin + fragment.size();
    std::snprintf(header, sizeof(header), format, head, end + after.size(), begin, end);
    std::string result(header);
    result.append(before).append(fragment).append(after).push_back('\0');
    return result;
}

std::string html_fragment(std::string_view record) {
    const auto offset = [record](std::string_view key, size_t& value) {
        size_t start = record.find(key);
        if (start == std::string_view::npos) return false;
        start += key.size();
        while (start < record.size() && record[start] == ' ') ++start;
        return std::from_chars(record.data() + start, record.data() + record.size(), value).ec == std::errc{};
    };
    size_t begin{}, end{};
    if (!offset("StartFragment:", begin) || !offset("EndFragment:", end) ||
        begin > end || end > record.size()) return {};
    return std::string(record.substr(begin, end - begin));
}

std::string file_record(std::string_view paths) {
    if (paths.empty() || paths.back() != '\0') return {};
    DROPFILES header{};
    header.pFiles = sizeof(header);
    header.fWide = TRUE;
    std::string result(reinterpret_cast<const char*>(&header), sizeof(header));
    size_t count = 0;
    while (!paths.empty()) {
        const auto end = paths.find('\0');
        if (!end || ++count > kMaxTransferFiles) return {};
        const auto path = to_wide(paths.substr(0, end));
        if (path.size() > 32767 || !std::filesystem::path(path).is_absolute()) return {};
        result.append(reinterpret_cast<const char*>(path.c_str()), (path.size() + 1) * sizeof(wchar_t));
        paths.remove_prefix(end + 1);
    }
    result.append(sizeof(wchar_t), '\0');
    return result;
}

// WIC reads BMP files. CF_DIB starts at the info header and omits the file
// header, including the offset past any extra bit masks and palette entries.
bool as_bmp(std::string_view dib, std::string& bmp) {
    BITMAPINFOHEADER info{};
    if (dib.size() < sizeof(info)) return false;
    std::memcpy(&info, dib.data(), sizeof(info));
    if (info.biSize < sizeof(info) || info.biSize > dib.size() || info.biBitCount > 32 ||
        info.biPlanes != 1 || info.biWidth < 1 || !info.biHeight) return false;
    uint64_t colors = info.biClrUsed;
    if (!colors && info.biBitCount <= 8) colors = uint64_t{1} << info.biBitCount;
    uint64_t offset = info.biSize + colors * sizeof(RGBQUAD);
    if (info.biSize == sizeof(info) && info.biCompression == BI_BITFIELDS) offset += 3 * sizeof(DWORD);
    if (offset >= dib.size()) return false;
    BITMAPFILEHEADER file{};
    file.bfType = 0x4d42;
    file.bfSize = static_cast<DWORD>(sizeof(file) + dib.size());
    file.bfOffBits = static_cast<DWORD>(sizeof(file) + offset);
    bmp.assign(reinterpret_cast<const char*>(&file), sizeof(file));
    bmp.append(dib);
    return true;
}

// Use the platform codecs for both directions; no image codecs in the ABI.
std::string convert_image(std::string_view input, bool to_png) {
    std::string bmp;
    if (to_png) {
        if (!as_bmp(input, bmp)) return {};
        input = bmp;
    } else if (!input.starts_with("\x89PNG\r\n\x1a\n")) {
        return {};
    }
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> source;
    UINT width = 0, height = 0;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&factory))) ||
        FAILED(factory->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromMemory(reinterpret_cast<BYTE*>(const_cast<char*>(input.data())),
                                             static_cast<DWORD>(input.size()))) ||
        FAILED(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder)) ||
        FAILED(decoder->GetFrame(0, &source)) || FAILED(source->GetSize(&width, &height)) ||
        !width || !height || static_cast<uint64_t>(width) * height > (kTransferLimit - sizeof(BITMAPINFOHEADER)) / 4)
        return {};
    if (!to_png) {
        ComPtr<IWICBitmapSource> bgra;
        BITMAPINFOHEADER header{};
        header.biSize = sizeof(header);
        header.biWidth = static_cast<LONG>(width);
        header.biHeight = -static_cast<LONG>(height);
        header.biPlanes = 1;
        header.biBitCount = 32;
        header.biSizeImage = width * height * 4;
        std::string out(reinterpret_cast<const char*>(&header), sizeof(header));
        out.resize(sizeof(header) + header.biSizeImage);
        if (FAILED(WICConvertBitmapSource(GUID_WICPixelFormat32bppBGRA, source.Get(), &bgra)) ||
            FAILED(bgra->CopyPixels(nullptr, width * 4, header.biSizeImage,
                                    reinterpret_cast<BYTE*>(out.data() + sizeof(header))))) return {};
        return out;
    }
    ComPtr<IStream> sink;
    ComPtr<IWICBitmapEncoder> encoder;
    ComPtr<IWICBitmapFrameEncode> frame;
    STATSTG stat{};
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &sink)) ||
        FAILED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) ||
        FAILED(encoder->Initialize(sink.Get(), WICBitmapEncoderNoCache)) ||
        FAILED(encoder->CreateNewFrame(&frame, nullptr)) || FAILED(frame->Initialize(nullptr)) ||
        FAILED(frame->WriteSource(source.Get(), nullptr)) || FAILED(frame->Commit()) ||
        FAILED(encoder->Commit()) || FAILED(sink->Stat(&stat, STATFLAG_NONAME)) ||
        stat.cbSize.QuadPart > kTransferLimit || FAILED(sink->Seek({}, STREAM_SEEK_SET, nullptr))) return {};
    std::string out(stat.cbSize.LowPart, '\0');
    ULONG read = 0;
    if (FAILED(sink->Read(out.data(), stat.cbSize.LowPart, &read)) || read != out.size()) return {};
    return out;
}

std::string encode(UINT format, const std::string& bytes) {
    if (format == CF_UNICODETEXT) {
        if (bytes.find('\0') != std::string::npos) return {};
        const auto text = to_wide(bytes);
        if (text.empty() && !bytes.empty()) return {};
        std::wstring result;
        for (const auto ch : text) {
            if (ch == L'\n' && (result.empty() || result.back() != L'\r')) result.push_back(L'\r');
            result.push_back(ch);
        }
        return {reinterpret_cast<const char*>(result.c_str()), (result.size() + 1) * sizeof(wchar_t)};
    }
    if (format == CF_HDROP) return file_record(bytes);
    if (format == format_for("text/html")) return html_record(bytes);
    if (format == format_for("text/rtf")) return bytes + '\0';
    return bytes;
}

}  // namespace

std::vector<std::string> win_drop_files(HDROP drop) {
    const UINT count = drop ? DragQueryFileW(drop, 0xffffffffu, nullptr, 0) : 0;
    if (!count || count > kMaxTransferFiles) return {};
    std::vector<std::string> paths;
    size_t bytes = 0;
    for (UINT i = 0; i < count; ++i) {
        const UINT size = DragQueryFileW(drop, i, nullptr, 0);
        if (!size || size > 32767) return {};
        std::wstring path(size + 1, L'\0');
        if (DragQueryFileW(drop, i, path.data(), size + 1) != size) return {};
        path.resize(size);
        paths.push_back(to_utf8(path));
        bytes += paths.back().size() + 1;
        if (paths.back().empty() || bytes > kTransferLimit) return {};
    }
    return paths;
}

bool win_clipboard_set(HWND window, const ClipboardData& formats) {
    if (!window || formats.empty()) return false;
    std::vector<std::pair<UINT, GlobalBlock>> prepared;
    std::vector<ByteCount> sizes;
    auto add = [&](UINT fmt, const std::string& bytes) {
        if (!fmt || bytes.empty() || bytes.size() > kTransferLimit + 512 ||
            std::any_of(prepared.begin(), prepared.end(), [=](const auto& p) { return p.first == fmt; }))
            return false;
        auto block = copy_block(bytes);
        if (!block) return false;
        prepared.emplace_back(fmt, std::move(block));
        sizes.push_back({fmt, static_cast<uint32_t>(bytes.size())});
        return true;
    };
    const std::string* png = nullptr;
    const std::string* dib = nullptr;
    for (const auto& [mime, bytes] : formats) {
        if (mime == "image/png") png = &bytes;
        if (mime == "image/x-dib") dib = &bytes;
        const UINT fmt = format_for(mime);
        if (!add(fmt, encode(fmt, bytes))) return false;
    }
    if (png && !dib && !add(CF_DIB, convert_image(*png, false))) return false;
    if (dib && !png && !add(format_for("image/png"), convert_image(*dib, true))) return false;
    if (png && dib) {
        std::string bmp;
        if (!png->starts_with("\x89PNG\r\n\x1a\n") || !as_bmp(*dib, bmp)) return false;
    }
    if (!add(sizes_format(), std::string(reinterpret_cast<const char*>(sizes.data()),
                                         sizes.size() * sizeof(ByteCount)))) return false;

    // Finish conversions and all allocations before modifying the clipboard.
    OpenClipboardScope access(window);
    if (!access.open || !EmptyClipboard()) return false;
    for (auto& [fmt, block] : prepared) {
        if (!SetClipboardData(fmt, block.get())) {
            EmptyClipboard();
            return false;
        }
        block.release();
    }
    return true;
}

bool win_clipboard_get(const std::string& mime, std::string& result) {
    const UINT fmt = format_for(mime);
    std::string bytes;
    {
        OpenClipboardScope access(nullptr);
        if (!access.open || !fmt) return false;
        if (fmt == CF_HDROP) {
            const auto paths = win_drop_files(static_cast<HDROP>(GetClipboardData(CF_HDROP)));
            result.clear();
            for (const auto& path : paths) result.append(path).push_back('\0');
            return !paths.empty();
        }
        bytes = read_block(fmt);
        if (bytes.empty() && mime == "image/png") bytes = read_block(CF_DIB);
        if (bytes.empty() && fmt == CF_DIB) bytes = read_block(format_for("image/png"));
    }
    if (bytes.empty()) return false;
    if (fmt == CF_UNICODETEXT) {
        if (bytes.size() % sizeof(wchar_t)) return false;
        std::wstring value(bytes.size() / sizeof(wchar_t), L'\0');
        std::memcpy(value.data(), bytes.data(), bytes.size());
        const auto end = value.find(L'\0');
        if (end == std::wstring::npos) return false;
        value.resize(end);
        std::string text = to_utf8(value);
        result.clear();
        for (size_t i = 0; i < text.size(); ++i) {
            if (text[i] == '\r') {
                result.push_back('\n');
                if (i + 1 < text.size() && text[i + 1] == '\n') ++i;
            } else result.push_back(text[i]);
        }
    } else if (mime == "text/html") {
        result = html_fragment(bytes);
    } else if (fmt == format_for("text/rtf")) {
        while (!bytes.empty() && !bytes.back()) bytes.pop_back();
        result = std::move(bytes);
    } else if (mime == "image/png" && !bytes.starts_with("\x89PNG\r\n\x1a\n")) {
        result = convert_image(bytes, true);
    } else if (fmt == CF_DIB && bytes.starts_with("\x89PNG\r\n\x1a\n")) {
        result = convert_image(bytes, false);
    } else {
        result = std::move(bytes);
    }
    return !result.empty();
}

}  // namespace alg

namespace algrich::win32 {

uint32_t clipboard_sequence() {
    return GetClipboardSequenceNumber();
}

std::string decode_codepage(std::string_view bytes, int codepage) {
    return alg::to_utf8(alg::to_wide(bytes, static_cast<UINT>(codepage)));
}

std::string encode_codepage(std::string_view utf8, int codepage) {
    const auto wide = alg::to_wide(utf8);
    if (wide.empty()) return {};
    const int count = static_cast<int>(wide.size());
    BOOL substituted = FALSE;
    const int bytes = WideCharToMultiByte(codepage, WC_NO_BEST_FIT_CHARS, wide.data(), count,
                                          nullptr, 0, nullptr, &substituted);
    if (bytes <= 0 || substituted) return {};
    std::string result(static_cast<size_t>(bytes), '\0');
    if (!WideCharToMultiByte(codepage, WC_NO_BEST_FIT_CHARS, wide.data(), count,
                             result.data(), bytes, nullptr, &substituted) || substituted) return {};
    return result;
}

}  // namespace algrich::win32
