"""Prepare embedded image / icon resources for AnimalPop.

Usage: python tools/prepare_assets.py
Reads the original animal SVG avatars from ../ok and writes:
  resources/avatar-<key>.png   (320x320 RGBA)
  resources/app.ico            (multi-size, generated from the panda avatar)
Also writes resources/app.manifest.
"""
from __future__ import annotations

import io
from pathlib import Path

import cairosvg
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
OK_DIR = ROOT / "ok"
RES = ROOT / "resources"
RES.mkdir(exist_ok=True)

# key -> source svg. Order is gameplay unlock order (level 1 uses the first 6).
AVATARS = [
    ("panda", "02-panda.svg"),
    ("pup", "05-golden-pup.svg"),
    ("cat", "06-gray-cat.svg"),
    ("rabbit", "09-white-rabbit.svg"),
    ("pig", "12-round-pig.svg"),
    ("bear", "16-bear.svg"),
    ("cub", "10-tiger-cub.svg"),
    ("tiger", "08-tiger.svg"),
]

MANIFEST = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
  <assemblyIdentity version="1.0.0.0" processorArchitecture="amd64" name="AnimalPop" type="win32"/>
  <description>AnimalPop - 动物消消乐</description>
  <dependency>
    <dependentAssembly>
      <assemblyIdentity type="win32" name="Microsoft.Windows.Common-Controls" version="6.0.0.0"
        processorArchitecture="*" publicKeyToken="6595b64144ccf1df" language="*"/>
    </dependentAssembly>
  </dependency>
  <application xmlns="urn:schemas-microsoft-com:asm.v3">
    <windowsSettings>
      <dpiAware xmlns="http://schemas.microsoft.com/SMI/2005/WindowsSettings">true/pm</dpiAware>
      <dpiAwareness xmlns="http://schemas.microsoft.com/SMI/2016/WindowsSettings">PerMonitorV2, PerMonitor</dpiAwareness>
      <activeCodePage xmlns="http://schemas.microsoft.com/SMI/2019/WindowsSettings">UTF-8</activeCodePage>
    </windowsSettings>
  </application>
  <compatibility xmlns="urn:schemas-microsoft-com:compatibility.v1">
    <application>
      <supportedOS Id="{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}"/>
    </application>
  </compatibility>
</assembly>
"""


def make_icon(panda_png: Path) -> None:
    """Rounded meadow-green tile with the panda face and a soft highlight."""
    sizes = [16, 24, 32, 48, 64, 128, 256]
    base = 512
    canvas = Image.new("RGBA", (base, base), (0, 0, 0, 0))
    d = ImageDraw.Draw(canvas)
    # rounded square gradient
    for y in range(base):
        t = y / (base - 1)
        r = int(78 + (42 - 78) * t)
        g = int(196 + (158 - 196) * t)
        b = int(132 + (98 - 132) * t)
        d.line([(0, y), (base, y)], fill=(r, g, b, 255))
    mask = Image.new("L", (base, base), 0)
    ImageDraw.Draw(mask).rounded_rectangle([12, 12, base - 12, base - 12], radius=112, fill=255)
    canvas.putalpha(mask)
    # warm cream disc
    disc = Image.new("RGBA", (base, base), (0, 0, 0, 0))
    ImageDraw.Draw(disc).ellipse([70, 64, base - 70, base - 52], fill=(255, 250, 230, 235))
    canvas = Image.alpha_composite(canvas, disc)
    face = Image.open(panda_png).convert("RGBA").resize((384, 384), Image.LANCZOS)
    canvas.alpha_composite(face, (64, 66))

    frames = []
    for s in sizes:
        frames.append(canvas.resize((s, s), Image.LANCZOS))
    frames[-1].save(RES / "app.ico", format="ICO", sizes=[(s, s) for s in sizes])


def main() -> None:
    for key, svg_name in AVATARS:
        src = OK_DIR / svg_name
        out = RES / f"avatar-{key}.png"
        cairosvg.svg2png(url=str(src), write_to=str(out), output_width=320, output_height=320)
        im = Image.open(out)
        print(f"avatar {key:6s} <- {svg_name:22s} {im.size} {out.stat().st_size} B")
    make_icon(RES / "avatar-panda.png")
    (RES / "app.manifest").write_text(MANIFEST, encoding="utf-8")
    print("wrote resources/app.ico, app.manifest")


if __name__ == "__main__":
    main()
