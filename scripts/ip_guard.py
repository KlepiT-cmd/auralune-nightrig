#!/usr/bin/env python3
"""IP / content guard for CI (CLAUDE.md §2, §8 merge gates).

Fails the build if:
  * a third-party amp/pedal/DAW brand name appears in shipped sources, presets,
    UI or content (internal research notes under docs/research/ and the amp
    name table of ADR 0004 are exempt);
  * SDK, signing or PACE/iLok material is committed;
  * audio content (wav/aiff/flac/nam/ir) exists without a licence file next to it
    or a matching entry in docs/licences/.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SHIPPED = ["core", "modules", "wrappers", "ui", "presets", "content", "tools"]
# "Acoustic" is also a make in BassNames.h, but too ordinary a word to search for: check it by eye.
BRANDS = [
    "fender", "marshall", "vox", "mesa", "boogie", "prs", "peavey", "orange amp", "engl", "bogner", "soldano",
    "friedman", "dumble", "ampeg", "gallien", "hartke", "darkglass", "hiwatt", "laney", "roland", "boss ", "ibanez", "tube screamer", "electro-harmonix",
    "big muff", "pro co", "klon", "line 6", "kemper", "neural dsp", "fractal", "celestion", "jensen", "eminence",
    "shure", "sennheiser", "neumann", "royer", "tr-808", "tr-909", "tr-606", "linndrum", "linn ", "avid", "pro tools",
    "image-line", "fl studio", "fruity", "fabfilter", "pro-q", "soundtoys", "valhalla", "universal audio",
]
# The only files that may name real amplifiers, as plain text (docs/adr/0004-amp-names.md).
NAME_TABLES = {pathlib.PurePath("modules/amp/include/nightrig/amp/HeadNames.h"),
               pathlib.PurePath("modules/bass/include/nightrig/bass/BassNames.h")}
ALLOWED_PHRASES = ["pro tools compatibility", "pro tools (aax)"]  # host names in docs/tests are fine; not shipped strings
FORBIDDEN_PATHS = re.compile(r"(aax[-_]?sdk|vst2[-_]?sdk|(^|[/_-])pace([/_.-]|$)|ilok|wraptool|\.p12$|\.pfx$|\.mobileprovision$)", re.I)
AUDIO_EXT = {".wav", ".aif", ".aiff", ".flac", ".nam", ".ir"}
TEXT_EXT = {".h", ".hpp", ".cpp", ".c", ".json", ".nrpreset", ".txt", ".md", ".cmake"}

def main() -> int:
    errors = []
    for path in ROOT.rglob("*"):
        rel = path.relative_to(ROOT)
        if any(part.startswith(".git") or part.startswith("build") for part in rel.parts):
            continue
        if FORBIDDEN_PATHS.search(str(rel)) and "ip_guard" not in rel.name:
            errors.append(f"forbidden SDK/signing material: {rel}")
        if not path.is_file():
            continue
        if path.suffix.lower() in AUDIO_EXT:
            lic = path.with_suffix(path.suffix + ".licence.md")
            if not lic.exists():
                errors.append(f"audio content without licence file: {rel} (expected {lic.name})")
        if rel.parts[0] in SHIPPED and path.suffix.lower() in TEXT_EXT and rel not in NAME_TABLES:
            text = path.read_text(encoding="utf-8", errors="ignore").lower()
            for brand in BRANDS:
                for m in re.finditer(r"\b" + re.escape(brand.strip()) + r"\b", text):
                    ctx = text[max(0, m.start() - 30): m.end() + 30]
                    if any(a in ctx for a in ALLOWED_PHRASES):
                        continue
                    errors.append(f"third-party brand '{brand.strip()}' in shipped file {rel}")
                    break
    for e in errors:
        print("IP-GUARD:", e)
    print(f"ip_guard: {len(errors)} problem(s)")
    return 1 if errors else 0

if __name__ == "__main__":
    sys.exit(main())
