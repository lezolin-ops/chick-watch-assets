# 小鸡 v3：中空锥形鸟喙

2026-10-24，基于 v2，其它造型沿用。状态：已实现（待用户外形验收）。

本版按用户反馈替换了旧版扁平口腔、U 形边条和实心上嘴。上下喙是渐细的半锥壳，有真实内壁、0.018 造型单位的壁厚和圆滑边缘。身体的嘴部开出凹槽，内部由深色弧形口腔衬里包围；舌头放在下喙内，随下喙开合。旧版文件保留在 `../reference_chick_v2/`。

## 使用

- **`Chick_Reference_Rigged.blend`**：动画主文件。选择 `CHICK_RIG | pose controls`，在 Object Properties → Custom Properties 中调整 **`beak_open`**（0 闭合、1 张开；默认 1），可插入关键帧。下喙与舌头的 BeakOpen 形态键由此属性共同驱动。
- `blink` 和 `squash` 以及 8 根基础骨骼沿用 v2。
- 上下喙保留 Subdivision / Solidify / Bevel 修改器；材质分外壳与内壁，方便调整。
- **`Chick_Reference_Rigged.glb`**：导出默认张嘴状态，应用壳体厚度并保留基础骨架，不导出 Blender 的表情驱动/形态键。后续嘴部动画请用 blend 原文件。
- `Beak_Details.png`：三角度与三种开合状态对照；`preview_*.png`：全身正面、斜侧面、侧面；`beak_*.png`：嘴部放大与开合检查。
- `build_model.py` / `verify_export.py`：可复现生成和验证脚本；`rig_checks.json`：检查结果。

## 验证范围

检查 Blender 保存文件重开、网格权重与 UV、旧嘴移除、0/0.5/1 开合驱动、上下喙壳体闭合边界、舌头与上下喙在三个开合采样状态的三角面相交，并渲染三角度与开合特写检查内壁、口腔和舌头位置。闭合指嘴形控制的最小位置，不是面部完整密封的工程承诺。

开合使用线性形态键近似转动，中间值不是严格刚体铰链；这版还不是完整语音口型系统。沿用的其他组件和大幅身体动作仍需动画验收。没有改固件或模拟器。

## 重建

在本目录运行：

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python build_model.py
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python verify_export.py
```

重建会覆盖本目录同名文件，手工编辑前请另存。
