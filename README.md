# 童年乐园

《童年乐园》1.0.0 使用 Unreal Engine 5.8.4 和 PICO OpenXR，面向 PICO OS 6。从「开始游玩」进入第一人称开园路线，先完成四件玩具的挑战，再补好桌面接力，最后让 10,000 块多米诺骨牌在全屋依次倒下。「万彩跃迁」提供 16,000 块骨牌的立体机关，自由搭建也可以使用同样的数量。

[下载 1.0.0 安装包与评审素材](https://github.com/neverEndingCode0/VrGames/releases/tag/pico-v1.0.0)

## 室外园区预览

[全园实景总览和九项设施结构图](Design/RealPark/README.md)是当前的建模参考。每项分别提供实景图和包含平面、剖面及构件细节的结构图。大厅导览牌的「游乐园预览」可进入新关卡。Windows 可从工程目录直接启动：

```powershell
& 'F:\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe' "$PWD\ChildlikeFun.uproject" -game '/Game/Maps/OutdoorPark?game=/Script/ChildlikeFun.OutdoorParkMode'
```

`0` 看全园，`1` 到 `9` 切换设施，`Esc` 返回。摩天轮视角里，用鼠标选中三颗星并单击连线。其余设施可单击查看 XR 效果草案。PICO 的视线及捏合接入了同一选择逻辑，设备上的体验仍待验收。

## 乐园大厅改造

大厅参考概念图里的社区玩具俱乐部。奶油墙、暖木拱门和彩旗围出室内空间，青绿导览牌采用两列三排的彩色卡片。左侧暖色玩具桌和右侧蓝色赛车场用陈列模型提示玩法，木拱后的多米诺展示引导玩家进入机关工坊。原来的实体玩具仍在中央操作桌，选入口会直接进入已有玩法。

大厅里还藏着「星星铃」。看向三个展区里的星星，捏一下即可收下。每枚星星响一个音，找齐后会响起三音铃声，同时解锁导览牌底部的「星光合奏」。看星环依次亮起，再按相同顺序瞄准星星并捏合。三轮分别有 3、4、5 个音符，忘记顺序可以选「再听一遍」。静音时也能跟着星环游玩。集星进度自动保存。赛车橱窗的小车会绕场巡游，看向导览卡片片刻会出现玩法提示。

| 阶段 | 交付与验收 |
| --- | --- |
| 导览与操作 | 六张导览卡分别通往开园路线、赛车、四项挑战、机关模板、桌面连锁与自由搭建。看向卡片时高亮，捏合后播放确认音效。开园进度、搭建布局和赛车纪录继续使用原存档。 |
| 游玩区美术 | 在木拱与青绿导览牌的基础上，完善各区的家具、灯光、招牌和反馈音效。用真实头显视野检查坐姿、站姿下导览牌和玩具桌的可见范围。 |
| PICO OS 6 验收 | 在模拟器验证六入口、返回和重试流程。在头显验证眼动授权、左右手捏合、拿放与追踪暂失，并测量全屋机关和自由搭建的帧时间。 |

## PICO OS 6 眼手操作

在支持眼动的 PICO OS 6 头显上启用视线追踪，并在首次提示时授权。看向卡片，拇指与食指捏合确认。拿玩具时，可以用右手靠近捏取，或看向玩具后捏合拿起。眼动暂不可用时可用头部准星瞄准，再捏合确认。[PICO Unreal 眼动追踪](https://developer-cn.picoxr.com/document/unreal-openxr/eye-tracking/)

在 PICO Emulator 中移动鼠标瞄准，左键确认时准星周围会短暂亮起光点。想直接体验立体连锁，可从首页进入「机关模板」，选「万彩跃迁」，开启「贴近跟随」并释放玻璃球。

### 室外乐园的验证进度

Windows 自动试玩生成了十个机位的截图，验证了过山车的列车移动与自动回站、摩天轮星图、大摆锤和海盗船的收集逻辑，以及双摆设施的停机复位。室外乐园的参考图及设施结构约定见[设计文档](Design/RealPark/README.md)。

Windows 打包生成的室外乐园测试包位于 `Saved/PICO/CoasterFinal/Android_ASTC/ChildlikeFun-arm64.apk`。PICO OS 6.3 模拟器已成功安装该包。默认图形配置曾在 NVIDIA Vulkan 编译模块中崩溃。改用软件 Vulkan 后可开机，但 PICO 系统的材质编译日志报告找不到 `staticReprojection.glsl`，随后 `com.pico.spatial.runtime` 反复退出，游戏启动请求停在系统队列。合成捏合已由宿主发送，进园、登乘、命中和离场仍待在模拟器内验证。

## 在 PICO 模拟器里玩

桌面自由玩位于虚拟大厅。悠悠球平放、陀螺侧卧，玩具车和魔方也直接放在桌面上。

在模拟器窗口里移动鼠标，把白点移到按钮、玩具或摆放位置，再用左键确认。PICO 的鼠标眼手追踪模式会把左键转换为捏合。若模拟器进入右手柄模式，可在底部「交互模式」切换到「眼手模式」（Eye Gesture Mode）。拿玩具时，透明手会伸过去把玩具拿到身前。`Q` 和 `E` 调整视角高度。[PICO 模拟器鼠标眼手追踪](https://developer.picoxr.com/blog/pico-emu-handtrack/)

- 首页选「遥控赛车」，或拿起玩具车后选「前往赛道」，进入三圈计时赛。原创赛道有弯道、红白路肩和维修区。模拟器左键选择油门、刹车、倒车和转向，默认开启转向辅助。头显可用右扳机加速、右摇杆转向、左扳机刹车。完成后显示本机最佳成绩，辅助和手动驾驶分别记录。Mac 预览用 `V` 进出赛道，`WASD` 驾驶，`R` 复位。[F1 官方路肩术语](https://www.formula1.com/en/latest/article/f1-glossary-k-o.6g2hrWHA2pyxbXoe8FT9Db)
- 拿起悠悠球后选「花式示范」。四组共 24 项，分别练习甩球、摆动、触地滚动和收球。透明手演示发力，彩色光迹随球运动。结束后可选「重新绕线」继续练习。[YoYoExpert 入门花式](https://yoyoexpert.com/pages/learn-yoyo-tricks)
- 魔方支持手指连续拨层和松手吸附。转动时对应色层亮起，卡位时有声音反馈。「三步练习」适合热身，「撤销」回退上一次转动。

### 开园路线

- 首页选「开始游玩」。推车过门、让陀螺直立旋转、收回悠悠球两次，再复原魔方。每关都可以重摆，四关完成后查看用时并进入「桌面接力」。
- 桌面接力需要用黄牌补好缺口，再推车让骨牌碰铃。连锁停下时可「再试一次」。碰铃后解锁开园路线的「全屋终场」。
- 全屋终场使用「万牌潮汐」。放开玻璃球后，长廊和各房间依次接力。某段停下时可以「从停点续推」。所有骨牌倒下并碰响终点铃后，可「查看通关」、进入自由搭建，或者再走一遍开园路线。
- 每通过一关或完成一次接力都会自动保存。关掉游戏后，从首页的「继续游玩」接着最后一次通过的关卡。首页也可直接选择各个独立玩法。

- 「万彩跃迁」有 16,000 块骨牌。长廊启动后，画廊、餐厅、书房和花房先跑床面及桌面路线，沿木坡下到地面，再触发花形螺旋和彩波长阵。「万牌潮汐」「星轨宅邸」各有 10,000 块，「回声工坊」有 1500 块。模板切换会保留自由搭建布局。造型和机关参考 Hevesh5 的原视频及教程。[The Colossal Spiral](https://www.youtube.com/watch?v=gVs5zWMNubg) · [螺旋、分流和弹珠机关教程](https://www.hevesh5.com/tutorials)
- 启动前和试跑中都可以打开「镜头模式」。三档直接控制玩家的第一人称站位，头显始终保留转头和探身。下次启动机关时会使用上次在菜单里选定的镜头。
  - 「贴近跟随」取正在倾倒骨牌的位置调整第一人称站位、朝向和俯仰。沿长廊通过门洞时连续移动，分流接力到其他房间时用淡入淡出切换。
  - 「全局跟随」在各房间的高处看整体图案，接力到别的房间时切换观景点。
  - 「固定视角」保留当前观景站位，可用「选房间」改换站位。跟随中可以点「固定视角」或按右手柄 `B` 回到跟随前的站位。
- 倒牌开始后，大菜单会收成视野右上角的「菜单」按钮。点按按钮可展开，移开视线约 3.5 秒后自动收起。用头部准星时也可以按 `A`、握把键或捏合呼出。手动接力等待时，旁边会显示「放行」。
- 全屋场景使用实体隔墙、封闭天花板和相通的门洞。跟随镜头在墙内留出安全距离，靠墙时菜单会向玩家收近。头显接近墙体边界时，画面逐渐淡出。选择「回主页」可返回虚拟大厅。
- 「万牌潮汐」用玻璃球发车，「星轨宅邸」用摆锤起跑。四间房的接力还会用到短坡弹珠、摆锤和木制推块。启动前可以选「改手动」，等长廊骨牌抵达，再按「放行」开启对应房间。已开始的路线停住时，机关会向停点补推一次。如仍停住，可用「从停点续推」。完成后可以「再跑一次」。
- 选「多米诺连锁」，看向桌上的候选槽位补入黄牌，再瞄准车身推车。22 块骨牌沿弯道依次传力，最后一块碰铃。摆偏时用「再试一次」，完成后用「切换路线」反向推车并挑战另一个缺口。分色、弯道和留空位参考多米诺艺术家 Lily Hevesh 的搭建教程。[Hevesh5 搭建教程](https://www.hevesh5.com/tutorials)
- 选「四项挑战」串玩四关。推车穿过两条桌面标线，陀螺保持直立旋转两秒，悠悠球空转后收回两次，最后复原两步打乱的魔方。每关可以「重摆」重试或「退出」回到自由玩。四关结束显示本轮用时和本机纪录。
- 自由玩时直接注视桌上的玩具。车可以「推车」「掉头」或「结束」。过门关的「轻推」力度较小。悠悠球先「甩出」，空转后「收球」，也能「遛狗」让轮缘触地。陀螺用「旋转」搓柄，魔方用「换面」「左转」「右转」或「打乱」。
- 「放回桌上」把玩具摆回桌面。归还魔方时保留颜色进度。
- 可以直接瞄准车、手里的陀螺、悠悠球或魔方的某一面。确认即可推车、搓柄、甩收或拨动所看的那一层。

使用手柄时，白点瞄准玩具或操作卡，按右握把或右手柄 `A` 确认。拿住玩具后，在卡片控制区外再按一次可松手，玩具继承手的移动和转动。右手柄 `B` 重摆当前玩具或重试本关。有手部追踪时，手可以靠近玩具捏取，或用捏合确认所瞄准的目标。[PICO 输入映射](https://developer.picoxr.com/document/unreal/input-mappings/)

| 玩具 | 操作 |
| --- | --- |
| 悠悠球 | 用右握把键拿起，绳环套在右手中指上。掌心朝上准备下甩，扣住右扳机，向下甩手时松开扳机。等球在绳尾空转，转为掌心朝下，快速提手再停下可让球回卷。也可以慢慢放低手，让轮缘轻触地面，体验「遛狗」。[YoYoExpert 的下甩和接球示范](https://yoyoexpert.com/pages/006-basic-yo-yo-sleeper-classic) · [中指绳环](https://yoyotricks.com/yoyo-tricks/replacing-the-string/723/) · [Duncan 遛狗](https://duncantoys.com/pages/scout-contest) |
| 指捻陀螺 | 用拇指和食指夹柄，把尖端朝下放近桌面，快速搓动后张开指尖。用手柄时，扣住右扳机，绕柄快速转手并松开扳机。松手时的转速和倾斜决定陀螺能否立稳。[Vashon Island Toy Company 的指捻示范](https://vashonislandtoys.com/pages/how-to-spin) |
| 玩具车 | 可以用食指轻压车顶慢推，也可以从保险杠推送。接触位置、方向和力度会影响车的走向，车轮靠接触和惯性滚动。[Mattel 的推行玩具车](https://shop.mattel.com/products/matchbox-online-20-pack-fgm48) |
| 三阶魔方 | 右手托住，左手食指沿外层边缘拨动。也可以用左扳机夹住某面边缘，沿这一面拧动。单层会随手指转动，松手后停在 90° 卡位或回到原位。[Rubik’s 官方指法](https://rubiks.com/solve-guide) · [J Perm 指法示范](https://www.jperm.net/3x3/fingertricks) |

有可用手指关节时，半透明手使用 PICO SDK 的骨骼追踪。手柄模式显示根据握持姿态定位的半透明手。模拟器若为左右手返回同一个占位位置，游戏会用视野两侧的模拟握持位置。`CHILDLIKE HAND JOINTS TRACKED` 和 `CHILDLIKE HAND MODEL` 分别记录关节追踪和握持姿态的启用。[PICO Unreal 手部追踪](https://developer.picoxr.com/document/unreal-openxr/hand-tracking/)

### 自由搭建

- 从首页选「自由搭建」。房间和长廊都能摆放，骨牌最多 16,000 块。瞄准床面、桌面、柜面、搁板、地面或木板时，会显示放置预览。材料菜单显示用量，「家具」中的矮凳、长凳和木柜也可以承托道具。
- 选「骨牌」即可连铺，先定起点，再定终点。让路线对准门洞，可用「选房间」跳到另一侧继续摆放。每段会自动分色，也可以选择「单块放置」。
- 木板可以用「旋转」和「调坡度」调整。玻璃球放到坡道上以后，返回「材料」选「试跑」，再瞄准球释放。也可以直接从第一块骨牌开始。「重摆」恢复试跑前的位置，「撤销」收回上一次摆放。
- 放置和撤销后自动保存布局。重开游戏进入「自由搭建」时，会恢复摆好的骨牌、器材和分组撤销记录。试跑停止后会显示倒下数量和用时，可再跑一次或继续搭建。

### 模拟器键盘试玩

启动 PICO Emulator 并安装新版 APK 后，在工程目录运行以下命令。

```bash
Scripts/workshop.sh sim-play emulator-5554
```

命令会重新启动游戏。把模拟器和终端并排，在终端内按键。用方向键移动视线，再用白点瞄准玩具。出现「终端按 E 拿取」后，在终端按 `E` 拿起或松手。空格模拟手部动作，`R` 重摆当前玩具。按 `Esc` 或 `Ctrl+C` 退出。

| 玩具 | 空格 | `G` |
| --- | --- | --- |
| 悠悠球 | 下甩并松开球。等球在绳尾空转后再按空格，上提回收。 | 空转时放低手，让轮缘轻触地面滚动。把视线再往下移可以看见滚动。 |
| 陀螺 | 把尖端移到桌面附近，捻柄并张开拇指和食指。 | |
| 玩具车 | 瞄准桌上的车时伸手推保险杠。拿着车时把它推回桌面再松手。 | 瞄准桌上的车时，用食指从车顶慢推。 |
| 魔方 | 拿住后用左手夹住一层转动。按 `X` 反向拧。 | 拿住后用左手食指沿顶层边缘拨动。 |

键盘模式提供模拟的头显和双手轨迹，玩具仍由相同的绳长、重力、惯性和接触逻辑计算。

## 本机预览和缓存

```bash
Scripts/workshop.sh build
Scripts/workshop.sh assets
Scripts/workshop.sh play
```

`assets` 在 Unreal 中生成木纹、PBR 材质、半透明手材质、原创反馈音效和 PICO Enhanced Input 映射。Mac 预览用 `1`–`4` 选择桌上玩具，空格提供可重复的示例动作。可用 `Scripts/workshop.sh smoke` 验证车轮滚动、悠悠球回卷和触地滚动、魔方拨层，以及错位断链和两条正确路线的撞铃。停止编辑器试玩后，也可以在 UE 控制台运行 `Childlike.SmokeTest`。成功标记为 `CHILDLIKE SMOKE PASSED`。

中文字体使用 Unreal 引擎附带的 Droid Sans Fallback 字形，随应用内置。修改中文文案后，可在 Mac 上运行 `Scripts/workshop.sh assets -ChildlikeChineseFont` 更新字形图集。

桌面和家具、工具间地板与墙面的颜色、法线和粗糙度贴图已随工程内置。材质图可用 `Scripts/workshop.sh assets -ChildlikeShowcaseAssets` 从内置贴图重建。玻璃球使用半透明边缘、高光和内部彩芯，适配 PICO 移动前向渲染。实拍贴图为 CC0 素材。[Wood Table 001](https://polyhaven.com/a/wood_table_001) · [Wood Floor](https://polyhaven.com/a/wood_floor) · [Plaster 001](https://ambientcg.com/view?id=Plaster001)

烟测覆盖三个全屋模板的物理撞铃、全屋手动接力、高处倒牌跟拍、床面和桌面放置、模板切换后的布局恢复，以及四间房同时摆满 16,000 块骨牌后的独立道具库存。还验证赛车完成三圈、24 项花式出绳与六项收球，以及魔方短拨、卡位和单步撤销。

`Childlike.SmokeTest Rendered` 开启 Metal 运行烟测，并生成独立游戏进程的内存报告。`Childlike.ProfileEditorStartup` 启动新编辑器进程，载入默认关卡并写出启动时的内存报告。Mac 编辑器启动脚本使用 `-nohighdpi`，项目启用了编辑器 VSync 和自动视口缩放。

UE 5.8 的派生数据图将可写 DDC 指向项目的 `DerivedDataCache/`。启动脚本将 Shader 编译工作目录放在 `Intermediate/Shaders/tmp/`，将 Unreal 本地用户数据、构建日志和 UBA 缓存放在项目的 `Saved/`。使用其他引擎安装路径时设置 `CHILDLIKE_UE_ROOT`。

## 连接 Unreal MCP

项目已启用 UE 5.8 自带的 Unreal MCP，以及编辑器、Slate 检查和自动化测试工具集。从本机终端启动编辑器时传入 `-ModelContextProtocolStartServer`。也可以在重启编辑器后，在其 Cmd 控制台运行 `ModelContextProtocol.StartServer 8000`。

```bash
Scripts/workshop.sh editor -ModelContextProtocolStartServer
```

在另一终端注册 Codex 客户端，然后重新打开 Codex 会话。服务器地址使用本机回环接口。

```bash
codex mcp add unreal-mcp --url http://127.0.0.1:8000/mcp
```

## 构建 Android OpenXR 包并部署

在 Mac 上安装带 Android 目标平台的 Unreal Engine 5.8.4，将 `CHILDLIKE_UE_ROOT` 设为引擎安装目录。从 PICO 开发者平台下载 PICO Unreal SDK 6.2.1，将 `PICO-Unreal-SDK-6.2.1-20261111.zip` 放到本工程的 `downloads/`。打包脚本会从 ZIP 导入 UE 5.8 的 `PICOOpenXR` 插件，Unreal 会生成 Android 打包需要的 Java 文件。[PICO Unreal SDK 下载](https://developer.picoxr.com/resources/?platform=unreal)

UE 5.8.4 需要 Android SDK 36 用于编译，另需 Build Tools 35.0.1、NDK 27.2.12479018、JDK 21 和 UE 的 Android 目标平台。应用的最低 API 为 29，目标 API 为 34。脚本会识别项目内的 `.tools/android-sdk/` 和 `.tools/jdk-21/Contents/Home/`。可用 `ANDROID_HOME`、`NDKROOT` 和 `JAVA_HOME` 指定其他安装位置。打包日志在 `Saved/AutomationTool/`，APK 位于 `Saved/PICO/Android_ASTC/ChildlikeFun-arm64.apk`。

```bash
Scripts/workshop.sh install-pico
Scripts/workshop.sh doctor
Scripts/workshop.sh assets
Scripts/workshop.sh package
Scripts/workshop.sh emulator
Scripts/workshop.sh deploy emulator-5554
```

部署时使用 `emulator` 命令实际列出的设备编号。进入游戏后低头查看桌面，验证每件玩具的瞄准提示、握把拿放和相应的手部动作。启动和交互日志包含 `CHILDLIKE BACKGROUND`、`CHILDLIKE FOCUS`、`CHILDLIKE PICKUP`、`CHILDLIKE CHAIN` 和 `CHILDLIKE TRIAL`。[PICO 模拟器功能](https://developer.picoxr.com/zh/document/spatial-toolkit/learn-about-pico-emulator/) · [部署命令](https://developer.picoxr.com/document/pico-cli/emulator-guide/)

`Scripts/workshop.sh package shipping` 生成用于评审的 Shipping 构建，输出在 `Saved/PICO/Review/Android_ASTC/`。本地构建使用当前 Android 开发签名。

## PICO 渲染配置

Android ASTC 包使用 ARM64、Vulkan、OpenXR 沉浸模式和 Mobile Multi-View。移动渲染采用前向着色、4× MSAA 和半精度，关闭 Mobile HDR、环境光遮蔽和可移动聚光灯阴影。PICO OpenXR 使用 SDK 的中档固定注视点渲染，实际启用取决于运行时和 Vulkan 驱动支持。[PICO Unreal SDK](https://developer.picoxr.com/resources/?platform=unreal) · [PICO OpenXR 快速开始](https://developer.picoxr.com/document/unreal-openxr/ue-openxr-quickstart/) · [PICO Tile Visualizer](https://developer.picoxr.com/document/unreal-openxr/tile-visualizer/)
