#!/bin/sh
# Картинки экранов без платы: ./make_preview.sh [папка]. Нужны g++ и Python с Pillow.
set -e
cd "$(dirname "$0")"
out=${1:-out}
mkdir -p "$out"
g++ -std=c++17 -Wall -Wextra -fsanitize=address,undefined -g -Istubs -I../../3.2.36 preview.cpp -o "$out/preview"
"$out/preview" "$out"
python3 - "$out" <<'P'
import glob, os, sys
from PIL import Image
out = sys.argv[1]
names = "boot boot2 two number temp host hostlong hostap worst one water heat alarm weak reminder strip strip2 info1 info2 info0 search menu confirm code update".split()
sizes = sorted({os.path.basename(p).split("_")[0] for p in glob.glob(out + "/*.ppm")})
for s in sizes:
    w, h = map(int, s.split("x"))
    k = 2
    sheet = Image.new("RGB", (5 * (w * k + 16) + 16, -(-len(names) // 5) * (h * k + 16) + 16), (110, 110, 110))
    for i, n in enumerate(names):
        im = Image.open(f"{out}/{s}_{n}.ppm").resize((w * k, h * k), Image.NEAREST)
        sheet.paste(im, (16 + i % 5 * (w * k + 16), 16 + i // 5 * (h * k + 16)))
    sheet.save(f"{out}/{s}.png")
P
rm -f "$out"/*.ppm "$out/preview"
