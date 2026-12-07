# 童年乐园

《童年乐园》是面向 PICO OpenXR 的第一人称游戏。进门是家庭玩具室，桌上的悠悠球、陀螺、玩具车和魔方都可以拿起来玩。选「去游乐园」会进入独立的室外地图。回到广场后选「回到家中」，即可重新进入玩具室。

## 第一次玩

| 环境 | 瞄准 | 确认 |
| --- | --- | --- |
| 支持眼动和手部追踪的 PICO 头显 | 授权眼动后看向目标。眼动暂不可用时，转头瞄准 | 拇指和食指捏合，松开后进行下一次选择 |
| PICO 模拟器 | 在眼手模式中用鼠标移向目标 | 单击左键模拟确认 |
| Mac 编辑器 | 在室外移动鼠标瞄准导览牌或设施操作文字 | 单击确认，Esc 从设施返回广场，再按一次回家 |

在家里先看向桌上的一件玩具，出现名称后捏合。可以远距离选取，也可以把右手伸到玩具旁捏取。室外的设施名都在喷泉前同一块导览牌上。看向某一格，名称变为金色时捏合即可前往。站台上的操作文字也会随瞄准变色。模拟器仅有头部准星输入时，可看向「去游乐园」停留 1.2 秒进园。在园内先转头，再对准设施名或返回文字停留 1.2 秒即可确认。

![PICO 模拟器内的家庭玩具室](Design/Gameplay/home.jpg)

## 在家玩什么

| 玩具 | 可以尝试 |
| --- | --- |
| 悠悠球 | 下甩、空转、提手回收，或把轮缘放低体验「遛狗」。动作菜单含 24 项花式示范。 |
| 陀螺 | 夹住柄，尖端靠近桌面，搓动后松开。四项挑战里要让它直立旋转两秒。 |
| 玩具车 | 在桌上推车过门，或从「遥控赛车」进入带弯道和维修区的三圈计时赛。手动与辅助转向分别记录成绩。 |
| 魔方 | 托住魔方，拨动外层后松手卡位。也可看向一面确认转层，支持打乱和撤销。 |
| 多米诺骨牌 | 从桌面补牌、推车碰铃开始。「机关模板」可体验跨房间接力，「万彩跃迁」包含 16,000 块骨牌。自由搭建支持木板、玻璃球与家具，布局可以保存。接力中断时可选「从停点续推」。 |

想按顺序游玩，选「开始游玩」串起四件玩具、桌面接力和全屋终场。已完成的关卡可以从「继续游玩」接续。想观赏骨牌，可选贴近跟随、全局跟随或固定视角。试跑期间菜单可收起。

## 去室外游乐园

园区围绕喷泉广场分布九处设施。导览牌固定在玩家前方，选中设施后到达相应的站台或观景位。

| 目的地 | 现场操作 |
| --- | --- |
| 过山车 | 瞄准「乘坐」捏合登车。从前车座位出发，驶离站台后捏合点亮星轨，四节车厢依次过弯、爬升并回站。 |
| 摩天轮 | 看向轮上的三颗不同星星，逐颗捏合连成星图。 |
| 海盗船、大摆锤 | 从站台登乘，在摆动过程中瞄准并收集目标。可提前返回站台。 |
| 旋转木马 | 看向「启动木马」并捏合，从地面观看两圈马杆和木马渐起、旋转一周、减速回位。 |
| 跳楼机 | 在地面操作「启动升降」。座椅组升至塔顶后，瞄准「捏合放行」可提前释放，等待也会自动落下回站。 |
| 激流勇进、碰碰车、飞椅 | 在观景位查看设施结构，捏合切换该区的空间特效。 |

![过山车装卸站内的车厢、候车栏杆与砖铺站台](Design/Gameplay/coaster-station.jpg)

![海盗船的船体、摆臂、木栈台与实拍天空](Design/Gameplay/pirate-ship.jpg)

![Unreal 游戏画面中的旋转木马](Design/Gameplay/carousel.jpg)

![碰碰车车场和黄色双座车体](Design/Gameplay/bumper-cars.jpg)

桌面调试时按 1 至 9 直达设施，0 回到广场。设备平面、座椅、承托结构和园区布局的设计参考见[园区设计图册](Design/RealPark/README.md)。

## 构建与验证

工程使用 Unreal Engine 5.8.4。默认家庭地图为 `/Game/Maps/Workshop`，室外地图为 `/Game/Maps/OutdoorPark`，两张地图均列入 Android Cook 配置。Mac 上可设置 `CHILDLIKE_UE_ROOT` 指向本机引擎安装。

```bash
Scripts/workshop.sh build
Scripts/workshop.sh play
Scripts/workshop.sh smoke
```

家庭自动试玩覆盖玩具物理、挑战、赛车及全屋骨牌。固定 120 Hz 的试玩已通过；固定 60 Hz 的测试中，万牌接力出现过中途停牌，自动补推尚不能覆盖每个停点。室外自动试玩会检查列车移动回站、星图连线、摆动设施、旋转木马和跳楼机复位，可单独运行。

```bash
Scripts/workshop.sh editor -game '/Game/Maps/OutdoorPark?game=/Script/ChildlikeFun.OutdoorParkMode' \
  -nullrhi -nohmd -unattended -nosplash -nosound -stdout \
  -ParkCaptureCoaster -ParkCaptureSwing "-ParkCapture=$PWD/Saved/ParkSmoke"
```

Android 构建需要 UE Android 目标平台、PICO Unreal SDK 6.2.1、SDK 36、Build Tools 35.0.1、NDK 27.2.12479018 和 JDK 21。将 SDK 压缩包放入 `downloads/`，随后执行：

```bash
Scripts/workshop.sh install-pico
Scripts/workshop.sh doctor
Scripts/workshop.sh package shipping
```

Shipping APK 输出到 `Saved/PICO/Review/Android_ASTC/`。本次双场景安装包沿用 1.0.0，可从 [GitHub Releases](https://github.com/neverEndingCode0/VrGames/releases/tag/pico-v1.0.0) 下载。头显上的眼动精度、捏合手感和帧率需要实机验收。

## 素材与参考

客厅窗帘和地毯使用编织纹理，草坪使用按世界坐标铺开的草纹，裸露钢件使用定向拉丝。园内设施使用带细微漆面颗粒的搪漆，顶棚下保留底色。四种材质各采样一张颜色与粗糙度合图和一张法线图。材质已随工程提交。重建时先用安装了 NumPy 和 Pillow 的 Python 运行 `Scripts/create_scene_finishes.py`，再通过 Unreal 的 PythonScript 命令加载同一脚本。

木纹、地板和墙面使用 CC0 纹理。中文字体图集由 UE 附带的 Droid Sans Fallback 生成。室外设计图为 AI 生成的建模参考。[木桌](https://polyhaven.com/a/wood_table_001) · [木地板](https://polyhaven.com/a/wood_floor) · [墙面](https://ambientcg.com/view?id=Plaster001) · [多米诺搭建参考](https://www.hevesh5.com/tutorials)

家庭阅读角使用带原始 UV 和纹理的沙发、垂吊灯具与盆栽，窗景截取自住宅庭院的同一张实拍全景。园区入口步道使用带木纹和漆面磨损的长椅及金属街灯。两处的道具按真实尺度摆放，保留玩具桌的操作空间。[沙发](https://polyhaven.com/a/sofa_03) · [吊灯](https://polyhaven.com/a/modern_ceiling_lamp_01) · [盆栽](https://polyhaven.com/a/potted_plant_02) · [庭院实景](https://polyhaven.com/a/residential_garden) · [木椅](https://polyhaven.com/a/painted_wooden_bench) · [街灯](https://polyhaven.com/a/street_lamp_01) · [CC0 授权](https://polyhaven.com/license)

海盗船和过山车座舱使用 Tripo Studio 生成的模型，两件资产在 Unreal 中均保留 8192 × 8192 的颜色贴图。海盗船的木船壳、桅杆和绳梯一起绕挂轴摆动。过山车四节车厢共用一份座舱网格和材质，每节按自己在轨道上的位置转向。车裙、象牙色饰条、镍色管件和软垫压杆分别使用独立材质。站台使用铺装砖和木条顶棚，登船口使用有支撑梁的木栈台。园区天际线使用实景全景。[Kloofendal 户外全景（CC0）](https://polyhaven.com/a/kloofendal_48d_partly_cloudy)

旋转木马的马身和碰碰车车体通过 Tripo Studio 生成。马身、鞍具与缰绳共用一个网格，十二匹木马随平台旋转；碰碰车保留独立的防撞圈轮廓、方向盘和座椅。园区树木使用实物树模型从两个方向烘焙的带透明遮罩图像，同一方向的实例在整张地图上合批绘制。[树木原模型](https://polyhaven.com/a/tree_small_02) · [旋转木马实景参考](https://disneyland.disney.go.com/attractions/disneyland/king-arthur-carrousel/)
