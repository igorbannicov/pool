# Draws Textures/T_Numbers.png, a 4x4 atlas of ball numbers (white digits on black). Run: python3 Scripts/make_numbers.py
import os

from PIL import Image, ImageDraw, ImageFont

CELL = 256
font = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", 130)
atlas = Image.new("RGB", (4 * CELL, 4 * CELL), "black")
draw = ImageDraw.Draw(atlas)
for number in range(1, 16):
    x, y = number % 4 * CELL + CELL // 2, number // 4 * CELL + CELL // 2
    draw.text((x, y), str(number), font=font, fill="white", anchor="mm")
    if number in (6, 9):
        draw.rectangle([x - 36, y + 62, x + 36, y + 76], fill="white")
atlas.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Textures", "T_Numbers.png"))
