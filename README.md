# 童年乐园

《童年乐园》是面向 PICO OpenXR 的第一人称游戏。进门是家庭玩具室，桌上的悠悠球、陀螺、玩具车和魔方都可以拿起来玩。选「去游乐园」会进入独立的室外地图。回到广场后选「回到家中」，即可重新进入玩具室。

## 第一次玩

| 环境 | 瞄准 | 确认 |
| --- | --- | --- |
| 支持眼动和手部追踪的 PICO 头显 | 授权眼动后看向目标。眼动暂不可用时，转头瞄准 | 拇指和食指捏合，松开后进行下一次选择 |
| PICO 模拟器 | 在眼手模式中用鼠标移向目标 | 单击左键模拟确认 |
| Mac 编辑器 | 在室外移动鼠标瞄准导览牌或设施操作文字 | 单击确认，Esc 从设施返回广场，再按一次回家 |

在家里先看向桌上的一件玩具，出现名称后捏合。可以远距离选取，也可以把右手伸到玩具旁捏取。室外的设施名都在喷泉前同一块导览牌上。看向某一格，名称变为金色时捏合即可前往。站台右下方的「乘坐」和左下方的返回按钮随瞄准变色，点中整块底板都可以确认。乘坐时返回按钮跟随座位，并保留在左下方。模拟器中移动鼠标即可接管瞄准，鼠标停住时可以照常点击。模拟器仅有头部准星输入时，可看向「去游乐园」停留 1.2 秒进园。在园内先转头，再对准设施名或返回文字停留 1.2 秒即可确认。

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

园区围绕喷泉广场分布九处设施，园区边界约 620 × 572 米，中心环路约 409 米。导览牌可直达各站台和「巡游大道」。也可以沿铺装步道游览，桌面用 WASD 行走、方向键转头，PICO 用左摇杆行走。走近过山车时可瞄准「登车区」进站，乘完从「出口」返回原先的步行位置。过山车与摩天轮之间有约 95 米的湖畔步道，沿途设两个观景台。走到摩天轮后沿遮棚下的候乘道前行，瞄准「登上座舱」即可直接登舱。乘完后从站台「出口」进入另一侧的离场通道。激流勇进和碰碰车之间还有 136 米的林间步道，沿途设三处遮阴休息点。碰碰车馆到旋转木马有约 119 米步道，经入口大道抵达木马广场。从木马广场可再沿约 103 米的花园步道走到飞椅，再沿约 113 米的园路走到海盗船。离开导览牌或开始骑乘后，操作牌会短暂出现再收起。PICO 向下看，桌面把鼠标移到画面下方，可唤出「回广场」或「返回站台」。跳楼机的放行窗口会主动显示提示。

游乐园与家庭场景共用半透明手。PICO 可用注视加捏合或手柄确认。模拟器可以移动鼠标瞄准并单击，画面里的默认手势用于显示手的位置。家庭赛车开始计时后，完整菜单缩为边缘控件，手眼模式仍保留转向和油门、刹车操作。

巡游大道全长约 1.61 公里，路宽约 8.5 米，围绕园区闭合。入口广场、激流勇进、摩天轮和海盗船都有步行支路接入外环。沿途可以在水景花园看喷泉，也可以走进演艺广场，瞄准「点亮舞台」并确认，播放一轮约 16 秒的灯光。

| 目的地 | 现场操作 |
| --- | --- |
| 过山车 | 瞄准「乘坐」进入前车座位，再选「扣好安全杠」。安全杠和站台门到位后发车。四节车厢沿约 806 米轨道爬升、倾斜过弯并回站，行驶途中操作牌会隐藏。PICO 向下看，桌面把鼠标移到画面下方，可唤出「返回站台」和「点亮星轨」。 |
| 摩天轮 | 在站台瞄准「登上座舱」，透过全景窗观景并可在顶部捏合连星。之后座舱继续转回站台，也可提前退出。 |
| 海盗船、大摆锤 | 从站台登乘，在摆动过程中瞄准并收集目标。可提前返回站台。 |
| 旋转木马 | 选择「一层乘坐」或「二层乘坐」即可从马背视角体验两圈，也可沿楼梯走到二层登乘。选「启动木马」可以留在场边看。 |
| 跳楼机 | 在地面操作「启动升降」。座椅组升至塔顶后，瞄准「捏合放行」可提前释放，等待也会自动落下回站。 |
| 激流勇进 | 在观浪台选「放船」可留在岸边看落水。在观浪台或沿坡板走到码头，都可以瞄准「乘坐」，第一人称体验约 284 米的闭合航线，经过地面弯道、爬升、高架回转和落水，再靠回原码头。 |
| 碰碰车 | 从林间步道抵达碰碰车馆后，沿候乘通道走到「驾驶」标牌，确认即可入座。看向目标方向转向，碰到车辆或边栏时车会回弹。瞄准「结束驾驶」时车辆停住，步行进馆的游客可从独立通道离场。 |
| 飞椅 | 从候乘区瞄准「乘坐飞椅」登上座椅，第一人称随座椅外摆、旋转两圈后回站。运行中可选「返回站台」。 |

![过山车装卸站内的车厢、候车栏杆与砖铺站台](Design/Gameplay/coaster-station.jpg)

![海盗船的船体、摆臂、木栈台与实拍天空](Design/Gameplay/pirate-ship.jpg)

![Unreal 游戏画面中的旋转木马](Design/Gameplay/carousel.jpg)

![碰碰车车场和黄色双座车体](Design/Gameplay/bumper-cars.jpg)

过山车站台设有带遮棚的折返候乘区和调度窗口。登车位按车厢分隔，另一侧设出站通道。登车门关好后列车发车，回站时重新打开。海盗船的排队入口和出口分别通向候车区与侧边步道。园区采用导览牌直达设施，进入站台后仍可直接选择乘坐。设计参考 [Europa-Park 的 WODAN](https://www.europapark.de/en/theme-park/attractions/wodan-timburcoaster)、[Efteling 的海盗船](https://www.efteling.com/en/park/attractions/halve-maen)和 [Efteling 的排队入口说明](https://www.efteling.com/en/park/information/single-rider-queue)。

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

Shipping APK 输出到 `Saved/PICO/Review/Android_ASTC/`。本次双场景安装包沿用 1.0.0，可从 [GitHub Releases](https://github.com/neverEndingCode0/VrGames/releases/tag/pico-v1.0.0) 下载已发布构建。头显上的眼动精度、捏合手感和帧率需要实机验收。

## 素材与参考

客厅窗帘和地毯使用编织纹理，草坪使用按世界坐标铺开的草纹，裸露钢件使用定向拉丝。园内设施使用带细微漆面颗粒的搪漆，顶棚下保留底色。四种材质各采样一张颜色与粗糙度合图和一张法线图。材质已随工程提交。重建时先用安装了 NumPy 和 Pillow 的 Python 运行 `Scripts/create_scene_finishes.py`，再通过 Unreal 的 PythonScript 命令加载同一脚本。

木纹、地板和墙面使用 CC0 纹理。中文字体图集由 UE 附带的 Droid Sans Fallback 生成。室外设计图为 AI 生成的建模参考。[木桌](https://polyhaven.com/a/wood_table_001) · [木地板](https://polyhaven.com/a/wood_floor) · [墙面](https://ambientcg.com/view?id=Plaster001) · [多米诺搭建参考](https://www.hevesh5.com/tutorials)

家庭阅读角使用带原始 UV 和纹理的沙发、垂吊灯具与盆栽，窗景截取自住宅庭院的同一张实拍全景。园区入口步道使用带木纹和漆面磨损的长椅及金属街灯。两处的道具按真实尺度摆放，保留玩具桌的操作空间。[沙发](https://polyhaven.com/a/sofa_03) · [吊灯](https://polyhaven.com/a/modern_ceiling_lamp_01) · [盆栽](https://polyhaven.com/a/potted_plant_02) · [庭院实景](https://polyhaven.com/a/residential_garden) · [木椅](https://polyhaven.com/a/painted_wooden_bench) · [街灯](https://polyhaven.com/a/street_lamp_01) · [CC0 授权](https://polyhaven.com/license)

海盗船和过山车座舱使用 Tripo Studio 生成的模型，两件资产在 Unreal 中均保留 8192 × 8192 的颜色贴图。海盗船的木船壳、桅杆和绳梯一起绕挂轴摆动。过山车四节车厢共用一份座舱网格和材质，每节按自己在轨道上的位置转向。车裙、象牙色饰条、镍色管件和软垫压杆分别使用独立材质。站台使用铺装砖和木条顶棚，登船口使用有支撑梁的木栈台。园区天际线使用实景全景。[Kloofendal 户外全景（CC0）](https://polyhaven.com/a/kloofendal_48d_partly_cloudy)

旋转木马的马身和碰碰车车体通过 Tripo Studio 生成。马身、鞍具与缰绳共用一个网格，十二匹木马随平台旋转；碰碰车保留独立的防撞圈轮廓、方向盘和座椅。园区树木使用实物树模型从两个方向烘焙的带透明遮罩图像，同一方向的实例在整张地图上合批绘制。[树木原模型](https://polyhaven.com/a/tree_small_02) · [旋转木马实景参考](https://disneyland.disney.go.com/attractions/disneyland/king-arthur-carrousel/)

摩天轮采用两侧轮架、交叉撑和直立座舱。激流勇进的岩壁和坡脚石使用实物扫描，水槽和落水池加入不规则水纹。木舟入水时掀起水雾，泡沫随后沿水面散开。花坛由 CC0 植株模型烘焙成成簇的白花灌木，植株从花槽土面生长。[Gerstlauer 摩天轮](https://www.gerstlauer-rides.de/en/products/giant-wheels) · [Europa-Park 激流勇进](https://www.europapark.de/en/theme-park/attractions/tirol-log-flume) · [岩壁扫描](https://polyhaven.com/a/rock_face_02) · [坡脚石扫描](https://polyhaven.com/a/boulder_01) · [花灌木](https://polyhaven.com/a/shrub_01)

国内实景参考用于校对候车区、检修通道和入口结构。激流勇进增加独立提升侧道和顶部检修通道，旋转木马增加门柱、灯具及近景饰条，大摆锤站台补了分段金属裙边和座椅束缚细节。[长隆超级激流](https://www.chimelong.com/gz/chimelongparadise/exhibition/7717.html) · [长隆超级大摆锤](https://www.chimelong.com/gz/chimelongparadise/exhibition/2354.html) · [上海迪士尼旋转木马实拍](https://static.shanghaidisneyresort.com/tridion/prod/zh-cn/system/images/shdr-att-fantasia-carousel-01-new_tcm1874-114814.jpg)

设备基座和近景地面采用带法线及粗糙度的实拍混凝土、沥青材质。座椅、箱体和标牌主体使用轻量圆角网格，近处投影由两级级联阴影覆盖。近期画面按长隆设施的入口视角、护栏、板件接缝和光照逐项核对。[混凝土实拍贴图（CC0）](https://polyhaven.com/a/worn_concrete_floor) · [沥青实拍贴图（CC0）](https://polyhaven.com/a/worn_asphalt)
