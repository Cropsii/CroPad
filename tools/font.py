# Font atlas for the framebuffer UI. The release includes the generated data.
from pathlib import Path
from PIL import Image,ImageFont,ImageDraw
font=ImageFont.truetype('/usr/share/fonts/truetype/artifacts/inter/Inter_700Bold.ttf',19)
chars=list(range(32,127))+list(range(1040,1104))+[1025,1105]
with open('assets/font.inc','w') as f:
    f.write('static const unsigned char glyphs[][24*24+1]={\n')
    for ch in chars:
        im=Image.new('L',(24,24))
        ImageDraw.Draw(im).text((0,18),chr(ch),font=font,fill=255,anchor='ls')
        f.write('{'+str(round(font.getlength(chr(ch))))+','+','.join(map(str,im.tobytes()))+'},\n')
    f.write('};\n')
# Pixel-art app icon, indexed PNG required by the Vita shell.
im=Image.new('RGB',(128,128),'#0a1422')
d=ImageDraw.Draw(im)
d.rounded_rectangle((7,7,120,120),radius=29,fill='#14273d',outline='#294363',width=3)
c='#64efce'
d.rounded_rectangle((21,41,106,88),radius=21,fill=c)
for x in [42,85]:d.ellipse((x-21,55,x+21,97),fill=c)
d.line((33,63,51,63),fill='#0a1422',width=6)
d.line((42,54,42,72),fill='#0a1422',width=6)
for x,y in [(81,68),(91,58)]:d.ellipse((x-5,y-5,x+5,y+5),fill='#0a1422')
d.line((57,32,70,32),fill='white',width=4)
im.quantize(32).save('assets/icon0.png', bits=8, optimize=False)
