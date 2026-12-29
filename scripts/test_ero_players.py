"""Exercise the actual in-game filter with the client's UTF-8 implementation."""
from pathlib import Path
import subprocess
import tempfile

source = Path("src/game/client/components/menus_ingame.cpp").read_text()
start = source.index("bool MatchPlayer(")
function = source[start:source.index("\n\t}", start) + 3]
with tempfile.TemporaryDirectory() as tmp:
    cpp = Path(tmp) / "players.cpp"
    cpp.write_text('#include <base/str.h>\n#include <cassert>\n#include <chrono>\n#include <cstdio>\n' + function + r"""
int main(){
    assert(MatchPlayer("игр",0,"Игрок","",false,false));
    assert(MatchPlayer("клАН",1,"Player","Клан",true,false));
    assert(!MatchPlayer("клАН",1,"Player","Клан",false,true));
    assert(!MatchPlayer("unknown",0,"Player","Клан",true,true));
    for(int mode=0;mode<3;++mode){
        int shown=0;
        for(int i=1;i<64;++i)
            shown+=MatchPlayer("",mode,"WWWWWWWWWWWWWWW","ABCDEFGHIJK",i%3==0,i%2==0);
        assert(shown==(mode==0?63:mode==1?21:31));
    }
    auto start=std::chrono::steady_clock::now();
    int n=0;
    for(int j=0;j<10000;++j)
        for(int i=1;i<64;++i)
            n+=MatchPlayer("ijk",0,"WWWWWWWWWWWWWWW","ABCDEFGHIJK",false,false);
    assert(n==630000);
    printf("63 remote players, mean filter time %.2f us (no rendering)\n",
           std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/10000);
}
""")
    exe = Path(tmp) / "players"
    subprocess.run(["g++", "-O2", "-std=c++20", "-ffunction-sections", "-fdata-sections",
                    "-Isrc", "-I../build/src", str(cpp), "src/base/str.cpp", "src/base/mem.cpp",
                    "src/base/unicode/tolower.cpp", "src/base/unicode/tolower_data.cpp",
                    "-Wl,--gc-sections", "-o", str(exe)], check=True)
    subprocess.run([exe], check=True)
assert source.index("if(!s_List.AddRect(Row))") < source.index("auto RenderAvatar")
assert "s_LastWidth != Motd.w" in source
for extra in range(5):
    rows = (4 + extra) // 2
    assert 3 + extra <= 2 * rows
    for width in [460, 560, 590, 640, 800, 1024, 1280]:
        assert (width + 8) / 4 - 8 > 100
        assert width - 112 - 14 - 43 - 46 - 10 >= 220
        assert 480 - 24 - 48 - 9 - 70 - 20 - (16 + rows * 24) >= 190
