#!/usr/bin/env python3
"""Pack the ST("...") texts of steps.cc into steps_text.h.

Usage:
    python3 tools/catpack.py SRC OUT ST PREFIX SP [--check]

SRC is a C++ file (or a file it includes) containing ST("literal") texts,
OUT is the generated header, ST is the macro whose literals are packed,
PREFIX is the prefix used for the generated names (the engine expects `st`),
and SP is the companion macro whose texts stay literal (accepted for the
historical command line, not packed here).

The generated header keeps the pair tables the engine's unpacking code
expects.  No byte pairs are selected in this build, so st_code is all zero and
st_pair has one empty row; the texts are stored as null-terminated bytes
sorted lexicographically, with one FNV-1a 32-bit key and one offset per text.

--check generates the header in memory and exits nonzero when it differs from
OUT, without writing OUT.

SPDX-License-Identifier: GPL-3.0-or-later
"""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parent.parent


def fail(message):
    print("catpack: " + message, file=sys.stderr)
    sys.exit(2)


def display_path(path):
    """The path as the repository sees it, for the header comment."""
    try:
        return path.resolve().relative_to(ROOT).as_posix()
    except ValueError:
        return path.as_posix()


def decode_c_string(raw):
    """Decode a C string literal's contents (without its quotes) to bytes."""
    out = bytearray()
    i = 0
    escapes = {
        "a": 7, "b": 8, "f": 12, "n": 10, "r": 13, "t": 9, "v": 11,
        "\\": 92, "'": 39, '"': 34, "?": 63,
    }
    while i < len(raw):
        c = raw[i]
        if c != "\\":
            out.extend(c.encode("utf-8"))
            i += 1
            continue
        i += 1
        if i >= len(raw):
            fail("a string literal ends in a backslash")
        c = raw[i]
        if c == "\n":                       # a line continuation
            i += 1
            continue
        if c == "x":
            j = i + 1
            while j < len(raw) and raw[j] in "0123456789abcdefABCDEF":
                j += 1
            if j == i + 1:
                fail("a \\x escape has no hex digits")
            out.append(int(raw[i + 1:j], 16) & 0xFF)
            i = j
            continue
        if c in "01234567":
            j = i
            while j < len(raw) and j < i + 3 and raw[j] in "01234567":
                j += 1
            out.append(int(raw[i:j], 8) & 0xFF)
            i = j
            continue
        if c in escapes:
            out.append(escapes[c])
            i += 1
            continue
        # An unknown escape: keep the escaped character, as a compiler would.
        out.extend(c.encode("utf-8"))
        i += 1
    return bytes(out)


def scan_literals(source, macro):
    """Yield the decoded bytes of every macro("...") in C++ source."""
    texts = []
    i = 0
    n = len(source)

    def skip_string(i):
        """Return the raw content and the index after a string literal."""
        if source[i] != '"':
            return None, i
        i += 1
        start = i
        raw = []
        while i < n:
            c = source[i]
            if c == "\\":
                if i + 1 < n:
                    raw.append(c)
                    raw.append(source[i + 1])
                    i += 2
                    continue
                fail("unterminated escape in a string literal")
            if c == '"':
                raw.append("")
                return "".join(raw), i + 1
            raw.append(c)
            i += 1
        fail("unterminated string literal")

    while i < n:
        c = source[i]
        if c == "/" and i + 1 < n and source[i + 1] == "/":
            i += 2
            while i < n and source[i] != "\n":
                i += 1
            continue
        if c == "/" and i + 1 < n and source[i + 1] == "*":
            i += 2
            end = source.find("*/", i)
            if end < 0:
                fail("unterminated comment")
            i = end + 2
            continue
        if c == '"':
            _, i = skip_string(i)
            continue
        if c == "'":
            i += 1
            while i < n and source[i] != "'":
                i += 2 if source[i] == "\\" else 1
            i += 1
            continue
        if c.isalpha() or c == "_":
            start = i
            i += 1
            while i < n and (source[i].isalnum() or source[i] == "_"):
                i += 1
            if source[start:i] != macro:
                continue
            j = i
            while j < n and source[j].isspace():
                j += 1
            if j >= n or source[j] != "(":
                continue
            j += 1
            while j < n and source[j].isspace():
                j += 1
            if j >= n or source[j] != '"':
                continue
            raw, j = skip_string(j)
            parts = [raw]
            # C concatenates adjacent string literals; accept "a" "b" too.
            while True:
                k = j
                while k < n and source[k].isspace():
                    k += 1
                if k < n and source[k] == '"':
                    more, j = skip_string(k)
                    parts.append(more)
                else:
                    break
            texts.append(b"".join(decode_c_string(part) for part in parts))
            i = j
            continue
        i += 1
    return texts


def rule_ids_from_source(source):
    """The stable rule identifiers, in R_* enum order, without their R_."""
    match = re.search(r"enum\s*\{(.*?)\bR_NRULES\s*\};", source, re.S)
    if not match:
        fail("no R_* rule enum found")
    block = re.sub(r"/\*.*?\*/", "", match.group(1), flags=re.S)
    block = re.sub(r"//[^\n]*", "", block)
    names = re.findall(r"\bR_[A-Z0-9_]+\b", block)
    ids = [name[2:].lower() for name in names]
    if len(ids) != len(set(ids)):
        fail("duplicate rule identifiers in the R_* enum")
    if not ids:
        fail("the R_* enum is empty")
    return ids


def fnv1a(text):
    h = 2166136261
    for byte in text:
        h ^= byte
        h = (h * 16777619) & 0xFFFFFFFF
    return h


def octal_lines(data):
    """The C string literal for data, 18 bytes per source line."""
    lines = []
    for start in range(0, len(data), 18):
        chunk = data[start:start + 18]
        body = "".join("\\%03o" % byte for byte in chunk)
        last = start + 18 >= len(data)
        lines.append('  "' + body + '"' + (";" if last else ""))
    return "\n".join(lines)


def generate(source_path, output_path, macro, prefix):
    source = source_path.read_text(encoding="utf-8")
    found = scan_literals(source, macro)
    texts = sorted(set(found))
    if not texts:
        fail("no " + macro + '("...") texts found')
    if len(texts) > 65535:
        fail("too many texts for unsigned short offsets")
    if max(len(text) for text in texts) > 255:
        fail("a text is longer than 255 bytes")
    rule_ids = rule_ids_from_source(source)
    keys = [fnv1a(text) for text in texts]
    offsets = []
    data = bytearray()
    for text in texts:
        if len(data) > 65535:
            fail("packed texts exceed the unsigned short offset range")
        offsets.append(len(data))
        data.extend(text)
        data.append(0)
    if len(data) > 65535:
        fail("packed texts exceed the unsigned short offset range")

    plain = sum(len(text) for text in texts)
    header = []
    header.append("// %s - written by tools/catpack.py from %s's %s(\"...\") texts: do not"
                  % (output_path.name, display_path(source_path), macro))
    header.append("// edit (edit %s and run tools/catpack.py; scripts/build_v15.sh does).  %d texts,"
                  % (source_path.name, len(texts)))
    header.append("// %d bytes of text in %d on the calculator (%s_keys and %s_offs serve the compiler only)"
                  % (len(data), plain, prefix, prefix))
    header.append("#define ST_N %d" % len(texts))
    header.append("#define ST_MAX %d" % max(len(text) for text in texts))
    header.append("// a byte that stands for a pair: its number in st_pair plus 1, else 0 (a byte as it is)")
    header.append("static const unsigned char st_code[256] = {%s};"
                  % ",".join(["0"] * 256))
    header.append("static const unsigned char st_pair[1][2] = {{0,0}};")
    header.append("static const char st_text[] =")
    header.append(octal_lines(bytes(data)))
    header.append("// stable rule identifiers, one per R_* enum entry in steps.cc")
    header.append("#define RULE_N %d" % len(rule_ids))
    header.append("static const char * const st_rule_ids[RULE_N] = {")
    for start in range(0, len(rule_ids), 8):
        chunk = rule_ids[start:start + 8]
        suffix = "," if start + 8 < len(rule_ids) else ""
        header.append("  " + ",".join('"%s"' % rule for rule in chunk) + suffix)
    header.append("};")
    header.append("// each text's FNV-1a hash (32 bits) and where its packed text starts")
    header.append("static constexpr unsigned long st_keys[ST_N] = {%s};"
                  % ",".join("%dul" % key for key in keys))
    header.append("static constexpr unsigned short st_offs[ST_N] = {%s};"
                  % ",".join(str(offset) for offset in offsets))
    return "\n".join(header) + "\n"


def main():
    args = sys.argv[1:]
    check = False
    if "--check" in args:
        args = [arg for arg in args if arg != "--check"]
        check = True
    if len(args) != 5:
        fail("usage: catpack.py SRC OUT ST PREFIX SP [--check]")
    source_path, output_path = Path(args[0]), Path(args[1])
    macro, prefix, _sp = args[2], args[3], args[4]
    if not re.match(r"^[A-Za-z_][A-Za-z0-9_]*$", macro):
        fail("invalid ST macro name: " + macro)
    if not re.match(r"^[A-Za-z_][A-Za-z0-9_]*$", prefix):
        fail("invalid prefix: " + prefix)
    if not source_path.is_file():
        fail("no such source file: " + str(source_path))
    text = generate(source_path, output_path, macro, prefix)
    current = output_path.read_text(encoding="utf-8") if output_path.is_file() else None
    if check:
        if current != text:
            print("catpack: %s is out of date; run python3 tools/catpack.py %s %s %s %s %s"
                  % (display_path(output_path), display_path(source_path),
                     display_path(output_path), macro, prefix, _sp),
                  file=sys.stderr)
            sys.exit(1)
        print("catpack: %s is up to date" % display_path(output_path))
        return
    output_path.write_text(text, encoding="utf-8")


if __name__ == "__main__":
    main()
