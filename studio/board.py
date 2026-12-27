"""Offline layer generator pinned to the Rev 1.1 production panel, never run on a visitor's device.
Usage: python board.py GERBERS.zip BOM.csv CPL.csv PCBA_FRONT.png PCBA_REAR.png
"""
import sys
import math
import csv
import re
import json
import zipfile
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

fabrication, parts, positions, front, rear = map(Path, sys.argv[1:])
with positions.open(encoding='utf-8-sig') as stream:
    cpl = {r['Designator']:(float(r['Mid X'][:-2]),-float(r['Mid Y'][:-2]),r['Layer'][0],float(r['Rotation']))
           for r in csv.DictReader(stream)}
with parts.open(encoding='utf-8-sig') as stream:
    bom = {ref.strip():r['Footprint'] for r in csv.DictReader(stream) for ref in r['Designator'].split(',')}
assert cpl.keys() == bom.keys() and len(cpl)==63
with zipfile.ZipFile(fabrication) as z:
    silk = {k:z.read('Gerber_'+name).decode('ascii') for k,name in [('T','TopSilkscreenLayer.GTO'),('B','BottomSilkscreenLayer.GBO')]}
    pins = json.loads(z.read('FlyingProbeTesting.json'))['pins']['rows']
    outline = z.read('Gerber_BoardOutlineLayer.GKO').decode('ascii')
paths = []
for x,y,kind in re.findall(r'X(-?\d+)Y(-?\d+)D0([12])\*',outline):
    if kind=='2':
        paths.append([])
    paths[-1].append((int(x)*1e-5,-int(y)*1e-5))
# Cut between routing breaks across the four tab necks, discarding both process rails.
assert [len(q) for q in paths]==[581,32,46]
edge = paths[0][22:240]+paths[1][1:30][::-1]+paths[0][286:556]+paths[2][3:][::-1]
scale = 18
silver = '#c2c0b9'
dark = '#202128'
gold = '#d9af58'
cream = '#f4eee2'
for side,name in [('T','front'),('B','back')]:
    def point(x,y):
        return (round((x-50 if side=='T' else 150-x)*scale),round((y-50)*scale))
    size = (100*scale,105*scale)
    mask = Image.new('L',size,0)
    ImageDraw.Draw(mask).polygon([point(x,y) for x,y in edge],fill=255)
    # Register the supplied colour PCBA screenshots to holes, USB and RGB centres.
    # Only a board-sized window is sampled, never page chrome, rails or order details.
    ref = Image.open(front if side=='T' else rear).convert('RGB')
    assert ref.size == (2538,2277)
    region = (709,501,1308,1130) if side=='T' else (624,406,1411,1233)
    image = ref.crop(region).resize(size,Image.Resampling.LANCZOS).convert('RGBA')
    image.putalpha(mask)
    d = ImageDraw.Draw(image)
    def circle(x,y,r,fill):
        a,b = point(x,y)
        radius = r*scale
        d.ellipse((a-radius,b-radius,a+radius,b+radius),fill=fill)
    # Hide PCBA crosshairs, the fabrication code position token and locator highlights.
    mane = '#a56258'
    face = '#fbc787'
    def cover(x,y,w,h,fill):
        a,b=point(x,y)
        d.rectangle((a-w*scale/2,b-h*scale/2,a+w*scale/2,b+h*scale/2),fill)
    if side=='B':
        cover(100,138.1,18.7,26.3,'#283029')
        # JLCJLCJLC is a generic viewer token; remove its stock text from the crop.
        for dx in range(-75,76):
            x=100+dx/scale
            px,py=point(x,98.1)
            d.line([(px,py-12),(px,py+12)],image.getpixel((px,py-17)))
        cover(147.95,100.59,2,4,mane)
    for label,(x,y,layer,angle) in cpl.items():
        if side!=layer or label=='U1':
            continue
        if label in ('U6','D5'):
            circle(x,y,2.32,'#160e0d')
        elif label in ('SW1','SW2','SW4','SW5','SW6','SW7','D2','D3','D4','Q1','Q2','Q3','U3'):
            circle(x,y,1.6,dark)
        elif label=='SW3':
            cover(x,y,2.3,4,dark)
        elif label.startswith('J'):
            circle(x,y,1.7,'#d4d1cc')
        else:
            circle(x,y,.55,dark)
    # Read the standard Gerber strokes and regions, not the proprietary colour files.
    widths = {int(n):max(1,round(float(width)*scale)) for n,width in re.findall(r'%ADD(\d+)C,([\d.]+)\*%',silk[side])}
    stroke = '#4f4a48'
    polygon = None
    for line in silk[side].splitlines():
        if line.startswith('G54D'):
            pen = widths[int(line[4:-1])]
        elif line.startswith('G36'):
            polygon = []
        elif line.startswith('G37'):
            if len(polygon)>2:
                d.polygon(polygon,stroke)
            polygon = None
        elif line.startswith(('G01','G02','G03')):
            params = {key:int(value)*1e-5 for key,value in re.findall(r'([XYIJ])(-?\d+)',line)}
            x,y = params['X'],-params['Y']
            sequence = [point(x,y)]
            if 'I' in params:
                cx,cy = lastX+params['I'],lastY-params['J']
                r = math.hypot(lastX-cx,lastY-cy)
                start = math.atan2(lastY-cy,lastX-cx)
                arc = (math.atan2(y-cy,x-cx)-start)%math.tau
                if line.startswith('G03'):
                    arc -= math.tau
                angles = [start+arc*k/32 for k in range(1,33)]
                sequence = [point(cx+r*math.cos(a),cy+r*math.sin(a)) for a in angles]
            if polygon is not None:
                polygon.extend(sequence)
            elif 'D01' in line:
                d.line([point(lastX,lastY),*sequence],stroke,width=pen)
            lastX,lastY = x,y
    for row in pins:
        ref = row[1].split('_')[0]
        x,y = row[2]*.0254,-row[3]*.0254
        a,b = point(x,y)
        if ref in ['H1','H2']:
            if row[9]>200:
                circle(x,y,4,gold)
                circle(x,y,3.77,'#efce83')
                for i in range(8):
                    phi=i*math.pi/4
                    circle(x+3*math.cos(phi),y+3*math.sin(phi),.30,'#a98747')
                circle(x,y,2.17,'#a87d38')
                circle(x,y,2,(0,0,0,0))
        elif ref=='J5':
            circle(x,y,.85,gold)
            circle(x,y,.48,(0,0,0,0))
        elif row[4]==side and row[5]=='SMD':
            w,h = [n*.0254*scale*.5 for n in row[9:11]]
            if int(float(row[13]))%180==90:
                w,h = h,w
            if ref.startswith('TP'):
                circle(x,y,.75,gold)
            else:
                d.rounded_rectangle((a-w,b-h,a+w,b+h),radius=2,fill=silver)
    for ref,(x,y,layer,angle) in cpl.items():
        if side!=layer:
            continue
        a,b = point(x,y)
        tile = Image.new('RGBA',(scale*32,scale*32))
        outline = ImageDraw.Draw(tile)
        def mm(v):
            return int((16+v)*scale)
        def rect(w,h,color,u=0,v=0,r=.06):
            outline.rounded_rectangle((mm(u-w/2),mm(v-h/2),mm(u+w/2),mm(v+h/2)),int(r*scale),color)
        def spot(u,v,r,col):
            outline.ellipse((mm(u-r),mm(v-r),mm(u+r),mm(v+r)),fill=col)
        if ref[0] in 'CRF':
            w,h = {'1206':(3.2,1.6),'0805':(2,1.25)}.get(bom[ref],(1.6,.8))
            rect(w,h,'#ece6d3')
            rect(w*.7,h,'#a47c56' if ref[0]=='C' else '#343035')
        elif ref.startswith('SW') and ref!='SW3':
            rect(3.2,3.2,dark,r=.23)
            rect(2.95,2.95,silver,r=.25)
            for u in (-1.1,1.1):
                for v in (-1.1,1.1):
                    spot(u,v,.16,'#6f6d6a')
            spot(0,0,1.18,'#181818')
            spot(0,-.1,.92,'#48454a')
            spot(0,-.08,.77,'#292930')
        elif ref=='SW3':
            angle=76
            rect(8.1,3.1,dark)
            rect(7.9,2.7,silver)
            rect(5,1,dark,0,-1)
            rect(1.6,2.7,dark,-1,-2)
        elif ref in ['D2','D3','D4']:
            rect(3.5,3.5,'#e0ddd2',r=.18)
            spot(0,0,1.38,'#b8af94')
            spot(0,0,1.18,cream)
            rect(.7,.75,'#929193',.33,-.2)
            for u in (-.42,0,.42):
                rect(.21,.24,gold,u,.53)
        elif ref=='D5':
            rect(3.2,1.6,'#3e2424')
            rect(2.3,1.5,'#632e43')
            rect(.52,.42,'#d69a91')
        elif ref=='U6':
            rect(5,4,dark,r=.4)
            spot(0,0,1.6,'#10131a')
            spot(-.55,-.52,.34,'#464751')
        elif ref=='D1':
            rect(1.6,.8,cream)
            rect(.65,.63,'#a62724')
        elif ref=='J3':
            rect(10.2,2.6,dark)
            for u in (-3.81,-1.27,1.27,3.81):
                rect(1,1,gold,u)
        elif ref=='J1':
            angle=0
            rect(8.2,9,dark,r=.4)
            rect(8,8.6,silver,r=.2)
            rect(.5,8.7,'#eeeede',4)
            rect(1,6.9,'#989b97',-2)
            for v in (-2.1,2.1):
                rect(1.8,1.3,dark,.9,v)
        elif ref in ('J2','J4'):
            w,h=(8,6) if ref=='J2' else (6,4.2)
            angle=0 if ref=='J2' else -20
            rect(w,h,cream,r=.2)
            rect(w-1,h-1.4,'#b4afa3',0,-.35)
            for u in ([-1,1] if ref=='J2' else [-1.5,-.5,.5,1.5]):
                rect(.35,h-1.7,'#dad9cc',u,-.2)
        elif ref=='U1':
            # The assembly origin is offset from the package centre. Align pins 1/40, antenna at foot.
            b+=round(3.35*scale)
            angle=0
            rect(18,25.5,'#18322d')
            rect(16,17,silver,0,-3.2,.4)
            rect(15.5,16.5,'#acacaa',0,-3.2,.35)
            outline.text((mm(0),mm(-5)),'ESP32-S3',anchor='mm',font=ImageFont.load_default(44),fill='#464647')
            outline.text((mm(0),mm(-2)),'WROOM-1',anchor='mm',font=ImageFont.load_default(25),fill='#55595c')
            for i in range(10):
                rect(.25,4,'#6e8955',i*1.6-7,9.5)
                if i<9:
                    rect(1.65,.24,'#6e8955',i*1.6-6.2,7.5 if i%2 else 11.5)
        else:
            w,h={'U2':(3,1.7),'U3':(3,3),'U4':(6.5,3.5),'U5':(2,2)}.get(ref,(3,1.6))
            rect(w,h,dark,r=.16)
            spot(.44-w/2,.46-h/2,.13,'#77777b')
        if angle:
            tile=tile.rotate(angle if side=='T' else -angle,resample=Image.Resampling.BICUBIC)
        image.alpha_composite(tile,(a-16*scale,b-16*scale))
    # Clear single-pixel colour reference marks remaining on component edges.
    rgb=image.load()
    for py in range(size[1]):
        for px in range(size[0]):
            red,green,blue,alpha=rgb[px,py]
            if alpha and (red>173 and green<60 and (blue>90 or blue<60) or green>190 and blue<80 and red<90):
                rgb[px,py]=(63,56,56,alpha)
    result=Path(__file__).parent/'web'/(name+'.webp')
    image.resize((1200,1260),Image.Resampling.LANCZOS).save(result,quality=91,method=6)
