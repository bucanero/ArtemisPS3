#!/usr/bin/env python3
"""
Check the Artemis cheat files (docs/codes/*.ncl) against what the GUI
(ArtemisPS3-GUI/src/codes.c) and the plugin (ArtemisPS3-PRX/source/ncl.c)
accept.

  check_codes.py [--summary] [--fix] [codes dir]

Errors are what breaks the GUI (wrong listing, misparsed codes, memory
corruption) or makes a cheat do nothing; warnings are lines the GUI
silently drops.  Exit status 1 if there are errors.  --fix rewrites what is
safe to fix mechanically (see fix_text) and reports the rest.

The format, per code:

    Name
    0 | 1 | T           constant write
    [author]            any line that isn't a code line is dropped
    <type><arg> <address> <value>
    [Z...]value=name;value=name[/Z...]   options for a run of as many Z's
    #

A '#' or '}' anywhere ends the code (the GUI counts them as code ends), a
'{' switches to the old format.
"""
import os
import re
import sys
from collections import Counter, defaultdict

HEX = set("0123456789abcdefABCDEF")
TYPES = set("0124 6ABDEF".replace(" ", ""))     # types the plugin runs
TWO_LINE = set("4B")                             # types that take a second line
LINE_MAX = 999                                   # ShrinkCode copies lines into 1000 bytes
TITLE_ID = re.compile(r"[A-Za-z]{4}[0-9]{5}")

class Report:
    def __init__(self):
        self.items = []                          # (file, line, level, kind, text)

    def add(self, f, line, level, kind, text):
        self.items.append((f, line, level, kind, text))

def gui_line_valid(line):
    """isCodeLineValid(): 0 invalid, 1 valid, 2 valid with junk after the value."""
    spaces = line.count(" ")
    is_text = line[:2] == "1 "
    is_float = line[:2] == "2 "
    allowed = HEX | {" ", "\r", "\n"}
    if is_text:
        if spaces < 2:
            return 0
        seen = 0
        for c in line:
            if c == " ":
                seen += 1
            if seen >= 2:
                break
            if c not in allowed:
                return 0
        return 1
    if spaces != 2:
        return 0
    if is_float:
        allowed = allowed | {".", "-"}
    seen = 0
    for c in line:
        if c == " ":
            seen += 1
        if c not in allowed:
            return 2 if seen > 2 else 0
    return 1

def looks_like_code(line):
    """A line meant as a code line (as opposed to an author or a comment)."""
    s = line.strip()
    if len(s) < 4 or s[0].upper() not in TYPES:
        return False
    parts = s.split()
    if len(parts) < 2:
        return False
    hexish = sum(1 for c in parts[1] if c in HEX or c in "Zz")
    return hexish >= max(4, len(parts[1]) - 1)

def parse_options(codes):
    """[Z...]...[/Z...] tags in a code's text: [(id, body, problems)]."""
    out = []
    pos = 0
    while True:
        start = codes.find("[Z", pos)
        if start < 0:
            break
        i = start + 1
        n = 0
        while i < len(codes) and codes[i] == "Z":
            n += 1
            i += 1
        if i >= len(codes) or codes[i] != "]":
            out.append((n, "", ["tag [%s not closed with ]" % ("Z" * n)]))
            pos = i
            continue
        end = codes.find("[/Z", i)
        if end < 0:
            out.append((n, codes[i + 1:], ["no closing [/%s]" % ("Z" * n)]))
            break
        body = codes[i + 1:end]
        problems = []
        m = re.match(r"\[/(Z+)\]", codes[end:])
        if not m:
            problems.append("bad closing tag %r" % codes[end:end + 8])
        elif len(m.group(1)) != n:
            problems.append("[%s] closed by [/%s]" % ("Z" * n, m.group(1)))
        out.append((n, body, problems))
        pos = end + 3
    return out

def check_option_body(n, body):
    problems = []
    if "\n" in body:
        problems.append("option list spans lines")
    if not body:
        return ["empty option list"], []
    # ReadOptionFromLine() makes room for one name per '=' and stores one per
    # ';'-separated entry: an entry without exactly one '=' (a missing ';',
    # "value-name", ";;") writes past its arrays.  A trailing ';' is fine.
    entries = body[:-1].split(";") if body.endswith(";") else body.split(";")
    values = []
    for e in entries:
        if e.count("=") != 1:
            problems.append("option %r is not value=name" % e[:40])
            continue
        v, name = e.split("=")
        # values are inserted as text in place of the Z's (any width, even
        # several fields): the line check after the substitution covers them
        if v and any(c not in HEX for c in v.strip()) and name and all(c in HEX for c in name.strip()):
            problems.append("option %r is name=value (reversed)" % e[:40])
        if not name.strip():
            problems.append("option %r has no name" % v)
        values.append(v)
    return problems, values

def z_runs(line):
    return [len(m.group(0)) for m in re.finditer(r"Z+", line)]

def check_file(path, rep):
    f = os.path.basename(path)
    raw = open(path, "rb").read()
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError:
        rep.add(f, 0, "error", "encoding", "not UTF-8")
        text = raw.decode("latin-1")
    if text.startswith("﻿"):
        rep.add(f, 1, "error", "bom", "UTF-8 BOM (the first code's name starts with it)")
        text = text[1:]
    if "\r" in text:
        rep.add(f, 0, "warning", "crlf", "CR LF line ends")
        text = text.replace("\r\n", "\n").replace("\r", "\n")
    if "\t" in text:
        rep.add(f, 0, "warning", "tab", "tab characters")

    stem = f[:-4] if f.lower().endswith(".ncl") else f
    if not f.endswith(".ncl"):
        rep.add(f, 0, "error", "filename", "not a .ncl file")
    if not TITLE_ID.search(stem):
        rep.add(f, 0, "warning", "no-title-id", "no title ID (XXXX00000) in the file name: not matched to installed games")

    if not text.strip():
        rep.add(f, 0, "error", "empty", "empty file")
        return
    if "{" in text or "}" in text:
        rep.add(f, 0, "error", "old-format", "'{' or '}' (old format, or text the GUI treats as code ends)")

    # codes as ReadNCL() splits them: a code ends at every '#' or '}' (the
    # rest of that line is skipped) and its lines are counted from there,
    # blank lines included: line 0 is the name, line 1 the flag
    lines = text.split("\n")
    if lines and lines[-1] == "":
        lines.pop()
    block = []
    codes = 0
    for no, line in enumerate(lines, 1):
        if "#" in line or "}" in line:
            cut = min(i for i in (line.find("#"), line.find("}")) if i >= 0)
            before = line[:cut].strip()
            if before and before != "*/":
                rep.add(f, no, "error", "hash-in-text",
                        "'%s' inside a line ends the code there: %r" % (line[cut], line[:60]))
            if before:
                block.append((no, line[:cut]))
            check_code(f, block, rep)
            codes += 1
            block = []
            continue
        block.append((no, line))
    if any(l.strip() for _, l in block):
        rep.add(f, block[0][0], "error", "no-end", "last code has no closing '#' (the GUI drops it)")
    if codes == 0:
        rep.add(f, 0, "error", "no-codes", "no codes")

def check_code(f, block, rep):
    # blank lines count as lines for the GUI: the name is line 0 after the
    # previous '#' line, so a blank line there makes the name empty
    if not block:
        return                          # '#' right after '#': an empty code, harmless
    no0 = block[0][0]
    name = block[0][1]
    if not name:
        # the GUI only reads the name on line 0 when it isn't empty: the
        # code keeps a NULL name (crash when it's shown or written)
        rep.add(f, no0, "error", "no-name", "blank line where the code's name should be")
    elif name != name.strip():
        rep.add(f, no0, "warning", "name-space", "spaces around the name %r" % name)
    if len(block) < 2:
        return                          # a name alone: a note (e.g. the game's executable)
    flag = block[1][1].strip()
    if flag not in ("0", "1", "T", "t", "F", "f") and not (flag == "" and len(block) == 2):
        if looks_like_code(block[1][1]):
            rep.add(f, block[1][0], "error", "flag-is-code",
                    "%r: a code line is where the constant-write flag should be (it is lost): %r" % (name.strip(), flag[:40]))
        else:
            rep.add(f, block[1][0], "warning", "bad-flag", "%r: constant-write line %r" % (name.strip(), flag[:30]))

    body = "\n".join(l for _, l in block[2:])
    opts = parse_options(body)
    # ShrinkCode() removes /* ... */ (also across lines) before checking lines
    stripped, in_comment = [], False
    for no, line in block[2:]:
        out = ""
        rest = line
        while rest:
            if in_comment:
                k = rest.find("*/")
                if k < 0:
                    rest = ""
                else:
                    rest = rest[k + 2:]
                    in_comment = False
            else:
                k = rest.find("/*")
                if k < 0:
                    out += rest
                    rest = ""
                else:
                    out += rest[:k]
                    rest = rest[k + 2:]
                    in_comment = True
        stripped.append((no, out))
    by_id = {}
    for n, obody, problems in opts:
        p2, values = check_option_body(n, obody) if not problems else ([], [])
        for p in problems + p2:
            rep.add(f, no0, "error", "options", "%r: %s" % (name.strip(), p))
        by_id.setdefault(n, values)

    # the code lines as the GUI writes them: option placeholders filled in
    # (with each option's first value), option tags removed
    lines = []
    for no, line in stripped:
        if "[Z" in line or "[/Z" in line:
            continue
        s = line
        if looks_like_code(s):
            for r in sorted(set(z_runs(s)), reverse=True):
                if r not in by_id:
                    rep.add(f, no, "warning", "z-no-option",
                            "%r: %s has no [%s] option list" % (name.strip(), "Z" * r, "Z" * r))
                vals = by_id.get(r) or ["0" * r]
                s = re.sub(r"(?<!Z)%s(?!Z)" % ("Z" * r), vals[0], s)
        if s.strip():
            lines.append((no, line, s))

    valid = 0
    i = 0
    while i < len(lines):
        no, line, s = lines[i]
        i += 1
        if len(line) > LINE_MAX:
            rep.add(f, no, "error", "too-long", "line of %d characters (GUI limit %d)" % (len(line), LINE_MAX))
        v = gui_line_valid(s)
        if v == 0:
            if looks_like_code(s):
                why = "trailing space" if s != s.rstrip() else \
                      "leading space" if s != s.lstrip() else \
                      "%d spaces" % s.count(" ") if s.count(" ") != 2 and s[:2] != "1 " else \
                      "not hex"
                rep.add(f, no, "warning", "dropped-line", "%r: code line dropped (%s): %r" % (name.strip(), why, line[:60]))
            continue
        if v == 2:
            rep.add(f, no, "warning", "junk", "%r: text after the value is cut: %r" % (name.strip(), line[:60]))
        t = s[0].upper()
        if t not in TYPES:
            rep.add(f, no, "warning", "type", "%r: code type %r isn't run by the plugin: %r" % (name.strip(), s[0], line[:60]))
        else:
            parts = s.split(" ")
            if t not in "12" and len(parts) >= 3 and len(parts[2]) % 2:
                rep.add(f, no, "warning", "odd-hex", "%r: value with an odd number of digits: %r" % (name.strip(), line[:60]))
            if t in TWO_LINE:
                if i >= len(lines) or gui_line_valid(lines[i][2]) == 0:
                    rep.add(f, no, "warning", "two-line", "%r: type %s needs a second line: %r" % (name.strip(), t, line[:60]))
                else:
                    i += 1
                    valid += 1
        valid += 1
    if valid == 0:
        rep.add(f, no0, "warning", "no-lines", "code %r has no valid code line" % name.strip())

SPLIT_BYTES = 256                                # bytes per line when a long write is split

def fix_text(raw):
    """What can be fixed without guessing; returns (text, [what was fixed])."""
    done = []
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError:
        text = raw.decode("cp1252")         # every non-UTF-8 file so far is Windows-1252
        done.append("Windows-1252 -> UTF-8")
    if text.startswith("\ufeff"):
        text = text[1:]
        done.append("BOM removed")
    if "\r" in text:
        text = text.replace("\r\n", "\n").replace("\r", "\n")
        done.append("CR LF -> LF")

    out = []
    after_end = True                        # at the start of a code (file start, after '#')
    lines = text.split("\n")
    if lines and lines[-1] == "":
        lines.pop()
    i = 0
    while i < len(lines):
        line = lines[i]
        i += 1
        ends = "#" in line or "}" in line
        if after_end and not ends:
            if line.strip() == "":
                done.append("blank line before a code name removed")
                continue
            # name line
            if line != line.strip():
                line = line.strip()
                done.append("spaces around a code name removed")
            out.append(line)
            # the flag line: missing when a code line follows the name
            if i < len(lines) and looks_like_code(lines[i]) and gui_line_valid(lines[i].strip()):
                out.append("0")
                done.append("missing constant-write line added")
            after_end = False
            continue
        if ends:
            after_end = True
            out.append(line)
            continue
        s = line
        # "<code> /* comment */": the GUI strips the comment, leaving a
        # trailing space, and drops the line: the comment goes on its own
        # line before the code (after it would split a type 4/B pair)
        m = re.fullmatch(r"\s*(\S+ \S+ \S+)\s+(/\*.*?\*/)\s*", s)
        if m and looks_like_code(m.group(1)) and m.group(1)[:2] != "1 " and gui_line_valid(m.group(1)) == 1:
            out.append(m.group(2))
            s = m.group(1)
            done.append("comment moved off a code line")
        if looks_like_code(s) and s[:2] != "1 " and s.strip() != s and gui_line_valid(s.strip()) == 1:
            s = s.strip()
            done.append("spaces around a code line removed")
        # a long write: split into writes of SPLIT_BYTES at consecutive addresses
        m = re.fullmatch(r"0 ([0-9A-Fa-f]{1,8}) ([0-9A-Fa-f]+)", s)
        if m and len(s) > LINE_MAX and len(m.group(2)) % 2 == 0:
            addr, val = int(m.group(1), 16), m.group(2)
            step = SPLIT_BYTES * 2
            for k in range(0, len(val), step):
                out.append("0 %08X %s" % (addr + k // 2, val[k:k + step]))
            done.append("long write split into %d lines" % ((len(val) + step - 1) // step))
            continue
        out.append(s)
    if out and not after_end:
        out.append("#")
        done.append("closing '#' added")
    # keep the file's last line end as it was (most files have none)
    end = "\n" if text.endswith("\n") or "closing '#' added" in done else ""
    return "\n".join(out) + end, done

def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    summary = "--summary" in sys.argv
    d = args[0] if args else os.path.join(os.path.dirname(__file__), "..", "docs", "codes")
    rep = Report()
    files = sorted(os.listdir(d))
    if "--fix" in sys.argv:
        fixed = Counter()
        for name in files:
            path = os.path.join(d, name)
            raw = open(path, "rb").read()
            text, done = fix_text(raw)
            if text.encode("utf-8") != raw:
                open(path, "wb").write(text.encode("utf-8"))
                for what in set(done):
                    fixed[what] += 1
        print("fixed:")
        for what, n in fixed.most_common():
            print("  %-45s %d files" % (what, n))
    for name in files:
        check_file(os.path.join(d, name), rep)

    kinds = Counter((lvl, kind) for _, _, lvl, kind, _ in rep.items)
    files_with = defaultdict(set)
    for f, _, lvl, kind, _ in rep.items:
        files_with[(lvl, kind)].add(f)
    if not summary:
        for f, no, lvl, kind, text in rep.items:
            print("%s:%d: %s: [%s] %s" % (f, no, lvl, kind, text))
    print("\n%d files checked" % len(files))
    for (lvl, kind), n in sorted(kinds.items()):
        print("  %-7s %-14s %5d in %d files" % (lvl, kind, n, len(files_with[(lvl, kind)])))
    errors = sum(n for (lvl, _), n in kinds.items() if lvl == "error")
    print("%d errors, %d warnings" % (errors, sum(kinds.values()) - errors))
    return 1 if errors else 0

if __name__ == "__main__":
    sys.exit(main())
