# makes font.h: the letters as pictures (Liberation Sans, SIL Open Font License)
from PIL import Image, ImageDraw, ImageFont
D='/usr/share/fonts/truetype/liberation/LiberationSans-'
o=open('font.h','w'); o.write('/* made by mkfont.py from Liberation Sans (SIL Open Font License) */\n')
def f(name,file,size,chars):
    t=ImageFont.truetype(D+file+'.ttf',size); a,d=t.getmetrics(); h=a+d; data=[]; g=[]
    for c in chars:
        w=max(1,round(t.getlength(c))); im=Image.new('L',(w+4,h)); ImageDraw.Draw(im).text((2,0),c,255,font=t)
        g.append((len(data),w)); data+=list(im.tobytes())
    o.write('static const unsigned char %s_px[]={%s};\n'%(name,','.join(map(str,data))))
    o.write('static const glyph_t %s_g[]={%s};\n'%(name,','.join('{%d,%d}'%x for x in g)))
    o.write('static const font_t %s={%s_px,%s_g,%d,%d,%d};\n'%(name,name,name,h,ord(chars[0]),len(chars)))
A=''.join(map(chr,range(32,127)))
f('F_menu','Bold',27,A); f('F_small','Regular',21,A); f('F_big','Bold',84,''.join(map(chr,range(48,59))))
