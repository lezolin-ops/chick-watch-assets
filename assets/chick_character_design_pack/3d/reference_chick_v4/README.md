# 小鸡 v4：饱满脸颊与圆下脸

2026-10-24。按用户补充的两张三维截图修改脸型；原始四角度图继续作为角色设定依据。

- 扩大两侧脸颊，增加朝前的软组织体积，缩进脸下缘与腹部衔接，形成圆润下脸弧线；收圆底部轮廓，减少竖直侧壁感。
- 中空锥形鸟喙、舌头与 `beak_open` 控制沿用 v3。保存为独立版本，v3 保留。
- `Chick_Reference_Rigged.blend` 为可编辑动画主文件；GLB 为默认张嘴状态的基础骨架交换文件，不含嘴部驱动。
- 骨架自定义属性 `beak_open`（0–1）、`blink`、`squash`；8 根基础骨骼，使用方法见 v3 说明。
- `preview_Front.png` / `preview_ThreeQuarter.png` / `preview_Side.png` 为实际渲染；`face_reference_a/b.png` 为本次用户参考。
- `build_model.py` 可复现建模；`verify_export.py` 检查网格权重、UV、鸟喙壳体与三种开合状态的舌头相交，并导出 GLB；结果见 `rig_checks.json`。

状态：已实现（待外形验收）。这是依据参考做的造型调整，未宣称精确复制截图或完成全部动画验收。仅离线资产，无固件/模拟器修改。
