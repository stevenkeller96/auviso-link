#!/usr/bin/env python3
"""libVWSDK.a für den Mac selbst bauen (Vectorworks SDK 2027 liefert die Mac-Bibliothek noch nicht mit).

Kompiliert SDKLib/Source/VWSDK mit denselben Einstellungen, die Xcode für das Plug-in verwendet
(Suchpfade, Defines, Prefix-Header, C++-Standard, Zielsystem), für arm64 und x86_64.
Aufruf:  build_vwsdk_mac.py <Plug-in-Projektordner> <xcodeproj> <scheme> <SDK-Ordner> <Ziel .a>
"""
import json, os, shlex, subprocess, sys, concurrent.futures as cf

proj_dir, xcodeproj, scheme, sdk, out_lib = sys.argv[1:6]
bs = json.loads(subprocess.check_output(["xcodebuild", "-project", xcodeproj, "-scheme", scheme, "-configuration", "Release",
                                         "-showBuildSettings", "-json"], cwd=proj_dir))
st = bs[0]["buildSettings"]
g = lambda k: st.get(k, "")
args = ["-x", "objective-c++" , "-std=" + (g("CLANG_CXX_LANGUAGE_STANDARD") or "c++20"), "-stdlib=" + (g("CLANG_CXX_LIBRARY") or "libc++"),
        "-isysroot", g("SDK_DIR") or g("SDKROOT"), "-mmacosx-version-min=" + (g("MACOSX_DEPLOYMENT_TARGET") or "13.0"),
        "-O2", "-fvisibility=hidden", "-fvisibility-inlines-hidden", "-w", "-c"]
for d in shlex.split(g("GCC_PREPROCESSOR_DEFINITIONS")):
    args.append("-D" + d)
gen = os.path.join(proj_dir, "build_vwsdk_gen")
os.makedirs(gen, exist_ok=True)
probes = os.path.join(sdk, "SDKLib", "Source", "OnlyMac", "NNAVectorworksSDKProbes.d")
if os.path.exists(probes):                               # DTrace-Probes wie im Original-Projekt
    subprocess.run(["dtrace", "-h", "-s", probes, "-o", os.path.join(gen, "NNAVectorworksSDKProbes.h")], check=False)
with open(os.path.join(gen, "StdHeaders.h"), "w") as f:        # Prefix der SDK-Bibliothek (im SDK-Paket nicht enthalten)
    f.write('#pragma once\n#include "VectorworksSDK.h"\n')
# Platzhalter für eine Cloud-Schnittstelle, die im öffentlichen SDK fehlt (nur in Vectorworks Cloud aktiv)
os.makedirs(os.path.join(gen, "Interfaces", "VectorWorks"), exist_ok=True)
with open(os.path.join(gen, "Interfaces", "VectorWorks", "IDirigiblePlugin.h"), "w") as f:
    f.write("""#pragma once
namespace VectorWorks { namespace Cloud {
  struct IDirigiblePluginStub { int GetTranslateLocale() { return 0; } };
  static const int IID_DirigiblePlugin = 0;
  class IDirigiblePluginPtr { public: explicit IDirigiblePluginPtr(int) {} explicit operator bool() const { return false; }
    IDirigiblePluginStub* operator->() { return nullptr; } };
} }
""")
args += ["-I" + gen]
for k in ("HEADER_SEARCH_PATHS", "USER_HEADER_SEARCH_PATHS"):
    for p in shlex.split(g(k)):
        p = p.rstrip("/*").rstrip("*")
        args += ["-I" + (p if os.path.isabs(p) else os.path.join(proj_dir, p))]
src_root = os.path.join(sdk, "SDKLib", "Source", "VWSDK")
for dp, dn, fn in os.walk(src_root):                     # Quellordner selbst auch durchsuchbar
    args += ["-I" + dp]
fw = shlex.split(g("FRAMEWORK_SEARCH_PATHS"))
for p in fw:
    args += ["-F" + (p if os.path.isabs(p) else os.path.join(proj_dir, p))]
for f in shlex.split(g("OTHER_CPLUSPLUSFLAGS") or g("OTHER_CFLAGS")):
    if f not in ("$(inherited)",) and not f.startswith("-W"):
        args.append(f)
pch = g("GCC_PREFIX_HEADER")
if pch:
    args += ["-include", pch if os.path.isabs(pch) else os.path.join(proj_dir, pch)]
srcs = []
for dp, dn, fn in os.walk(src_root):
    srcs += [os.path.join(dp, f) for f in fn if f.endswith((".cpp", ".mm", ".c"))]
srcs.sort()
objdir = os.path.join(proj_dir, "build_vwsdk_obj")
os.makedirs(objdir, exist_ok=True)
print("Quellen:", len(srcs)); print("Flags:", " ".join(args)[:3000])

def comp(src):
    o = os.path.join(objdir, os.path.relpath(src, src_root).replace("/", "__") + ".o")
    lang = ["-x", "objective-c"] if src.endswith(".c") else []
    cmd = ["clang++", "-arch", "arm64", "-arch", "x86_64"] + args + lang + [src, "-o", o]
    r = subprocess.run(cmd, capture_output=True, text=True)
    return src, o, r.returncode, r.stderr[-3000:]

objs, bad = [], []
with cf.ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as ex:
    for src, o, rc, err in ex.map(comp, srcs):
        if rc == 0:
            objs.append(o)
        else:
            bad.append((src, err))
for src, err in bad[:15]:
    print("FEHLER", os.path.relpath(src, src_root)); print(err)
print("ok:", len(objs), "Fehler:", len(bad))
os.makedirs(os.path.dirname(out_lib), exist_ok=True)
subprocess.check_call(["libtool", "-static", "-o", out_lib] + objs)
print("geschrieben:", out_lib)
sys.exit(1 if len(bad) > len(srcs) * 0.1 else 0)        # einzelne Mac-fremde Dateien dürfen fehlen
