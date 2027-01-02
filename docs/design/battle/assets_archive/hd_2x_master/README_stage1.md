# Stage 1 HD assets

Source poses are stored at native resolution in /workspace/boss_art/raw_masters/ before creating these 2x sheets. See /workspace/boss_art/raw_masters/stage1_manifest.json.

Rebuild: python3 /workspace/boss_art/hd_2x_master/build_stage1_2x.py
Audit: python3 /workspace/boss_art/hd_2x_master/audit_stage1_2x.py

Frames are arranged in two rows, left to right, then top to bottom.
The two background layers are also packed losslessly, one above the other, into bg_forest_combined_2x.png for upload, because the Canvas reached its 20-asset limit. That combined file is uploaded under the name bg_forest_base_2x.png.
Watch-resolution derivatives are in /workspace/boss_art/hd_2x_master/watch_1x/.
