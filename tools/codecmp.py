#!/usr/bin/env python3
"""
Compare the firmware's machine code between a git revision and the
working tree, function by function.

    python3 tools/codecmp.py [--old REV] [--diff]     (or: make codecmp)

The old revision is built from a clean export with the same compiler and
flags, then every object file in build/ is compared with its old
counterpart:

  * code: each function's disassembly *with relocations* (objdump -dr),
    so a changed call target or a changed global/constant address counts
    as a difference, not just changed instructions;
  * data: every allocated non-code section (.rodata*, .data*, .bss*,
    .isr_vector): contents and relocations.

Debug info, symbol tables and file layout are ignored: they change
whenever a line moves, without changing what runs.

If a function compiles to identical machine code in both versions, its
behaviour is unchanged. Functions listed as differing need other
evidence (tests, review); this tool only says where to look.
"""
import argparse
import difflib
import os
import re
import shutil
import subprocess
import sys

OBJDUMP = os.environ.get("OBJDUMP", "arm-none-eabi-objdump")
BUILD = "build"
WORK = os.path.join(BUILD, "codecmp")

FUNC_RE = re.compile(r"^[0-9a-f]+ <(.+)>:$")
INSN_RE = re.compile(r"^\s+[0-9a-f]+:\t(.*)$")
RELOC_RE = re.compile(r"^\s+[0-9a-f]+: (R_\S+\s+.*)$")
# "12 <uart_puts+0x12>" -> "<uart_puts+0x12>": drop the absolute address,
# keep the symbolic target (stable unless the code really changed).
ADDR_RE = re.compile(r"\b[0-9a-f]+ (<[^>]*>)")


def run(cmd, **kw):
    return subprocess.run(cmd, check=True, text=True,
                          stdout=subprocess.PIPE, **kw).stdout


def functions(obj):
    """{function name: [normalised instruction and relocation lines]}"""
    funcs, cur = {}, None
    for line in run([OBJDUMP, "-dr", "--no-show-raw-insn", obj]).splitlines():
        m = FUNC_RE.match(line)
        if m:
            cur = m.group(1)
            funcs[cur] = []
            continue
        if cur is None:
            continue
        m = RELOC_RE.match(line)
        if m:
            funcs[cur].append("    reloc " + " ".join(m.group(1).split()))
            continue
        m = INSN_RE.match(line)
        if m:
            funcs[cur].append(ADDR_RE.sub(r"\1", m.group(1)).rstrip())
    return funcs


def data_sections(obj):
    """{section name: contents + relocations} for allocated non-code sections.
    A trailing ".N" (GCC's suffix for function-local statics) is dropped
    from the name, so moving a static table out of a function still
    matches by content."""
    out = run([OBJDUMP, "-h", "-w", obj]).splitlines()
    secs = {}
    for line in out:
        f = line.split()
        if len(f) < 7 or not f[0].isdigit():
            continue
        name, flags = f[1], " ".join(f[6:])
        if "ALLOC" not in flags or "CODE" in flags:
            continue
        if "CONTENTS" in flags:
            body = run([OBJDUMP, "-s", "-r", "-j", name, obj]).splitlines()[4:]
        else:  # .bss: only the size matters
            body = ["size " + f[2]]
        secs[re.sub(r"\.\d+$", "", name)] = body
    return secs


def build_old(rev, make_vars):
    src = os.path.join(WORK, "old")
    shutil.rmtree(src, ignore_errors=True)
    os.makedirs(src)
    archive = subprocess.run(["git", "archive", rev, "src", "linker", "Makefile"],
                             check=True, stdout=subprocess.PIPE).stdout
    subprocess.run(["tar", "-x", "-C", src], input=archive, check=True)
    subprocess.run(["make", "-s", "-C", src] + make_vars, check=True,
                   stdout=subprocess.DEVNULL)
    return os.path.join(src, BUILD)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--old", default="pre-misra",
                    help="git revision to compare against (default: pre-misra)")
    ap.add_argument("--diff", action="store_true",
                    help="print the disassembly diff of each changed function")
    ap.add_argument("make_vars", nargs="*",
                    help="variables passed to make for the old build, e.g. OPT=-O2")
    args = ap.parse_args()

    old_build = build_old(args.old, args.make_vars)
    objs = sorted(f for f in os.listdir(BUILD) if f.endswith(".o"))
    old_objs = sorted(f for f in os.listdir(old_build) if f.endswith(".o"))
    cc = run([OBJDUMP.replace("objdump", "gcc"), "-dumpfullversion"]).strip()
    print(f"Machine code: {args.old} vs working tree (gcc {cc})")

    n_funcs = n_changed = 0
    data_changed = []
    for obj in sorted(set(objs) | set(old_objs)):
        if obj not in objs or obj not in old_objs:
            where = "old" if obj in old_objs else "new"
            print(f"  {obj:16} only in {where} build")
            continue
        old_f = functions(os.path.join(old_build, obj))
        new_f = functions(os.path.join(BUILD, obj))
        changed = []
        for name in sorted(set(old_f) | set(new_f)):
            n_funcs += 1
            a, b = old_f.get(name), new_f.get(name)
            if a != b:
                changed.append((name, a, b))
        n_changed += len(changed)

        old_d = data_sections(os.path.join(old_build, obj))
        new_d = data_sections(os.path.join(BUILD, obj))
        for sec in sorted(set(old_d) | set(new_d)):
            if old_d.get(sec) != new_d.get(sec):
                data_changed.append(f"{obj} {sec}")

        if not changed:
            print(f"  {obj:16} identical ({len(new_f)} functions)")
            continue
        print(f"  {obj:16} {len(changed)} of {len(set(old_f) | set(new_f))} functions differ")
        for name, a, b in changed:
            def count(lines):
                return "-" if lines is None else str(
                    sum(1 for l in lines if not l.startswith("    reloc")))
            print(f"      {name:28} {count(a):>4} -> {count(b):<4} instructions")
            if args.diff:
                for d in difflib.unified_diff(a or [], b or [], "old", "new", lineterm="", n=2):
                    print("        " + d)

    print(f"Code: {n_funcs - n_changed} of {n_funcs} functions identical, {n_changed} differ")
    if data_changed:
        print("Data sections that differ: " + ", ".join(data_changed))
    else:
        print("Data: all sections identical (contents and relocations)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
