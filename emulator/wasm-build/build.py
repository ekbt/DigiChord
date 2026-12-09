"""Rebuild emulator/DigiChord-emulator.html from the template, the JS engine and omnichord.wasm.

1. Compile omnichord.wasm (see the README, "Rebuild the emulator").
2. Run: python3 emulator/wasm-build/build.py path/to/omnichord.wasm
"""
import base64, pathlib, sys

here = pathlib.Path(__file__).resolve().parent
wasm = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "omnichord.wasm").read_bytes()
page = (here / "page.template.html").read_text()
page = page.replace("/*ENGINE*/", (here / "engine.js").read_text())
page = page.replace("__WASM_B64__", base64.b64encode(wasm).decode())
(here.parent / "DigiChord-emulator.html").write_text(page)
print("wrote", here.parent / "DigiChord-emulator.html")
