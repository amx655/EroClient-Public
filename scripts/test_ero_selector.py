from pathlib import Path
import subprocess, tempfile
tmp=tempfile.TemporaryDirectory()
exe=Path(tmp.name)/"selector"
s=Path("src/game/client/components/spectator.cpp").read_text()
a=s.index("	int aIds[MAX_CLIENTS]")
b=s.index("	Ui()->MapScreen();",a)
target=next(l for l in s.splitlines() if 'int Target = Matches' in l)
src='''
#include <algorithm>
#include <cassert>
#include <cstring>
struct Info {int m_ClientId, m_Team;};
struct Client {const char *m_aName;};
struct Test {
 static const int MAX_CLIENTS = 12, TEAM_SPECTATORS = -1, NO_SELECTION = -3;
 struct {Info *m_apInfoByDDTeamName[MAX_CLIENTS]{};} m_Snap;
 Client m_aClients[MAX_CLIENTS]{};
 Test *GameClient() {return this;}
 struct Recent {int m_Id;const char *m_aName;} m_aRecent[2]{{-1,""},{-1,""}};
 int select(const char *pQuery, int m_Cursor, bool m_Enter) {
 int m_First=0;
''' +s[a:b].replace('str_utf8_comp_nocase','strcasecmp').replace('str_utf8_find_nocase','strcasestr').replace('str_comp(','strcmp(') +target+'''
 return Target;
 }
};
int main(){
 Test t;
 Info list[12];
 for(int i=0;i<12;i++){
  list[i]={i,i==0?-1:0};
  t.m_Snap.m_apInfoByDDTeamName[i]=&list[i];
  t.m_aClients[i]={"Alpha"};
 }
 t.m_aClients[0]={"Hidden"};
 t.m_aClients[3]={"Beta"};
 t.m_aClients[5]={"Betamax"};
 assert(t.select("Hidden",0,false)==-3);
 assert(t.select("alpha",0,false)==-3);
 assert(t.select("BeTa",0,false)==3);
 assert(t.select("eta",0,false)==-3);
 assert(t.select("eta",0,true)==3);
 assert(t.select("",100,true)==11);
 assert(t.select("",-10,true)==1);
 assert(t.select("none",0,true)==-3);
 t.m_aRecent[0]={5,"Betamax"};
 assert(t.select("",0,true)==5 && t.select("",1,true)==1);
 t.m_aClients[5]={"Reused"};
 assert(t.select("",0,true)==1);
}
'''
subprocess.run(['g++','-std=c++17','-x','c++','-','-o',exe],input=src,text=True,check=True)
subprocess.run([exe],check=True)
