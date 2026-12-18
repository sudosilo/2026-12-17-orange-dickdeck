#!/bin/sh
# GREEN PHONE EDIT
# Builds web/launcher.html from the same launcher.h the deck runs. Needs: pip install ziglang
set -e
cd "$(dirname "$0")/.."
python3 -m ziglang c++ --target=wasm32-wasi -mexec-model=reactor -Oz -fno-exceptions -s \
  -Wl,--export=start,--export=frame,--export=card,--export=jump,--export=where,--export=name \
  -o /tmp/dickdeck-launcher.wasm preview/preview.cpp
python3 -c "
import base64
p=open('preview/page.html').read().replace('@@WASM@@',base64.b64encode(open('/tmp/dickdeck-launcher.wasm','rb').read()).decode())
open('web/launcher.html','w').write(p)"
