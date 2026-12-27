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
layout = (components / "ero_chat_layout.h").read_text()
layout = layout[layout.index("namespace EroChat"):layout.index("inline CUIRect SafeArea")] + "}"
fields = sorted(set(fields + re.findall(r"g_Config\.(m_\w+)", layout)))
draft = (components / "ero_hud_draft.h").read_text().split("namespace EroWidgets")[1].split("{",1)[1].rsplit("}",1)[0]
program = """
#include "ero_settings_memory.h"
#include <algorithm>
#include <cassert>
#include <cmath>
int round_to_int(float v) {return std::round(v);}
struct Config {int """ + ", ".join(fields) + """;} g_Config{};
""" + layout + state + draft + """
int main() {
 for (int i=0;i<Count;i++) {
  Items[i].X = i+1;
  Items[i].Scale = 100;
 }
 assert(AcceptMention(0.) && !AcceptMention(.1) && !AcceptMention(2.99) && AcceptMention(3.));
 g_Config.m_EroChatWidth = 376;
 g_Config.m_EroChatHeight = 101;
 Begin(7);
 EroChat::Preview.m_Width = 400;
 EroChat::Preview.m_Height = 150;
 EroChat::Preview.m_Gap = 17;
 Locks = 1 << 15;
 assert(Locked(15) && !Locked(7));
 assert(Editing && Selected==7);
 for(auto &d:Draft) {d.X=44; d.Scale=135; d.Enabled=1;}
 Finish(false);
 assert(!Editing);
 assert(g_Config.m_EroChatWidth == 376 && g_Config.m_EroChatHeight == 101 && g_Config.m_EroChatGap == 0);
 Begin(13);
 EroChat::Preview = {};
 EroChat::Preview.m_Nick = 3;
 auto before = Items[6].X;
 Finish(true);
 assert(Items[6].X == before);
 assert(g_Config.m_EroChatWidth == 340 && g_Config.m_EroChatHeight == 180 && g_Config.m_EroChatNick == 3);
 assert(EroChat::Fade(14,14,20) == 1 && EroChat::Fade(15,14,20) == .5f && EroChat::Fade(16,14,20) == 0);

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
 Begin(13);
 Draft[13].X=44;
 EroChat::Preview.m_Width=512;
 Suspend();
 assert(!Editing && HasDraft() && Items[13].X==50);
 RestoreDraft();
 assert(Editing && Selected==13 && Draft[13].X==44 && EroChat::Preview.m_Width==512 && Items[13].X==50);
 Finish(false);
 ClearDraft();
 assert(!HasDraft() && Items[13].X==50);
 Snap=false;
 assert(Position(6,200)==3 && Position(106,200)==53 && Position(10,0)==0);
}
"""
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / "hud"
    subprocess.run(["c++", "-I", str(components), "-std=c++20", "-x", "c++", "-", "-o", exe], input=program, text=True, check=True)
    subprocess.run([exe], check=True)
print("Sixteen elements: isolation, cancel, save, snap, free drag and bounds OK")
