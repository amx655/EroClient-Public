"""Compile the actual typed migration parser with isolated client services."""
from pathlib import Path
import re
import subprocess
import tempfile

src = Path("src/game/client/components/ero_migration.cpp").read_text()
assert 'ExecuteLine' not in src and 'ExecuteFile' not in src
ru = Path("data/languages/russian.txt").read_text()
for key in re.findall(r'Localize\("([^"]+)"\)', src):
    assert "\n" + key + "\n== " in ru, key

def fragment(start, stop):
    return src[src.index(start):src.index(stop, src.index(start))]

code = r"""
#include <cstdlib>
#include <base/str.h>
#include <base/log.h>
void log_log(LEVEL,const char*,const char*,...){abort();}
extern "C" void dbg_assert_imp(const char*,int,const char*,...){abort();}
#include <base/net.h>
#include <engine/shared/config.h>
#include <engine/keys.h>
#include <engine/friends.h>
#include <cassert>
#include <array>
#include <filesystem>
#include <fstream>
#include <charconv>
#include <iomanip>
#include <sstream>
CConfig g_Config{};
namespace KeyModifier { constexpr int NONE = 0, CTRL = 1, COUNT = 5; }
struct CBinds { static const char *GetModifierName(int id){return std::array{"","ctrl","alt","shift","gui"}[id];} };
struct Mock {
    std::string cmd;
    bool favorite=false, friendly=false;
    CFriendInfo info{"Alice","A"};
    int FindKeyByName(const char *p){return std::string(p)=="a"?KEY_A:KEY_UNKNOWN;}
    const char *Get(int,int){return cmd.c_str();}
    void Bind(int,const char *p,bool,int){cmd=p;}
    int NumFriends(){return friendly;}
    CFriendInfo *GetFriend(int){return &info;}
    void AddFriend(const char*,const char*){friendly=true;}
    void RemoveFriend(const char*,const char*){friendly=false;}
    TRISTATE IsFavorite(NETADDR*,int){return favorite?TRISTATE::ALL:TRISTATE::NONE;}
    void Remove(NETADDR*,int){favorite=false;}
    void Add(NETADDR*,int){favorite=true;}
};
struct CGameClient {
    Mock m_Binds;
    Mock *Input(){return &m_Binds;}
    Mock *Friends(){return &m_Binds;}
    Mock *Favorites(){return &m_Binds;}
};
""" + fragment("namespace fs =", "	string Hash(") + fragment("	void Append(", "	bool SaveBackup(") + r"""
int main(){
    CGameClient game;
    CEntry e, old;
    g_Config.m_InpMousesens=200;
    str_copy(g_Config.m_ClPlayerSkin,"default");
    for(auto p:{"password secret","rcon_password x","exec evil.cfg","token secret","unknown 1",
                "bind a \"exec x\"","bind a \"+fire;kill\"","bind a \"+jump\" trailing",
                "player_skin ../bad","inp_mousesens 0","inp_mousesens 100001",
                "snd_volume 101","snd_volume 8x","bind bad+a +fire","bind alt+alt+a +left","player_name 01234567890123456",
                "add_favorite invalid","add_favorite 127.0.0.1:8303 password",
                "player_name \"missing quote","asset fake fake"})
        assert(!Parse(p,e)||Group(e)<0||!Change(&game,e,&old,false));
    assert(!Parse(std::string("player_name x\0y",15),e));
    assert(!Parse(std::string(513,'a'),e));
    assert(!SafeName("CON") && !SafeName("a/b") && !SafeName("..") && SafeName("тест"));
    for(auto p:{"inp_mousesens 356","bind a \"+jump\"","player_name \"Игрок\"","player_skin blue",
                "bind shift+ctrl+a +jump","add_favorite tw-0.7+udp://127.0.0.1:8303","add_friend \"Alice\" \"A\"","add_favorite 127.0.0.1:8303 allow_ping",
                "tc_nameplate_country 1","cl_showhud 1","gfx_high_detail 1","snd_volume 78"}){
        assert(Parse(p,e) && Group(e)>=0 && Change(&game,e,&old,false));
        std::ostringstream saved; Append(saved,old);
        assert(Change(&game,e,nullptr,false));
        if(e.Key=="bind")assert(game.m_Binds.cmd=="+jump");
        if(e.Key=="add_friend")assert(game.m_Binds.friendly);
        if(e.Key=="add_favorite")assert(game.m_Binds.favorite);
        if(e.Key=="inp_mousesens")assert(g_Config.m_InpMousesens==356);
        CEntry inverse, scratch;
        assert(Parse(saved.str(),inverse) && Change(&game,inverse,&scratch,true));
        assert(Change(&game,inverse,nullptr,true));
        assert(g_Config.m_InpMousesens==200 && !game.m_Binds.friendly && !game.m_Binds.favorite && game.m_Binds.cmd.empty());
        assert(!g_Config.m_PlayerName[0] && !str_comp(g_Config.m_ClPlayerSkin,"default"));
    }
    game.m_Binds.cmd="custom macro";
    assert(Parse("bind ctrl+a +left",e) && !Change(&game,e,&old,false));
    auto dir=fs::current_path();
    std::ofstream(dir/"a.cfg")<<"bind a +left";
    fs::create_symlink(dir/"a.cfg",dir/"alias.cfg");
    assert(!Read(dir/"a.cfg",32).empty() && Read(dir/"alias.cfg",32).empty() && Read(dir/"a.cfg",2).empty());
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path = Path(tmp)
    (path/"check.cpp").write_text(code)
    subprocess.run(["g++", "-std=c++20", "-O2", "-ffunction-sections", "-fdata-sections", "-Wl,--gc-sections",
                    "-Isrc", path/"check.cpp", "src/base/str.cpp", "src/base/net.cpp", "src/base/mem.cpp", "-o", path/"check"], check=True)
    subprocess.run([path/"check"], cwd=tmp, check=True)
print("Migration parser, bounds, rollback, path and localization checks passed")
