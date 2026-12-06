# Header index, to build the firmware much faster on Windows.
#
# The ESP32 package passes about 390 folders to the compiler and every #include tries them one by one:
# on Windows every miss costs time, and a single file can take tens of seconds.
# Here we create a folder with one file per header, containing only the #include of the full
# path: placed first, the compiler finds everything on the first try. The search order
# (the first folder wins) stays the same.
#
# Headers with #include_next and names made with macros stay with the normal search.
import os, shlex, subprocess, sys

libs, core, variant, gxx, out = sys.argv[1:6]
tokens = shlex.split(open(os.path.join(libs, "flags", "includes"), encoding="utf-8").read())
dirs = [os.path.join(libs, "include", tokens[i + 1]) for i, t in enumerate(tokens) if t == "-iwithprefixbefore"]
dirs += [os.path.join(libs, "qio_opi", "include"), core, variant]
v = subprocess.run([gxx, "-fno-rtti", "-E", "-x", "c++", "-v", "nul"],
                   capture_output=True, text=True).stderr
system = [os.path.normpath(l.strip()) for l in v.split("search starts here:")[-1].split("End of search")[0].splitlines()
          if l.strip()]
cxx = [d for d in system if os.path.join("include", "c++") in d]   # C++ only: C files must not see them
dirs += [d for d in system if d not in cxx]

seen, made = set(), 0
for d in dirs:
    d = os.path.abspath(d)
    if not os.path.isdir(d):
        continue
    for base, sub, files in os.walk(d):
        if d in system and os.path.join("include", "c++") in base:
            continue
        for f in files:
            if not f.lower().endswith((".h", ".hpp", ".inc", ".def")):
                continue
            full = os.path.join(base, f)
            rel = os.path.relpath(full, d).lower().replace("\\", "/")
            if rel in seen:
                continue
            seen.add(rel)
            if any(os.path.exists(os.path.join(c, rel)) for c in cxx):   # stdlib.h, math.h...: wrapped by C++
                continue
            with open(full, encoding="utf-8", errors="replace") as h:
                if "include_next" in h.read():
                    continue
            p = os.path.join(out, os.path.relpath(full, d))
            text = '#include "%s"\n' % full.replace("\\", "/")
            made += 1
            if os.path.exists(p) and open(p).read() == text:
                continue
            os.makedirs(os.path.dirname(p), exist_ok=True)
            with open(p, "w") as h:
                h.write(text)

# Standard C++ headers (vector, string, bits/...): in a separate folder, only for C++ files
for d in map(os.path.abspath, cxx):
    for base, sub, files in os.walk(d):
        if d == os.path.abspath(cxx[0]) and "xtensa-esp-elf" in os.path.relpath(base, d):
            continue
        for f in files:
            full = os.path.join(base, f)
            rel = os.path.relpath(full, d)
            p = os.path.join(out + "_cpp", rel)
            if rel.lower().replace("\\", "/") in seen or os.path.exists(p) or not os.path.splitext(f)[1] in ("", ".h", ".tcc"):
                continue
            with open(full, encoding="utf-8", errors="replace") as h:
                if "include_next" in h.read():
                    continue
            os.makedirs(os.path.dirname(p), exist_ok=True)
            made += 1
            with open(p, "w") as h:
                h.write("#include \"%s\"" % full.replace(chr(92), "/") + chr(10))
print("Header index: %d folders, %d files" % (len(dirs), made))
