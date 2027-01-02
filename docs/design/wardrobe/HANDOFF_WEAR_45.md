# 衣橱 45° 穿戴贴片交接提示词（`wear_45/`）

把本文当作可直接执行的制作说明。读完本仓库后，产出 8 张缺失的 45° 三视图穿戴贴片，放到 `docs/design/wardrobe/wear_45/`。

本阶段只交付设计素材与预览图。不要改固件 C 文件、不要重打包 `chick_wardrobe.bin`、不要改视觉回归基线。

---

## 1. 背景：为什么需要第三套 `wear_45/`

小鸡衣橱当前有两套 1:1 穿戴贴片：

- 正面：`docs/design/wardrobe/wear/`（部分头饰/颈饰正面层实际取自 `sprites/`，见 `firmware/tools/pack_wardrobe.py` 的 `FRONT_SPECS`）
- 侧身：`docs/design/wardrobe/wear_side/`（朝左侧面；朝右由打包脚本镜像）

角色本体是 248×279 透明向量帧。下列动作是 **45° 四分之三侧面**，头部与颈部轮廓既不是正面，也不是纯侧面：

| 动作 | 运行时含义 | 为何现有贴片会错位 |
| --- | --- | --- |
| `profile_rest` | 白天 45° 侧停 | 头微侧、双眼仍可见，正面帽檐/墨镜会漂，侧面贴片又会挡住近侧眼睛 |
| `look` | 东张西望 / 空盆张望 | 头在 45° 附近摆动，正面与侧面锚点都对不齐 |
| `turn` | 慢转身 | 中间帧是 45° 过渡姿态 |
| `preen` | 挠羽毛 | 头颈扭转，颈饰需要贴合 45° 颈弧 |

因此穿戴头饰或颈饰时，固件目前用 `dressed_acc` 跳过这些 45° 动作（见 `firmware/main/chick_vec/chick_fsm.h`）。补齐 `wear_45/` 之后，才能把第三视角接入打包与运行时，恢复这些动作。

本仓库已放入 45° 基准帧与清理后的正/侧穿戴贴片，作为本次绘制的对齐底图和风格真值。

---

## 2. 必须阅读的仓库路径

先看图，再动笔。所有路径相对仓库根目录。

### 2.1 主基准：45° 侧停帧

| 文件 | 尺寸 / 格式 | 用途 |
| --- | --- | --- |
| `docs/design/wardrobe/base_45/base_45_profile_rest_f300_2x.png` | **496×558 RGBA** | **主对齐画布**。所有 `wear_45/*.png` 必须与这张图逐像素对齐 |
| `docs/design/wardrobe/base_45/base_45_profile_rest_f300_magenta.png` | **496×558，底色 `#FF00FF`** | 品红底对照，便于看清轮廓、帽檐和颈饰边缘有没有吃进羽毛 |
| `docs/design/wardrobe/base_45/base_45_profile_rest_f300.png` | **248×279 RGBA** | 1× 原尺寸，对应运行时角色帧 |
| `docs/design/wardrobe/base_45/base_45_turn_f269.png` | **248×279 RGBA** | 次要姿态检查：慢转身中间帧，确认贴片在转头过程中不会明显穿帮 |

姿态要点（以 2× 主基准为准）：

- 小鸡是 **右前方 45° 四分之三侧面**：双眼可见，嘴朝画面右侧，身体略朝右。
- 2× 图上角色大约落在 `x=109–386`、`y=131–521`。头顶绒毛在上方，脚在下方。
- 头饰贴合头顶与额前轮廓；颈饰贴合头身交界的 45° 颈弧。
- 品红底图只作观察，交付 PNG 必须是透明底，不能把品红或小鸡像素画进去。

### 2.2 风格 / 配色 / 描边真值

已清理的现有衣橱素材是唯一风格真值，不要另起画风：

- 正面穿戴：`docs/design/wardrobe/wear/`
  - `beanie.png` 132×111
  - `straw.png` 177×93
  - `pink_collar.png` 135×37
  - `red_bandana.png` 131×52
  - `plaid_scarf.png` 152×75
- 侧面穿戴：`docs/design/wardrobe/wear_side/`
  - `beanie.png`、`straw.png`、`bow_clip.png`、`sunglasses.png`
  - `plaid_scarf.png`、`red_bandana.png`、`pink_collar.png`、`mint_bow.png`
- 展示/部分正面层：`docs/design/wardrobe/sprites/`
  - 重点对照已修好的对称双镜片 `sprites/sunglasses.png`（98×40）
  - 以及 `sprites/bow_clip.png`、`sprites/mint_bow.png`
  - 其余 `sprites/*.png` 可作配色与花纹参考

对照时记住：现有 `wear/` 与 `wear_side/` 是裁切后的配件小图；**本次 `wear_45/` 必须是整幅 496×558 透明层**，配件画在与 2× 基准重合的位置上。

可选工具：`firmware/tools/clean_wardrobe_sprites.py`（抠图边缘清理，见第 6 节）。

---

## 3. 交付物

在仓库中新增目录 `docs/design/wardrobe/wear_45/`，放入以下文件。

### 3.1 八张透明穿戴贴片

全部为 **496×558 RGBA PNG**，透明底，与 `base_45_profile_rest_f300_2x.png` 直接对齐。

头饰：

1. `docs/design/wardrobe/wear_45/beanie.png`
2. `docs/design/wardrobe/wear_45/straw.png`
3. `docs/design/wardrobe/wear_45/bow_clip.png`
4. `docs/design/wardrobe/wear_45/sunglasses.png`

颈饰：

5. `docs/design/wardrobe/wear_45/plaid_scarf.png`
6. `docs/design/wardrobe/wear_45/red_bandana.png`
7. `docs/design/wardrobe/wear_45/pink_collar.png`
8. `docs/design/wardrobe/wear_45/mint_bow.png`

硬性画布规则：

- 宽高必须正好是 496×558，通道必须是 RGBA。
- 画面里 **只有配件本身**。禁止烘焙黄色鸡毛、橙色脸颊、眼睛、嘴、脚、阴影或品红底。
- 配件位置按 2× 基准上的 45° 头/颈来放，不要按正面或纯侧面去摆。
- 全透明像素的 RGB 应为 0。

### 3.2 预览接触表

另交一张合成预览，便于 2× 对齐目视检查：

- 建议路径：`docs/design/wardrobe/wear_45/preview_contact_sheet.png`
- 内容：把 8 张 `wear_45/*.png` 分别叠到 `docs/design/wardrobe/base_45/base_45_profile_rest_f300_2x.png` 上，排成接触表（可加文件名标签）。
- 预览图可以含小鸡，因为这是检查用合成图；8 张交付贴片本身仍然只能有配件。

---

## 4. 视觉与抠图验收规则

逐张在 2× 基准和品红底上检查。任一条款失败就重画该张，不要带病交付。

### 4.1 统一画风

- 扁平矢量风，深棕色描边，粗细和颜色跟随现有衣橱贴片。
- 配色、花纹、蝴蝶结形状、格子围巾、草帽粉带、毛线帽绒球，都要能和 `wear/`、`wear_side/`、`sprites/` 对上，像同一套衣服换了角度。
- 保持现有道具的可识别特征：毛线帽锯齿纹与米白绒球、草帽粉带与侧结、粉蝴蝶结发夹、薄荷绿领结、粉红圆领、红领巾结、红格围巾穗。

### 4.2 纯配件层与干净抠图

- 边缘零黄色鸡毛、零橙色脸颊渗色。
- 描边闭合、连续，没有缺口。
- 没有半透明灰白毛边、没有品红残边、没有脱离主体的碎点。
- 抗锯齿只出现在配件自身轮廓上，不要靠半透明晕圈去“融”进小鸡。

### 4.3 分件造型

**`sunglasses.png`**

- 右前方 45° 透视下，**两片镜片都必须完整**。
- 左镜片（远侧/画面左侧）略宽，右镜片（近侧/画面右侧）略窄，中间由鼻梁连接。
- 对照已修好的 `sprites/sunglasses.png`：正面是左右对称双圆镜；45° 图要做出透视宽窄差，但不得缺镜片、不得只剩单镜。
- 镜框压在双眼位置，不要漂到头顶或嘴上。可参考 2× 基准的双眼高度。

**帽子：`beanie.png`、`straw.png`**

- 帽檐/帽冠顺着 45° 头型 **轻微向右倾斜**。
- 毛线帽要盖住头顶绒毛根部，但不要把整颗头涂成帽子色。
- 草帽宽檐要有近大远小：朝画面右侧（近侧）的檐口更清楚，左侧檐口略收。

**发夹：`bow_clip.png`**

- 别在 45° 头顶偏侧的位置，蝴蝶结朝向与头的右转一致。
- 结和夹子都要完整，不要只剩半个结。

**颈饰：`plaid_scarf.png`、`red_bandana.png`、`pink_collar.png`、`mint_bow.png`**

- 顺着 45° 颈弧自然环绕，近侧更宽、远侧略收。
- 不要出现悬浮碎块、断开的带子或飞出体外的穗。
- 围巾/领巾的结或下垂端应落在 45° 胸前，跟随身体朝右的方向。
- 粉红圆领是贴颈的闭合圈，45° 下应看成略扁的椭圆环，而不是正面那条对称荷叶边的简单平移。

### 4.4 次要姿态抽查

把同一套 8 张贴片临时叠到 `base_45_turn_f269.png` 的 2× 放大图上（可最近邻或平滑放大到 496×558）做一眼检查：转头中间帧允许轻微偏差，但不能出现帽子飞离头顶、墨镜离开眼睛、颈饰悬空。`profile_rest` 2× 主基准仍是对齐的最终标准。

---

## 5. 建议制作步骤

1. 打开 `base_45_profile_rest_f300_2x.png` 与品红底图，确认 496×558 画布。
2. 对照 `wear/`、`wear_side/`、`sprites/` 临摹每件衣服的配色、花纹和描边。
3. 按右前方 45° 重画，不要把正面图或侧面图直接旋转/透视变形交差。
4. 导出纯配件透明 PNG，放到 496×558 画布上，位置与 2× 基准重合。
5. 按第 4 节逐张 QA。
6. 生成 `preview_contact_sheet.png`。
7. 如边缘仍有毛刺或渗色，走第 6 节清理脚本，再复查尺寸与对齐。

---

## 6. 交付之后

边缘自动清理可用：

```bash
/usr/bin/python3 firmware/tools/clean_wardrobe_sprites.py \
  --src docs/design/wardrobe \
  --dst /tmp/wardrobe_clean \
  --no-repair \
  --only wear_45/beanie.png wear_45/straw.png wear_45/bow_clip.png wear_45/sunglasses.png \
         wear_45/plaid_scarf.png wear_45/red_bandana.png wear_45/pink_collar.png wear_45/mint_bow.png
```

说明：

- `--no-repair` 跳过脚本里针对旧正面墨镜缺镜片、旧侧面围巾红点的专项修补，只做通用抠图清理。
- 当前脚本默认名单仍是既有 16 张正/侧/展示图；清理 `wear_45/` 时请显式传 `--only`。
- 脚本会保持输入宽高不变。清理后仍须回到 2× 基准上目视确认，自动清理不能替代造型验收。
- 本机跑素材脚本请用 `/usr/bin/python3`。

`wear_45/` 通过 2× QA 之后，下一步才是把第三视角槽位接入：

- `firmware/tools/pack_wardrobe.py`
- `firmware/main/chick_vec/chick_wardrobe.c`

那一步会扩展 `WDRB` 资源与运行时选图，并重新评估 `dressed_acc` 对 45° 动作的跳过策略。本交接不包含固件改动。

---

## 7. 完成定义

同时满足以下条件才算交付完成：

- [ ] `docs/design/wardrobe/wear_45/` 内 8 张 PNG 齐全，文件名与上文完全一致
- [ ] 每张都是 496×558 RGBA，透明底，无小鸡像素
- [ ] 叠在 `base_45_profile_rest_f300_2x.png` 上位置正确
- [ ] 墨镜双镜片完整且有 45° 宽窄差
- [ ] 帽子轻微右倾，颈饰贴合 45° 颈弧
- [ ] 无黄毛/橙颊渗色、无毛边、无碎点、描边闭合
- [ ] 存在 2× 合成预览接触表
- [ ] 未改固件 C 源码与视觉回归基线
