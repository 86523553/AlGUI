#!/usr/bin/env python3
"""从公共头生成 docs/API.md。使用 --check 可验证当前索引。"""
from __future__ import annotations

import glob
import os
import re
import sys

if hasattr(sys.stdout, "reconfigure"):
    sys.stdout.reconfigure(encoding="utf-8", errors="replace")


HEADER_ORDER = ["algui.h", "algui_extras.h"]

DECL_START_RE = re.compile(r"^\s*ALG_API\b")
HANDLE_RE = re.compile(r"^\s*typedef\s+struct\s+(alg_\w+)\s+\1\s*;", re.MULTILINE)
VALUE_HANDLE_RE = re.compile(r"^\s*typedef\s+uint64_t\s+(alg_\w+)\s*;", re.MULTILINE)
CONST_RE = re.compile(r"^\s*#define\s+(ALG_[A-Z0-9_]+)\s+(.+?)\s*$", re.MULTILINE)


def repo_root() -> str:
    return os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def parse_header(path: str):
    """返回 (decls, handles, consts)。decl = (name, 单行化原型, 所属模块)。"""
    with open(path, "r", encoding="utf-8", errors="replace") as fh:
        text = fh.read()

    decls = []
    lines = text.splitlines()
    i = 0
    while i < len(lines):
        if DECL_START_RE.match(lines[i]):
            buf = [lines[i]]
            while ";" not in buf[-1] and i + 1 < len(lines):
                i += 1
                buf.append(lines[i])
            proto = " ".join(x.strip() for x in buf)
            proto = re.sub(r"\s+", " ", proto).strip()
            m = re.search(r"\b((?:alg|algui)_[A-Za-z0-9_]+)\s*\(", proto)
            if m:
                name = m.group(1)
                parts = name.split("_")
                module = parts[1] if len(parts) > 2 else parts[0]
                decls.append((name, proto, module))
        i += 1

    handles = [(h, "64 位句柄，按值传递，0 表示无效") for h in sorted(set(VALUE_HANDLE_RE.findall(text)))]
    handles += [(h, "不完整结构体，通过指针传递") for h in sorted(set(HANDLE_RE.findall(text)))]
    consts = sorted(set(CONST_RE.findall(text)))
    return decls, handles, consts


def render(root: str) -> str:
    headers = []
    for name in HEADER_ORDER:
        p = os.path.join(root, "include", "algui", name)
        if os.path.isfile(p):
            headers.append(p)
    for p in sorted(glob.glob(os.path.join(root, "include", "algui", "*.h"))):
        if p not in headers:
            headers.append(p)

    all_decls, all_handles, all_consts = [], [], []
    per_header = []
    for p in headers:
        d, h, c = parse_header(p)
        per_header.append((os.path.basename(p), d))
        all_decls += d
        all_handles += h
        all_consts += c

    out = []
    out.append("# AlGUI 公共 C 接口索引\n")
    out.append("函数按头文件和名称前缀分组。参数说明见[公共头文件](../include/algui)，接入步骤见[上手教程](getting-started.md)。\n")
    out.append(f"合计 **{len(all_decls)} 个函数**、{len(all_handles)} 个不透明句柄类型、{len(all_consts)} 个 `ALG_*` 常量。\n")

    out.append("## 不透明句柄类型\n")
    if all_handles:
        out.append("| 类型 | 说明 |")
        out.append("|---|---|")
        for h, description in all_handles:
            out.append(f"| `{h}` | {description} |")
    else:
        out.append("（无）")
    out.append("")

    for header_name, decls in per_header:
        if not decls:
            continue
        by_module: dict[str, list] = {}
        for name, proto, module in decls:
            by_module.setdefault(module, []).append((name, proto))
        out.append(f"## `{header_name}`\n")
        for module in sorted(by_module):
            items = sorted(by_module[module])
            out.append(f"### {module}（{len(items)}）\n")
            out.append("| 函数 | 原型 |")
            out.append("|---|---|")
            for name, proto in items:
                proto_esc = proto.replace("|", "\\|")
                out.append(f"| `{name}` | `{proto_esc}` |")
            out.append("")

    if all_consts:
        out.append("## `ALG_*` 常量\n")
        out.append("| 常量 | 值 |")
        out.append("|---|---|")
        for k, v in all_consts:
            out.append(f"| `{k}` | `{v.strip()}` |")
        out.append("")
    return "\n".join(out) + "\n"


def main() -> int:
    root = repo_root()
    text = render(root)
    target = os.path.join(root, "docs", "API.md")
    if "--check" in sys.argv:
        if not os.path.isfile(target):
            print("API 文档不存在：docs/API.md（运行 python tools/gate/gen_api_doc.py 生成）")
            return 1
        with open(target, "r", encoding="utf-8", errors="replace") as fh:
            cur = fh.read()
        if cur != text:
            print("API 文档已过期：docs/API.md 与 include/algui/*.h 不一致")
            print("  运行 python tools/gate/gen_api_doc.py 重新生成")
            return 1
        print("API 文档与头文件同步 ✔")
        return 0

    os.makedirs(os.path.dirname(target), exist_ok=True)
    with open(target, "w", encoding="utf-8", newline="\n") as fh:
        fh.write(text)
    print(f"已生成 {os.path.relpath(target, root)}"
          f"（{text.count('| `')} 行条目，{len(text)} 字节）")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
