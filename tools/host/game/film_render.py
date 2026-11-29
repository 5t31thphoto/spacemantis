# Renders film/ (from film.cpp) into film/png/NNNN.png at 2x with a caption strip; film.sh turns them into video.
import sys, glob, os
from PIL import Image, ImageDraw, ImageFont
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'space'))
def c565(v):
    v=int(v); return (((v>>11)&31)*255//31, ((v>>5)&63)*255//63, (v&31)*255//31)
try:
    fontm = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf", 9)
    fontm2 = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf", 18)
    capf = ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf", 16)
except Exception:
    fontm = fontm2 = capf = ImageFont.load_default()
def draw_log(path):
    im = Image.new('RGB',(320,240)); d = ImageDraw.Draw(im)
    for line in open(path, encoding='latin-1'):
        p=line.rstrip('\n').split(' '); k=p[0]
        try:
            if k=='clear': d.rectangle([0,0,320,240], fill=c565(p[1]))
            elif k=='fr':
                x,y,w,h,c=map(int,p[1:6])
                if w>0 and h>0: d.rectangle([x,y,x+w-1,y+h-1], fill=c565(c))
            elif k=='dr': x,y,w,h,c=map(int,p[1:6]); d.rectangle([x,y,x+w-1,y+h-1], outline=c565(c))
            elif k=='fc': x,y,r,c=map(int,p[1:5]); d.ellipse([x-r,y-r,x+r,y+r], fill=c565(c))
            elif k=='dc': x,y,r,c=map(int,p[1:5]); d.ellipse([x-r,y-r,x+r,y+r], outline=c565(c))
            elif k=='fe': x,y,rx,ry,c=map(int,p[1:6]); d.ellipse([x-rx,y-ry,x+rx,y+ry], fill=c565(c))
            elif k=='de': x,y,rx,ry,c=map(int,p[1:6]); d.ellipse([x-rx,y-ry,x+rx,y+ry], outline=c565(c))
            elif k=='dl': a,b,e,f,c=map(int,p[1:6]); d.line([a,b,e,f], fill=c565(c))
            elif k=='dp': x,y,c=map(int,p[1:4]); d.point((x,y), fill=c565(c))
            elif k=='ft': a=list(map(int,p[1:8])); d.polygon([(a[0],a[1]),(a[2],a[3]),(a[4],a[5])], fill=c565(a[6]))
            elif k=='tx':
                x,y,sz,c=map(int,p[1:5]); d.text((x,y-1), ' '.join(p[5:]), fill=c565(c), font=fontm2 if sz==2 else fontm)
        except Exception: pass
    return im
phase = {}
for line in open('film/phases.txt'):
    n, _, t = line.rstrip('\n').partition(' '); phase[int(n)] = t
os.makedirs('film/png', exist_ok=True)
for n in sorted(phase):
    base = 'film/%04d' % n
    im = draw_log(base + '.log') if os.path.exists(base + '.log') else Image.open(base + '.ppm').convert('RGB')
    out = Image.new('RGB', (640, 512), (12, 14, 20))
    out.paste(im.resize((640, 480), Image.NEAREST), (0, 0))
    d = ImageDraw.Draw(out)
    d.text((10, 487), phase[n].upper(), fill=(140, 230, 220), font=capf)
    d.text((560, 489), '%5.2fs' % (n / 30.0), fill=(110, 120, 140), font=fontm2 if False else capf)
    out.save('film/png/%04d.png' % n)
print(len(phase), 'frames')
