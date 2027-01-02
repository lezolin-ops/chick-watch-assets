# 3 阶「青岚战鹰」战斗关键帧美术接力单（供 Gemini 客户端出图）

- **目标分支**：`feat/stage3-idle-test`（PR #10，未合并 `main`）
- **唯一外观锚定图（必传）**：`docs/design/battle/assets_archive/raw_masters/stage3_hawk_idle_raw.png`
  - GitHub 查看：`https://github.com/lezolin-ops/chick-watch-assets/blob/feat/stage3-idle-test/docs/design/battle/assets_archive/raw_masters/stage3_hawk_idle_raw.png`
  - Raw 原图：`https://raw.githubusercontent.com/lezolin-ops/chick-watch-assets/feat/stage3-idle-test/docs/design/battle/assets_archive/raw_masters/stage3_hawk_idle_raw.png`
- **已完成并归档**：`stage3_idle_8f`（纯睁眼增强呼吸）、`stage3_blink_2f`（独立眨眼）、`stage3_vfx_gale_slash_4f`（4 帧青金风雷斩击特效）。
- **待接力补齐**：以下 15 张 `1024×1024` 独立单帧角色关键帧原图（1 张图 = 1 个姿势，严禁拼多格表）。

## 全局锁定铁律（每张必须遵守）

1. **角色锁定**：严格对齐 `stage3_hawk_idle_raw.png` 的 3 阶「青岚战鹰」，全程**面朝右侧**——3 缕青蓝羽翎+浅金头冠、锐利鹰眼（深棕眉骨+白眼白+深棕瞳孔，禁止发光橙眼）、钩状金喙、奶油白 V 形胸羽、香槟金躯干与上翼覆羽、深钴蓝分层飞羽、4–5 片青蓝尾羽、金黄鳞腿与暗色弯曲利爪。
2. **画风锁定**：绘本哑光厚涂赛璐璐质感 + 均匀闭合暖深棕色描边（`#2E2219`），笔触粗细与饱和度与锚定图完全一致。
3. **抠图友好**：`100%` 纯平纯白背景（`#FFFFFF`），**禁止**任何地面阴影、投影、地板线、速度线、发光气场、斩击刀光、文字或边框；四周留白 `10%–12%`，不得裁切翅尖、尾羽、头冠或利爪。

## 15 张独立关键帧清单

### 第一组：Attack 攻击（6 张，`stage3_attack_6f`）
1. `stage3_hawk_crouch_attack`：双爪稳踩地面、屈膝压低重心蓄力，双翼紧收在背后如蓄力弹簧，身体前倾、眼神死盯右前方。
2. `stage3_hawk_attack_1`：爆发前扑起手，后爪蹬地、前爪抬起准备挥击，近侧青金主翼高高向后上方甩起蓄势。
3. `stage3_hawk_attack_2`：攻击命中爆发帧——身体猛向前右突刺，近侧青金翼化作羽刃向前下方凌厉斜斩，前爪张开向右侧狠抓，远侧翼在背后展开平衡，鹰喙微张战吼（纯角色动作，不画刀光特效）。
4. `stage3_hawk_attack_3`：斩击余势延伸帧，挥出的翅膀顺势延展至胸前低位，身体前倾，头冠青翎与青蓝尾羽向后飘扬，前爪即将落地制动。
5. `stage3_hawk_attack_4`：制动落地帧，双爪重新稳稳抓地，翅膀收回至半展开平衡态，胸膛重新抬起。
6. `stage3_hawk_attack_5`：收招回位帧，双爪稳踩地面，姿态几乎回到锚定图的待战站姿（略带前倾余韵），准备衔接待机。

### 第二组：Guard 格挡（3 张，`stage3_guard_4f` 第 0 帧复用 `crouch_attack`）
7. `stage3_hawk_guard_1`：双翼前收成“羽盾”防御姿态——双爪扎稳地面，左右两只青金翅膀同时向前合拢挡在胸前与脸侧形成厚实羽盾，锐利鹰眼从翅膀上沿紧盯右侧。
8. `stage3_hawk_guard_2`：受击反震硬抗帧，双翼羽盾紧压抵住重击，身体略微后仰受震，双爪紧扣地面，鹰眼凌厉半眯扛住冲击。
9. `stage3_hawk_guard_3`：羽盾反震弹开帧，双翼利落向外震开卸力，姿态挺拔恢复迎战。

### 第三组：Ultimate 必杀「青岚裂空斩」（6 张，`stage3_ultimate_6f`）
10. `stage3_hawk_crouch_ultimate`：地面深度蓄势下蹲，双爪紧抓地面，双翼紧贴背后收束，低头凝神积蓄爆发力。
11. `stage3_hawk_ultimate_1`：猛烈蹬地腾空起飞，双爪离地向上跃起，左右两只青金大翼同时向上大幅张开。
12. `stage3_hawk_ultimate_2`：高空蓄势最高点，整只战鹰悬在空中，左右两只巨大青金翅膀向两侧完整展开成极具气势的 V 字大翼展，双爪收拢准备俯冲斩击。
13. `stage3_hawk_ultimate_3`：高速俯冲突袭帧，身体向右前方倾斜俯冲，双翼向后收成锐利高速羽刃剪影，利爪向前探出。
14. `stage3_hawk_ultimate_4`：必杀「青岚裂空斩」爆发斩击帧——空中全速向右前方水平斜斩，近侧羽翼与利爪极度舒展劈砍，远侧翼向后展开，鹰喙大张锐鸣（纯角色动作，不画发光刀光）。
15. `stage3_hawk_ultimate_5`：霸气落地收势帧，双爪稳稳重落地面抓稳，双翼在背后骄傲半展收势，目光凌厉直视右前方。

## 交付回收
将生成的 15 张原图按上述文件名（或 `1.png`~`15.png`）放到 `docs/design/battle/stage3_raw_inbox/`（或提交到本分支），由工程管线自动完成：
1. 分析式零白晕去底与 `1024×1024` RGBA 归档（`raw_masters/`）
2. 统一缩放、脚底基准线 `foot_y=303` 对齐（腾空帧自然离地并稳落回 `303`）
3. 导出 `2×` / `1×` 序列帧、纯黑底逐帧网格检查图与 `2×` 动态预览 GIF，通过 `audit_stage3_hawk_2x.py` 0 错误门禁后推送到 PR #10。
