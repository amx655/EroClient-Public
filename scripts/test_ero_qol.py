"""Static consistency checks for the HUD settings, destinations and release translations."""
import json
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
ui = root / 'src/game/client/components'
config = (root / 'src/engine/shared/config_variables_tclient.h').read_text()
widgets = (ui / 'ero_widgets.h').read_text()
labels = (root / 'data/languages/russian.txt').read_text()
fields = re.findall(r'(?m)^MACRO_CONFIG_INT\((EroWidget\w+), (\w+), (\d+), (\d+), (\d+), CFGFLAG_CLIENT \| CFGFLAG_SAVE,', config)
assert len(fields) == len({row[1] for row in fields}) == 94
for field, _, default, low, high in fields:
    assert int(low) <= int(default) <= int(high)
    assert widgets.count('g_Config.m_' + field + ',') == 1
rows = [json.loads('[' + line[1:-2] + ']') for line in (ui / 'ero_search.inc').read_text().splitlines() if line.startswith('{')]
tables = (ui / 'menus_settings.cpp').read_text().split('apFolders[12][8] = {')[1].split('};')[0].strip().splitlines()
folders = {i*10+j+1 for i, line in enumerate(tables) for j, _ in enumerate(re.findall('"([^"]+)"', line))}
assert {row[1] for row in rows if row[1]} == folders
assert {row[0] for row in rows} == set(range(16))
assert {row[2] for row in rows if row[2] >= 0} == set(range(16))
for query, dest in [('фпс',92),('estimated finish',92),('пинг',92),('таймаут',93),('mention',93),('logo',91)]:
    assert any(f == dest and query in (t+' '+k).casefold() for _,f,_,t,k in rows)
for text in ['Configure HUD','Ero Notifications','Estimated finish','Search settings','You were mentioned','Connection timed out']:
    assert '\n'+text+'\n== ' in labels
print(len(rows), 'destinations;', len(fields), 'saved widget fields;', len(folders), 'folders')
