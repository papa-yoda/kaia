#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
scratch="$(mktemp -d "${TMPDIR:-$PWD/.local}/bloke-ui-preview.XXXXXX")"
trap 'rm -rf "$scratch"' EXIT
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Wpedantic -Werror \
  -I firmware/bloke tests/ui_preview.cpp firmware/bloke/ui.cpp \
  -o "$scratch/ui-preview"
"$scratch/ui-preview" "$scratch"
mkdir -p design/ui/shots
rm -f design/ui/shots/firmware-*.png
python3 - "$scratch" <<'PY'
import pathlib, sys
from PIL import Image

src = pathlib.Path(sys.argv[1])
out = pathlib.Path("design/ui/shots")
for ppm in sorted(src.glob("*.ppm")):
    image = Image.open(ppm).convert("RGB")
    image.save(out / f"firmware-{ppm.stem}.png")
    image.resize((image.width * 3, image.height * 3), Image.NEAREST).save(
        out / f"firmware-{ppm.stem}-3x.png"
    )
print(f"wrote {len(list(src.glob('*.ppm')))} state previews to {out}")
PY
