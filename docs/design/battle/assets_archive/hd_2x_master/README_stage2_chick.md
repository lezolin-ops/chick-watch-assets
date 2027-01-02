# Stage 2 chick HD assets

Raw transparent sources: /workspace/boss_art/raw_masters/stage2_chick_*_raw.png
Manifest: /workspace/boss_art/raw_masters/stage2_chick_manifest.json
Untouched original generated images: /workspace/boss_art/raw_masters/originals/stage2_chick_*

Rebuild 2x masters, Canvas uploads, and 1x watch sheets from the archived raw sources:
    python3 /workspace/boss_art/hd_2x_master/build_stage2_chick_2x.py
Audit:
    python3 /workspace/boss_art/hd_2x_master/audit_stage2_chick_2x.py

The 2x masters and Canvas uploads use two columns, left to right and then top to bottom.
Watch sheets are horizontal strips.
Do not rerun archive_stage2_chick_raw.py on its own: it creates the initial archive and
would overwrite the later high-resolution replacements and corrections.
