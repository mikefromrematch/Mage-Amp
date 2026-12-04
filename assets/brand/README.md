# MAGE brand

Shared logos for every plugin in the MAGE suite.

- `mage_mark_original.png`, `mage_wordmark_original.png`: the originals (black ink on white).
- `*_light.png`: light ink on transparent, for dark UIs.
- `spell_sigil_light.png`: the Spell plugin symbol, painted by `spell_sigil_generator.py`.
- `mage_icon.png`, `spell_icon.png`, `attuner_icon.png`, `orb_icon.png`, `omen_icon.png`, `familiar_icon.png`, `hex_icon.png`: app icons (1024 px), all drawn by
  `make_app_icons.py <repo root>` (needs Pillow) on one shared tile.
- `orb_brush_light.png`, `attuner_brush_light.png`, `omen_brush_light.png`, `familiar_brush_light.png`, `hex_brush_light.png`: the Orb, Attuner, Omen, Familiar and Hex symbols, painted in the
  mark's brush-ink style by `brush_symbols.py <repo root>` (needs numpy and Pillow). `make_app_icons.py`
  turns them into the app icons.
- `familiar_blank_light.png`: the Familiar cat without pupils. The plugin's window draws those itself, so they can move.
- `hex_frame_light.png`: Hex's hexagon, empty. The plugin's window draws its rings inside it.
