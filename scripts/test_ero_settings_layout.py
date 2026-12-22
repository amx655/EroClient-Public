"""Geometry checks for the settings shell. Uses Pillow and the shipped default font."""
from pathlib import Path
from functools import lru_cache
import re
from PIL import ImageFont

root = Path(__file__).resolve().parents[1]
ui = (root/'src/game/client/components/menus_settings.cpp').read_text()
ru = dict(re.findall(r'^([^\n]+)\n== (.+)$', (root/'data/languages/russian.txt').read_text(), re.M))
rows = ui.split('apFolders[12][8] = {')[1].split('};')[0].strip().splitlines()
labels = {10*i+j+1: s for i,row in enumerate(rows) for j,s in enumerate(re.findall('"([^"]+)"', row))}
labels.update({-i-1: s for i,s in enumerate(['Language','General','Player','Tee 0.7','Appearance','Controls','Graphics','Sound','DDNet','Assets','TClient','Profiles','Configs','Credits','EroClient','Ero Credits']) if i!=14})
for key,name in re.findall(r'case (-?\d+): return Localize\("([^"]+)"\);',ui.split('auto RouteTitle')[1].split('default:')[0]):
    labels[int(key)] = name
labels[111]='Ero Guide'
groups = []
for line in ui.split('s_aCategories[] = {')[1].split('};')[0].strip().splitlines():
    primary,advanced = [[int(n) for n in re.findall('-?\\d+', part)] for part in re.findall(r'\{([-0-9, ]*)\}',line)]
    groups.append((line.split('"')[1],primary,advanced))
assert len(groups)==8
assert sorted(k for _,a,b in groups for k in a+b)==sorted(labels)
assert all(name in ru for name,_,_ in groups)
assert 'if(ActiveGroup == 7)' in ui and 'EroWidgets::Begin(Index)' in ui
font=ImageFont.truetype(str(root/'data/fonts/DejaVuSans.ttf'),115)
@lru_cache(None)
def measure(text):
    return font.getlength(text)/10

resolutions=[(800,600),(1024,768),(1280,720),(1280,1024),(1366,768),(1440,900),(1920,1080),(2560,1440),(3440,1440),(3840,2160)]
cases=0
for x,y in resolutions:
    h=max(600,750*y/x)
    width=h*x/y-38
    side=133 if width<890 else 164
    body=width-side-10
    assert body*.58-34 > measure(ru['Search settings   ·   Ctrl+K'])*12/11.5
    for local in [{},ru]:
        for restart in [0,30]:
            for i,(name,primary,advanced) in enumerate(groups):
                for keys in [primary,advanced]:
                    if not keys: continue
                    boxes=[]
                    def place(left,top,w,height):
                        assert left>=0 and top>=0 and left+w<=body+.01 and w>0 and height>0
                        for a,b,c,d in boxes:
                            assert left+w<=a+.01 or top+height<=b+.01 or left>=c-.01 or top>=d-.01
                        boxes.append((left,top,left+w,top+height))
                    limit=body
                    if advanced:
                        limit-=112
                        place(limit,0,112,24)
                    left=top=0
                    for key in keys:
                        label=local.get(labels[key],labels[key])
                        w=min(210,max(54,measure(label)+20))
                        if left+w>limit:
                            left=0
                            top+=27
                            limit=body
                        place(left,top,w-4,24)
                        left+=w
                    available=h-62-restart-35-top-30-(29 if i==7 else 0)
                    assert available>=375,(x,y,name,available)
                    cases+=1
    content=body-16-12
    gallery=content if content<485 else content-10-min(265,max(206,content*.28))
    cols=min(5,max(1,int((gallery-14)/108)))
    tile=(gallery-14)/cols
    assert tile>=108 and min(81,max(65,tile*.59))>=65
print(f'{cases} shell layouts, {len(resolutions)} resolutions, RU/EN, {len(labels)} unique destinations')
