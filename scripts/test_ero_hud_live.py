"""Run the editor state code against isolated config fields without a renderer."""
from pathlib import Path
import re
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
components = root / "src/game/client/components"
source = (components / "ero_widgets.h").read_text()
state = source[source.index(" inline double Mention"):source.index(" inline ColorRGBA Tint")]
fields = sorted(set(re.findall(r"g_Config\.(m_\w+)", state)))
assert len(fields) == 113
program = """
#include <algorithm>
#include <cassert>
#include <cmath>
int round_to_int(float v) {return std::round(v);}
struct Config {int """ + ", ".join(fields) + """;} g_Config{};
""" + state + """
int main() {
 for (int i=0;i<Count;i++) {
  Items[i].X = i+1;
  Items[i].Scale = 100;
 }
 assert(AcceptMention(0.) && !AcceptMention(.1) && !AcceptMention(2.99) && AcceptMention(3.));
 Begin(7);
 Locks = 1 << 15;
 assert(Locked(15) && !Locked(7));
 assert(Editing && Selected==7);
 for(auto &d:Draft) {d.X=44; d.Scale=135; d.Enabled=1;}
 Finish(false);
 assert(!Editing);
 for(int i=0;i<Count;i++) {
  assert(Items[i].X==i+1 && Items[i].Scale==100 && !Enabled(i));
 }
 Begin(0);
 assert(!Locked(15));
 Locks = 1 << 9;
 for(auto &d:Draft) d={1, 50, 100, 125, 77, 3, 2};
 Finish(true);
 assert(g_Config.m_EroHudLocks == (1 << 9));
 for(auto &w:Items)
  assert(w.Enabled && w.X==50 && w.Y==100 && w.Scale==125 && w.Opacity==77 && w.Color==3 && w.Style==2);
 for(int span:{200,600,1200}) {
  Snap=true;
  assert(Position(6,span)==0 && Position(span-6,span)==100);
  assert(Position(span/2+6,span)==50 && Position(span/2-6,span)==50);
  assert(Position(-100,span)==0 && Position(span+100,span)==100);
 }
 Snap=false;
 assert(Position(6,200)==3 && Position(106,200)==53 && Position(10,0)==0);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "hud"
    subprocess.run(["c++", "-std=c++17", "-x", "c++", "-", "-o", exe], input=program, text=True, check=True)
    subprocess.run([exe], check=True)
print("Sixteen elements: isolation, cancel, save, snap, free drag and bounds OK")
