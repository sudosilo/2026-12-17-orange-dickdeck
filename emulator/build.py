#!/usr/bin/env python3
# ORANGE PHONE EDIT
# Builds the Dick Deck emulator: the menu and every game on the site, compiled for the browser from the same source the deck runs.
# Needs: pip install ziglang==0.13.0, npm install binaryen@132.0.0, and the source of GFX Library for Arduino.
# Usage: build.py GFX_SRC OUT_DIR [--ascend ASCEND_REPO] [--bins SITE_GAMES_DIR] [--only NAME]
import argparse, concurrent.futures, glob, json, os, re, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
ap = argparse.ArgumentParser()
ap.add_argument("gfx"); ap.add_argument("out")
ap.add_argument("--ascend"); ap.add_argument("--bins"); ap.add_argument("--only")
A = ap.parse_args()
GFX = os.path.abspath(A.gfx)
OUT = os.path.abspath(A.out)
WASM_OPT = os.environ.get("WASM_OPT") or shutil.which("wasm-opt") or sys.exit("wasm-opt is missing")
TMP = tempfile.mkdtemp()
ZIG = [sys.executable, "-m", "ziglang", "c++", "--target=wasm32-wasi", "-mexec-model=reactor", "-Os", "-std=gnu++17", "-fno-exceptions", "-fno-rtti", "-w",
       "-DZIGBEE_MODE_ZCZR", "-I" + HERE + "/hal", "-I" + GFX]

# what the Arduino builder does to a sketch: declare every function up front
FN = re.compile(r"^(?!(?:struct|class|enum|union|namespace|typedef|template|else|return|if|for|while|extern|static_assert)\b)([A-Za-z_][\w:<>,\* &]*?[\s\*&])([A-Za-z_]\w*)\(([^;{}]*)\)\s*\{", re.M)
def sketch(path):
    src = open(path, encoding="utf-8").read()
    fns = list(FN.finditer(src))
    if not fns: return "#include <Arduino.h>\n" + src
    protos = "".join(f"{m[1]}{m[2]}({re.sub(r'=[^,)]*', '', m[3])});\n" for m in fns if "(" not in m[3])
    at = fns[0].start()
    line = src.count("\n", 0, at) + 1
    return f'#include <Arduino.h>\n#line 1 "{path}"\n' + src[:at] + protos + f'#line {line} "{path}"\n' + src[at:]

def run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode: raise RuntimeError(" ".join(cmd[-3:]) + "\n" + r.stderr[-6000:])

def shared():
    objs = []
    for src in [HERE + "/hal/hal.cpp", GFX + "/Arduino_G.cpp", GFX + "/Arduino_GFX.cpp", GFX + "/Arduino_DataBus.cpp", GFX + "/canvas/Arduino_Canvas.cpp"]:
        o = f"{TMP}/{os.path.basename(src)}.o"
        run(ZIG + ["-c", src, "-o", o]); objs.append(o)
    return objs

def build(id_, folder, objs):
    ino = glob.glob(folder + "/*.ino")[0]
    cpp = f"{TMP}/{id_}.ino.cpp"
    open(cpp, "w").write(sketch(ino))
    raw, wasm = f"{TMP}/{id_}.wasm", f"{OUT}/{id_}.wasm"
    mine = []
    for src in [cpp] + sorted(glob.glob(folder + "/*.cpp")):
        o = f"{TMP}/{id_}-{os.path.basename(src)}.o"
        run(ZIG + ["-I" + folder, "-c", src, "-o", o]); mine.append(o)
    run([sys.executable, "-m", "ziglang", "cc", "--target=wasm32-wasi", "-mexec-model=reactor", "-Os"] + mine + objs +
        ["-o", raw, "-Wl,-z,stack-size=131072", "-Wl,--export=__stack_pointer", "-Wl,--export-table"])
    run([WASM_OPT, raw, "-o", wasm, "-O2", "--enable-bulk-memory", "--enable-mutable-globals", "--enable-sign-ext", "--enable-nontrapping-float-to-int",
         "--asyncify", "--pass-arg=asyncify-imports@deck.hal_delay", "--pass-arg=asyncify-ignore-indirect", "--pass-arg=asyncify-addlist@hal_run", "--strip-debug", "--strip-producers"])
    return os.path.getsize(wasm)

# the site's own game list says what goes on the memory card
page = open(REPO + "/web/index.html", encoding="utf-8").read()
games = []
for m in re.finditer(r'\{ name: "([^"]+)".*?url: "([^"]+)"(.*)', page):
    name, url, rest = m.groups()
    if url.startswith("games/"):
        id_ = url[6:-4]; folder = f"{REPO}/games/{id_}"
    elif A.ascend and "ascend" in url:
        id_ = "ascend"; folder = A.ascend + "/firmware/ascend-mini"
    else: continue
    size = 450000
    b = f"{A.bins}/{id_}.bin" if A.bins else ""
    if b and os.path.exists(b): size = os.path.getsize(b)
    elif "big slot" in rest: size = 1200000
    games.append(dict(id=id_, name=name, size=size, side=bool(re.search("held sideways", rest, re.I)), folder=folder))

os.makedirs(OUT, exist_ok=True)
objs = shared()
jobs = [("dickdeck", REPO + "/firmware/dickdeck")] + [(g["id"], g["folder"]) for g in games]
if A.only: jobs = [j for j in jobs if j[0] in A.only.split(",")]
bad = set()
with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as ex:
    for (id_, _), f in [(j, ex.submit(build, *j, objs)) for j in jobs]:
        try: print(id_, f.result(), flush=True)
        except Exception as e: bad.add(id_); print(f"::warning::{id_} is not in the emulator, it did not compile\n", e, flush=True)
json.dump([{k: v for k, v in g.items() if k != "folder"} for g in games if g["id"] not in bad], open(OUT + "/games.json", "w"))
shutil.rmtree(TMP)
# one broken game should not take the rest of the site down, but a broken menu means there is no emulator
sys.exit(1 if "dickdeck" in bad else 0)
