# SPDX-License-Identifier: MIT
"""Compile the game's bilingual captions into alpha masks for RGB565."""
import sys
from PIL import ImageFont

strings = [
    ("GOAL", "Собери все 15 цифр IMEI", "Catch all 15 IMEI digits"),
    ("ESCAPE", "За побег вернётся 1 цифра", "Each escape restores 1 digit"),
    ("KEYS", "Стрелки — бег   •   5 — захват", "Arrows to run   •   5 to grab"),
    ("PLAY", "ОК   ИГРАТЬ", "OK   PLAY"),
    ("PAUSED", "ПАУЗА", "PAUSED"),
    ("MORE", "ОК   ДАЛЬШЕ", "OK   RESUME"),
    ("VICTORY", "ПОБЕДА!", "VICTORY!"),
    ("FULL", "Все цифры пойманы", "All digits collected"),
    ("AGAIN", "ОК   ЕЩЁ РАЗ", "OK   PLAY AGAIN"),
    ("LAP", "КРУГ", "LAP"),
    ("LEFT", "ЕЩЁ", "LEFT"),
    ("POWER", "ЗАХВАТ", "GRAB"),
    ("GROW", "+1 ЦИФРА", "+1 DIGIT"),
]
with open(sys.argv[2], "w") as out:
    print("/* SPDX-License-Identifier: MIT */", file=out)
    print("/* Generated game captions */", file=out)
    print("enum {", ",".join(key for key, *_ in strings), "};", file=out)
    print("static const struct caption { int w, h; const unsigned char *alpha; } captions[][2] = {", file=out)
    for key, ru, en in strings:
        size = 20 if key in ("VICTORY", "PAUSED") else 11 if key in ("LAP","POWER","GROW","LEFT") else 13 if key == "KEYS" else 14
        font = ImageFont.truetype(sys.argv[1], size)
        print("{", file=out)
        for text in (en, ru):
            mask = font.getmask(text, mode="L")
            w, h = mask.size
            assert w <= 222
            print("{", w, ",", h, ",(const unsigned char[]){", file=out)
            pixels = bytes(mask)
            for i in range(0, w*h, 32):
                print(",".join(str(a) for a in pixels[i:i+32]), ",", file=out)
            print("}},", file=out)
        print("},", file=out)
    print("};", file=out)
