# 小鸡参考模型 v2

2026-10-24 / Blender 5.0.1 / 状态：已制作（待用户外形验收）。

## 文件

- `Chick_Reference_Rigged.blend`：原生主文件，含角色、8根骨骼、形态键、材质、UV、灯光、4台正交相机及打包的参考原图。
- `Chick_Reference_Rigged.glb`：交换文件，包含角色网格/骨架/材质；不包含 Blender 驱动逻辑、灯光和参考原图。以 blend 为动画工作源。
- `Reference_Comparison.png`：上排原图，下排 Blender 实际渲染。仅供视觉对比，不代表逐像素匹配；参考图的斜侧角度并非精确相机标定。
- `preview_Front/ThreeQuarter/Side/Back.png`：四视图。
- `preview_RigTest.png`：眨眼、轻微转头、抬翅、抬脚与压缩组合姿态检查。
- `build_model.py`：可复现建模脚本；`verify_export.py`：重开、导出和姿态检查脚本。
- `validation.json` / `rig_checks.json`：网格与骨骼统计、程序检查结果。

## 使用

打开 blend，选 `CHICK_RIG | pose controls`，进入 Pose Mode。

| 控制 | 用途 |
|---|---|
| root | 整体移动、旋转、跳跃 |
| body | 身体姿态 |
| head | 轻微头部动作；面部与身体采用同一高度权重渐变 |
| wing.L / wing.R | 左右抬翅、扇动 |
| foot.L / foot.R | 分别移动/旋转脚掌（FK，无 IK） |
| crest | 头毛摆动 |
| 骨架自定义属性 blink，0–1 | 双眼闭合与高光隐藏 |
| 骨架自定义属性 squash，0–1 | 带动头毛和面部的整体挤压 |

使用骨架的 squash 属性控制挤压。腮红还使用随身体变形后的 Shrinkwrap 贴合；这些 Blender 驱动与修正逻辑不直接移植到 GLB。

角色正面为 -Y、上方为 +Z，尺寸使用造型单位，未指定实际毫米尺寸。角色与 STUDIO 分集合，可隐藏摄影棚。材质为可编辑纯色材质，UV 为自动展开，未手工优化贴图接缝。

## 对稿与验证边界

依照输入图制作黄色无颈蛋形身体、双瓣头毛、棕黑椭圆眼、橙嘴、珊瑚腮红、三瓣翅膀和三趾脚。修正了早期形态键预览造成的头毛悬空、腮红穿插与法线接缝，并调整侧面翅膀厚度、材质曝光。

这是二维设定的三维解释，不是扫描或精确多视图重建。身体侧面厚度、头毛背面与翼根结构含推断；真侧面比原图第三幅更侧，无法把原图四幅当作严格一致的工程三视图。当前可见差异包括：头毛更有厚度且叶瓣较大，翼根与脚趾存在组件衔接，嘴的侧面更接近浮雕式开口；未声称与设定完全一致。当前头毛、翅膀、脚与躯干是独立组件，未做全身一体重拓扑。眼睛为缩放形态闭合，不是带眼睑的解剖式绑定。嘴为固定张嘴笑，尚无闭嘴、语音口型、完整表情库、IK或大幅运动的修正形态。

已重开文件，并对基础权重/UV/材质、眨眼驱动与姿态顶点有效性做程序检查，另检查四视图及组合姿态渲染。只验证小幅动作，不能视为完整生产动画验收。没有接入固件/模拟器，没有改变当前只播放开心跳的产品决策。

## 复现

```sh
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python build_model.py
/Applications/Blender.app/Contents/MacOS/Blender -b --factory-startup --python verify_export.py
```

脚本输出到脚本所在目录，重建会覆盖本目录同名交付文件；修改模型前请另存。
