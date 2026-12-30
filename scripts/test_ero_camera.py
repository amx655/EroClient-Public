"""Exercise the actual renderer's offset function without a game or network."""
import os
import subprocess
import tempfile
from pathlib import Path

root = Path(__file__).resolve().parents[1]
camera = root / "src/game/client/components/camera"
header = camera.with_suffix(".h").read_text()
cpp = camera.with_suffix(".cpp").read_text()
decl = header[header.index("struct CViewOffset"):header.index(" m_ViewOffset;")]
step = cpp[cpp.index("vec2 CCamera::CViewOffset::Step"):cpp.index("void CCamera::OnRender()")]
test = """#include <base/vmath.h>
#include <cassert>
#include <cstdio>
struct CCamera {
""" + decl + ";};\n" + step + """
int main() {
    for(int fps : {30, 60, 144, 240, 360}) {
        CCamera::CViewOffset v;
        auto tick = [&](vec2 pos, vec2 vel, vec2 base, bool frozen=false, bool locked=false) {
            return v.Step(pos,vel,base,1,1.f/fps,80,60,frozen,true,locked);
        };
        vec2 p(0,0), speed(10,0), offset;
        assert(length(tick(p,speed,{})) == 0);
        for(int i=0; i<fps; i++) offset = tick(p,speed,{});
        assert(offset.x > 79.9f && offset.x <= 80.f && offset.y == 0);
        assert(tick(p,{},vec2(0,90),false,true) == offset);
        auto held = tick(p,speed,{},true,true);
        assert(held.x > 0 && held.x < offset.x);
        for(int i=1; i<fps; i++) {
            auto next = tick(p,speed,{},true);
            assert(next.x >= 0 && next.x <= held.x);
            held = next;
        }
        assert(length(held) == 0);
        offset = tick(p,speed,{});
        assert(offset.x > 0 && offset.x < 80);
        for(int i=0; i<fps; i++) assert(length(tick(p,speed,vec2(200,0))) <= 200.001f);
        assert(length(tick(vec2(1500,2000),speed,vec2(170,0))) == 0);
        v = {};
        assert(length(tick(p,speed,vec2(160,0))) == 0);
        for(int i=0; i<fps; i++) tick(p,{},{});
        assert(length(tick(vec2(1,0),{},{})) < .01f);
        assert(length(tick(vec2(10,0),{},{})) < .01f);
        auto small = tick(p,{},vec2(2,0));
        assert(small.x > 0 && small.x < 2);
        printf("%d FPS: reset / jitter / freeze / thaw / lock / bounds OK\\n",fps);
    }
}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "camera"
    subprocess.run([os.getenv("CXX", "c++"), "-std=c++20", "-I", root / "src", "-x", "c++", "-", "-o", exe], input=test, text=True, check=True)
    subprocess.run([exe], check=True)

# Handled game tabs must not fall through to the chat settings canvas.
settings = (camera.parent / "menus_settings.cpp").read_text()
assert "if(ShowingLab || Folder == 17 || Folder == 16)" in settings
