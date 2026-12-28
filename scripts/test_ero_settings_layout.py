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
# 92 is the in-game edit action on the widgets page, not another tab.
del labels[92]
native = ui.split("const int aOrder[] = {")[1].split("};")[0].split(", ")
assert len(set(native)) == len(native) == 16 and "SETTINGS_ERO" in native
assert "MainView.VSplitRight(120.0f" in ui
assert "if(EroPage)" in ui and "ConfigureHud(&s_EditHud" in ui
for key,name in re.findall(r'case (-?\d+): return Localize\("([^"]+)"\);',ui.split('auto RouteTitle')[1].split('default:')[0]):
    labels[int(key)] = name
assert labels[111]=="Guide"
groups = []
for line in ui.split('s_aCategories[] = {')[1].split('};')[0].strip().splitlines():
    primary,advanced = [[int(n) for n in re.findall('-?\\d+', part)] for part in re.findall(r'\{([-0-9, ]*)\}',line)]
    groups.append((line.split('"')[1],primary,advanced))
assert len(groups)==9
aliases={35:32,41:93,42:93,73:101,83:81,84:81,102:101,**{i:111 for i in range(113,119)}}
canonical=ui.split('auto Canonical')[1].split('};')[0]
for cases,target in re.findall(r'((?:case \d+:\s*)+)return (\d+);',canonical):
    for key in map(int,re.findall(r'\d+',cases)):
        assert aliases.get(key,{92:91,94:91,95:93}.get(key))==int(target)
assert 'Id >= 113 && Id <= 118 ? 111 : Id' in canonical
assert sorted(k for _,a,b in groups for k in a+b)==sorted(set(labels)-set(aliases))
assert all(name in ru for name,_,_ in groups)
assert 'if(ActiveGroup == 7)' in ui and 'EroWidgets::Begin(Index)' in ui
font=ImageFont.truetype(str(root/'data/fonts/DejaVuSans.ttf'),115)
@lru_cache(None)
def measure(text):
    return font.getlength(text)/10

hints = {int(i): t for i,t in re.findall(r'case (\d+): return Localize\("([^"]+)"\);',ui.split('auto RouteHint')[1].split('default:')[0])}
assert set(hints) == set(labels)
assert all(hints[k] in ru for k in hints)
experience=(root/'src/game/client/components/ero_experience.cpp').read_text()
style=(root/'src/game/client/components/ero_browser_style.h').read_text()
assert all(name in style for name in ['SettingsColumns','SettingsReset','SettingsSwitch','SettingsHeading','SettingsSegment','SettingsListRow','SettingsRail'])
markers=[
    ['SettingsCard(Style)', 'PreviewTile(Inner', 'ResetIcon(&Reset,'],
    ['Folder == 15 || Folder == 33','Toggle(40,','auto &Margin = EroAntiPing','Folder == 14','Folder == 13'],
    ['ConfigureHud(&s_EditHud', 'CardHeader(Left, "Indicators"', 'CardHeader(Right, "Team alerts")','EroTab()'],
    ['Group(Left, Localize("Monitoring HUD"))','RenderPart(MEASURE)','RenderPart(OPTIMIZE)','RenderPart(EVENTS)','NET_STATS'],
    ['SettingsColumns(Content, Incoming','SettingsColumns(MainView, Binding','ConfigureHud(&Edit, NextRow'],
    ['Pair(49, 49, Player','Pair(62, 62','Pair(134, 134','EroAudio::KeepPreview'],
    ['EroMigration::Draw','Pair(44, 44','const int Cols = Body.w >= 536','SettingsListRow(Ui(), &Buttons[i + 3]'],
    ['Pair(118, 118','Pair(40, 40','EroUpdates::CanCheck','Search guides'],
    ['Entity textures','m_EroEntityBlur','m_EroEntitySampling','Tile opacity','Tile patterns']]
checked=[0]*len(groups)
resolutions=[(800,600),(1024,768),(1280,720),(1280,1024),(1366,768),(1440,900),(1920,1080),(2560,1440),(3440,1440),(3840,2160)]
cases=0
for x,y in resolutions:
    h=max(600,750*y/x)
    width=h*x/y-20-120-14
    side=124 if width<760 else 151
    body=width-side-8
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
                    actions=2+bool(advanced)
                    action_width=min(192,(body-4*(actions-1))/actions)
                    for index,key in enumerate(["Manage pins","Reset section","More settings"][:actions]):
                        place(index*(action_width+4),top+30,action_width,24)
                        assert measure(local.get(key,key))*.80 < action_width
                    available=h-58-restart-35-top-30-29-(29 if i==7 else 0)
                    assert available>=340,(x,y,name,available)
                    cases+=1
                    checked[i]+=1
                    for minimum in [264,288]:
                        inner=body-18
                        if inner>=2*minimum+8:
                            col=(inner-8)/2
                            assert col>=minimum and col+8+col<=inner+.001
                        else:
                            assert inner>=minimum

    content=body-6-12
    column=(content-8)/2 if content>=536 else content
    assert column >= 248 and column-16-24-21 >= measure(ru["Team alerts"])*13/11.5
    gallery=content if content<536 else content-10-min(265,max(206,content*.28))
    cols=min(5,max(1,int((gallery-14)/108)))
    tile=(gallery-14)/cols
    assert tile>=108 and min(81,max(65,tile*.59))>=65
print(f'{cases} shell layouts, {len(resolutions)} resolutions, RU/EN, {len(labels)-len(aliases)} unique destinations')
for i,(name,primary,advanced) in enumerate(groups):
    assert all(mark in ui+experience for mark in markers[i]),name
    assert checked[i]==len(resolutions)*4*(1+bool(advanced))
    print(name,len(primary+advanced),checked[i],'layouts, routes, translations and control markers OK')

# Slider IDs share the button index space, including the team roster.
capacity=int(re.search(r'CButtonContainer Keys\[(\d+)\]',experience)[1])
assert max(map(int,re.findall(r'\b(?:Slider|Switch)\((\d+),',experience))) < capacity
for field in ('Pos','Glow','LastValue'):
    assert field+'[std::size(Keys)]' in experience
