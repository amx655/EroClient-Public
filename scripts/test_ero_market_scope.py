"""Check Market, HUD and persisted navigation compatibility."""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
components = root / 'src/game/client/components'
market = (components / 'ero_market.cpp').read_text()
config = (root / 'src/engine/shared/config_variables_tclient.h').read_text()
labels = (root / 'data/languages/russian.txt').read_text()
for file in components.glob('*'):
    if file.suffix in {'.cpp', '.h', '.inc'}:
        assert not re.search(r'Ero Studio|Asset Studio|Color Studio|Texture Editor|Interface Layout|EroStudioOpen|CStudioPose|RenderStudio|CreateStudioSkin|EroLayout|STUDIO_KIND', file.read_text()), file
assert 'ero_layout_v1_' not in config
assert 'Ero Studio' not in labels and 'HUD Studio' in labels
for option in ('EroFilter', 'EroContrast', 'EroReduceFlash', 'EroQuiet', 'EroMapFade', 'EroMotionSpeed'):
    assert option in config
for entry in ('Market.Install(', 'Market.OpenDetail(', 'Sample(G, A', 'ToggleFavorite(', 'EroPresetPanel(', 'EroPack::Open(', 'EroPack::Seal(', 'Market.m_History', 'Market.m_Search', 'Market.m_Library'):
    assert entry in market, entry
assert 'layoutV1' in market and 'g_Config.m_EroLayout' not in market
print('Market, legacy collections, accessibility and HUD boundaries OK')
