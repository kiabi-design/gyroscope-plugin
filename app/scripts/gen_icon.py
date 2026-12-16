#!/usr/bin/env python3
# Generate placeholder icon0.png for PS4 PKG
from PIL import Image, ImageDraw, ImageFont
import sys

output_path = sys.argv[1] if len(sys.argv) > 1 else 'icon0.png'

img = Image.new('RGBA', (512, 512), (0x1a, 0x1a, 0x2e, 255))
draw = ImageDraw.Draw(img)

# Draw gyro-like icon
draw.ellipse([128, 128, 384, 384], outline=(0x00, 0xd4, 0xff, 255), width=8)
draw.ellipse([160, 160, 352, 352], outline=(0x00, 0xd4, 0xff, 180), width=4)
draw.line([256, 160, 256, 220], fill=(0x00, 0xd4, 0xff, 255), width=6)
draw.line([256, 304, 256, 352], fill=(0x00, 0xd4, 0xff, 255), width=6)
draw.line([160, 256, 220, 256], fill=(0x00, 0xd4, 0xff, 255), width=6)
draw.line([304, 256, 352, 256], fill=(0x00, 0xd4, 0xff, 255), width=6)

try:
    font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', 48)
except:
    font = ImageFont.load_default()

draw.text((256, 400), 'GYRO', fill=(0xff, 0xff, 0xff, 255), font=font, anchor='mm')
draw.text((256, 450), 'AIM', fill=(0x00, 0xd4, 0xff, 255), font=font, anchor='mm')

img.save(output_path)
print(f"Created icon: {output_path}")