"""Exercise the actual freeze-state and pre-smoothing fragments with mock snapshots."""
from pathlib import Path
import subprocess
import sys
import tempfile

path = 'src/game/client/gameclient.cpp'
source = subprocess.check_output(['git', 'show', sys.argv[1] + ':' + path], text=True) if len(sys.argv) > 1 else Path(path).read_text()
render = source.split('void CGameClient::UpdateRenderedCharacters()', 1)[1]
setup = render.split('CorrectionNow =', 1)[1].split(';', 1)[1].split('for(int i = 0;', 1)[0]
lookup = 'CCharacter *pChar =' + render.split('CCharacter *pChar =', 1)[1].split('const bool IsDummy', 1)[0]
smooth = source.split('vec2 aBeforeRender[MAX_CLIENTS];', 1)[1].split('// init', 1)[0]
test = r'''
#include <cstdio>
constexpr int MAX_CLIENTS = 128;
struct CCharacter { bool m_Active; int m_FreezeTime; };
struct {
    int m_LocalClientId;
    CCharacter m_aCharacters[MAX_CLIENTS]{};
    CCharacter *GetCharacterById(int i) { return &m_aCharacters[i]; }
} m_Snap;
auto &m_PredictedWorld = m_Snap;
bool in_range(int i, int top) { return i >= 0 && i <= top; }
struct State { bool m_IsLocalFrozen; } state;
State *Client() { return &state; }
bool Predict() { return true; }
bool PredictDummy() { return false; }
int AntiPingPlayers() { return 1; }
int calls;
int GetSmoothPos(int) { return ++calls; }
int main() {
    int stale = 0;
    bool m_aLastActive[MAX_CLIENTS]{};
    for(int i = 0; i < 16; ++i)
        m_aLastActive[i] = m_Snap.m_aCharacters[i].m_Active = true;
    for(int id = 0; id < 16; ++id) {
        m_Snap.m_LocalClientId = id;
        for(int frozen : {1, 0}) {
            m_Snap.m_aCharacters[id].m_FreezeTime = frozen;
            SETUP
            for(int i = 0; i < MAX_CLIENTS; ++i) {
                if(!m_Snap.m_aCharacters[i].m_Active) continue;
                LOOKUP
                if(i != id && state.m_IsLocalFrozen != bool(frozen)) ++stale;
            }
        }
    }
    bool SmoothOthers = true;
    int aBeforeRender[MAX_CLIENTS];
    SMOOTH
    std::printf("stale anchors %d/480, pre-smoothing calls %d\n", stale, calls);
    return stale || calls != 15;
}
'''
with tempfile.TemporaryDirectory() as tmp:
    exe = str(Path(tmp) / 'check')
    code = '#include <initializer_list>\n' + test.replace('SETUP', setup).replace('LOOKUP', lookup).replace('SMOOTH', smooth)
    subprocess.run(['g++', '-std=c++20', '-x', 'c++', '-', '-o', exe], input=code, text=True, check=True)
    sys.exit(subprocess.run([exe]).returncode)
