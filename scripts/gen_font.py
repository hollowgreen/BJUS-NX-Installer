from PIL import Image,ImageDraw,ImageFont
from pathlib import Path
import zlib
out=Path('src/font_data.hpp')
with out.open('w') as f:
 f.write('#pragma once\n#include <cstdint>\nnamespace fonts {\n')
 for name,size,bold in [('small',22,False),('medium',29,True),('large',46,True)]:
  path='/usr/share/fonts/truetype/dejavu/DejaVuSans'+('-Bold' if bold else '')+'.ttf'
  font=ImageFont.truetype(path,size,layout_engine=ImageFont.Layout.BASIC);a,d=font.getmetrics();w=max(int(font.getlength(chr(c))+3) for c in range(32,256));h=a+d+3;adv=[];raw=bytearray()
  for c in range(32,256):
   im=Image.new('L',(w,h));dr=ImageDraw.Draw(im);dr.text((1,a),chr(c),font=font,fill=255,anchor='ls');raw.extend(im.tobytes());adv.append(max(1,round(font.getlength(chr(c))))+1)
  enc=zlib.compress(raw,9)
  f.write(f'constexpr unsigned {name}_w={w}, {name}_h={h}, {name}_raw={len(raw)};\n')
  f.write(f'constexpr uint8_t {name}_adv[]={{{",".join(map(str,adv))}}};\n')
  f.write(f'constexpr uint8_t {name}_data[]={{\n')
  for i in range(0,len(enc),32):f.write(','.join(map(str,enc[i:i+32]))+',\n')
  f.write('};\n')
 f.write('}\n')
