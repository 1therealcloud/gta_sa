#!/usr/bin/env python3
"""ninja\\build.py [release|debug] [ninja args]  -- vcproj -> build.ninja -> ninja (VS .NET 2003)"""
import re, sys, os, html, subprocess, shutil

VS = r"C:\Program Files (x86)\Microsoft Visual Studio .NET 2003"
HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "..", "source")
VCPROJ = os.path.join(SRC, "gtasa.vcproj")

def attr(b, n):
    m = re.search(r'\b%s="([^"]*)"' % n, b)
    return html.unescape(m.group(1)) if m else None

def rel(d):  # dir given relative to source\ -> relative to ninja\ (build dir)
    return os.path.relpath(os.path.normpath(os.path.join(SRC, d.replace("\\", "/"))), HERE)

S = os.path.relpath(SRC, HERE).replace("\\", "/")  # source dir as seen from ninja\

def esc(p): return p.replace("$", "$$").replace(" ", "$ ").replace(":", "$:")

def gen():
    t = open(VCPROJ, encoding="cp1252").read()
    cfgs = {m.group(1): m.group(0) for m in re.finditer(r'<Configuration\s+Name="(\w+)\|Win32".*?</Configuration>', t, re.S)}
    files = {}
    for m in re.finditer(r'<File\s+RelativePath="([^"]+)">(.*?)</File>', t, re.S):
        p = m.group(1).replace("\\", "/"); p = p[2:] if p.startswith("./") else p
        files[p] = {c.group(1): {k: attr(c.group(2), k) for k in ("UsePrecompiledHeader", "ForcedIncludeFiles")}
                    for c in re.finditer(r'<FileConfiguration\s+Name="(\w+)\|Win32">(.*?)</FileConfiguration>', m.group(2), re.S)}
    srcs = [f for f in files if f.lower().endswith(".cpp")]  # .c files (d3d9raster.c, d3d9texdic.c) skipped: rwcore.lib's are used
    rcs = [f for f in files if f.lower().endswith(".rc")]
    o = ["msvc_deps_prefix = Note: including file:", "",
         "rule cxx\n  command = cl /nologo /c /showIncludes $flags $in /Fo$out\n  deps = msvc",
         "rule pch\n  command = cl /nologo /c /showIncludes $flags /Yc\"stdafx.h\" /Fp$pch $in /Fo$obj\n  deps = msvc",
         "rule rc\n  command = rc $rcflags /fo$out $in",
         "rule link\n  command = link /nologo @$out.rsp\n  rspfile = $out.rsp\n  rspfile_content = $in $linkflags", ""]
    for name, blk in cfgs.items():
        cl = blk[blk.find("VCCLCompilerTool"):blk.find("VCCustomBuildTool")]
        ln = blk[blk.find("VCLinkerTool"):blk.find("VCMIDLTool")]
        dbg = name == "Debug"
        inc = [S] + [rel(d.rstrip("\\/")) for d in attr(cl, "AdditionalIncludeDirectories").split(";") if d]
        rtl = {"0": "/MT", "1": "/MTd", "2": "/MD", "3": "/MDd"}[attr(cl, "RuntimeLibrary")]
        # /Z7 (no shared pdb) so parallel cl works; VS2003 has no /MP
        flags = " ".join([rtl, "/W0", "/GX", "/Z7"] + (["/Od", "/RTC1"] if dbg else ["/O2"])
                         + ["/D" + d for d in attr(cl, "PreprocessorDefinitions").split(";")]
                         + ['/I"%s"' % d for d in inc])
        pch, exe = name + "/stdafx.pch", name + "/gtasa.exe"
        objs, pobj = [], None
        for f in srcs:
            ov = files[f].get(name, {})
            use = ov.get("UsePrecompiledHeader") or attr(cl, "UsePrecompiledHeader")
            fi = ov.get("ForcedIncludeFiles", attr(cl, "ForcedIncludeFiles"))
            fl = flags + (" /FI" + fi if fi and "NOINHERIT" not in fi else "")
            obj = "%s/obj/%s.obj" % (name, os.path.splitext(f)[0])
            if use == "1":
                o += ["build %s %s: pch %s" % (esc(obj), esc(pch), esc(S + '/' + f)), "  flags = " + fl, "  pch = " + pch, "  obj = " + obj]; pobj = obj
            else:
                if use == "3": fl += ' /Yu"stdafx.h" /Fp' + pch
                o += ["build %s: cxx %s%s" % (esc(obj), esc(S + '/' + f), " || " + esc(pch) if use == "3" else ""), "  flags = " + fl]
                objs.append(obj)
        allo = [pobj] + objs
        for f in rcs:
            res = "%s/obj/%s.res" % (name, os.path.splitext(f)[0])
            o += ["build %s: rc %s" % (esc(res), esc(S + '/' + f)),
                  "  rcflags = %s /d%s /dWIN32" % (" ".join('/i"%s"' % d for d in inc), "_DEBUG" if dbg else "NDEBUG")]
            allo.append(res)
        lf = ["/SUBSYSTEM:WINDOWS", "/MACHINE:X86", "/DEBUG", "/OUT:" + exe, "/PDB:%s/gtasa.pdb" % name,
              "/INCREMENTAL:YES" if dbg else "/INCREMENTAL:NO"] + ([] if dbg else ["/OPT:REF", "/OPT:ICF"])
        lf += ['/LIBPATH:"%s"' % rel(d.rstrip("\\/")) for d in attr(ln, "AdditionalLibraryDirectories").split(";") if d]
        # VS2003 passes these itself for a Win32 app; the vcproj has no AdditionalDependencies, so ninja must
        lf += (attr(ln, "AdditionalDependencies") or "kernel32.lib user32.lib gdi32.lib winspool.lib comdlg32.lib "
               "advapi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib").split()
        o += ["build %s: link %s" % (esc(exe), " ".join(map(esc, allo))), "  linkflags = " + " ".join(lf),
              "build %s: phony %s" % (name.lower(), esc(exe)), ""]
    o.append("default release")
    open(os.path.join(HERE, "build.ninja"), "w", newline="\n").write("\n".join(o) + "\n")

def vsenv():
    out = subprocess.check_output('cmd /c ""%s\\Common7\\Tools\\vsvars32.bat" >nul && set"' % VS, text=True)
    return {k.upper(): v for k, v in (l.split("=", 1) for l in out.splitlines() if "=" in l)}

if __name__ == "__main__":
    a = sys.argv[1:]
    target = a.pop(0) if a and not a[0].startswith("-") else "release"
    ninja_file = os.path.join(HERE, "build.ninja")
    if not os.path.exists(ninja_file) or max(os.path.getmtime(VCPROJ), os.path.getmtime(__file__)) > os.path.getmtime(ninja_file):
        gen()
    env = vsenv(); env["PATH"] = HERE + os.pathsep + env.get("PATH", "")
    if not shutil.which("cl", path=env["PATH"]):
        sys.exit("cl.exe not found - check VS path in build.py: " + VS)
    sys.exit(subprocess.call(["ninja", "-C", HERE, target] + a, env=env))
