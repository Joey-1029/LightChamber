# LightChamber 光路迷城

计算机图形学三人课程项目，运行目标为 VirtualBox Ubuntu。
已完成光路算法、同学 A 的 OpenCV 交互界面，以及同学 B 的三关正式关卡与效果评估。

## Ubuntu 构建与运行

先检查 g++、cmake、pkg-config 以及 OpenCV 是否已安装。缺少工具时执行：

    sudo apt update
    sudo apt install build-essential cmake pkg-config libopencv-dev libx11-dev git

首次下载时运行以下命令。已解压源码包的同学可直接进入项目根目录，从创建 build 目录开始。下方的历史验证记录对应原仓库版本。

    git clone https://github.com/Joey-1029/LightChamber.git

    cd LightChamber
    mkdir -p build
    cd build
    cmake ..
    cmake --build . -- -j2
    ctest --output-on-failure
    ./light_maze_game

测试包含 optics_tests、levels_tests、game_integration 和 spectrum_tests。game_integration 检查三关初始状态与参考解，并用模拟帧时长和键鼠状态验证连续旋转、松键、微调、相切和切关。系统键态与窗口显示需要在桌面上验证。
静态示例运行 ./light_maze_demo，生成 reflection_demo.svg。
仅编译算法与关卡时，在 build 目录执行 cmake -DLIGHT_MAZE_BUILD_GAME=OFF ..。

## 三个关卡

| 关 | 目标 | 初始配置 | 参考正解 |
| --- | --- | --- | --- |
| 1 Mirror link | 一面镜面把水平光束转成竖直向下，点亮 R1 | 镜面 20 度 | 保持中点不动，按住 D 转至约 45 度后松开 |
| 2 Double bounce | 两面镜面折两次光路，点亮 R1 与 R2 | 镜面 25 度 / 60 度，水平光束被隔墙截断 | 两面镜面均 45 度，右行、下行、再右行 |
| 3 Glass slab | 固定矩形玻璃块（n=1.52，倾角 40 度）后的折射，点亮 R1 | 镜面 55 度 | 镜面 45 度，出射光平行向左偏移 25.7 px |

可动镜面可以拖动平移或绕中点连续旋转。参考角度不限制玩家的解法，实际命中取决于光路线段与接收器闭圆盘是否相交。第一关保持中点不动时，命中区间为 45° ± asin(15/200)/2，约为 42.8494° 至 47.1506°。两端相切也算命中。沿玻璃外边或只擦过顶点的光线不切换介质。
关卡数据、参考正解与求值入口都在 src/levels.cpp，`--check` 与 levels_tests 会验证初始未通关、正解全部点亮。

## 出图与取数

    ./light_maze_lab ../docs/figures

生成 docs/figures 下的对比图与 CSV：

- level_1.svg 至 level_3.svg：三关初始光路与参考正解光路对比
- angle_sweep.svg：第 1 关镜面角度 35 至 55 度扫描
- incidence_fan.svg：同一入射点、入射角 20/30/40/50 度进入 n=1.52 玻璃平板
- snell_curve.svg：折射角与入射角曲线，标出玻璃射向空气的临界角 41.1 度
- index_sweep.svg：第 3 关正解光路在不同折射率下的出射位置对比
- *.csv：上述扫描的原始数值，可直接用于报告

该工具只依赖 optics 与 levels，不需要 OpenCV，Windows 与 Ubuntu 都能编译。

## 操作

- 左键选中镜面并拖动。
- 按住 A 逆时针转动，按住 D 顺时针转动，松开即停。正常速度 18°/秒，按住 Shift 微调为 2°/秒。同时按住 A 和 D 时暂停转动。
- 选中镜面后状态栏显示当前角度，显示保留两位小数，求值使用实际角度。Ubuntu 课程虚拟机请使用 X11 桌面，启用游戏时需要 libx11-dev。
- R 重置当前关卡。
- H 切换法线、入射与出射方向标注。
- 通关后 Enter/N 进入下一关，Esc 退出。
- 玻璃块固定，由关卡配置提供，交互中不可移动。

## 分工与代码位置

- 周湛蓝负责 src/optics.hpp、src/optics.cpp、tests/optics_tests.cpp，以及编译整合。
- 同学 A 负责 src/light_maze_ui.hpp、src/light_maze_ui.cpp 与 src/game.cpp 的交互接入。
- 同学 B 负责 src/levels.hpp、src/levels.cpp（三关配置与正解）、tests/levels_tests.cpp、tools/level_lab.cpp 与 docs/figures 的对比图。
- docs 中保留分工文档、A 同学的报告与接入说明、B 同学的报告与接入说明。

接口说明见 optics.hpp、light_maze_ui.hpp 与 levels.hpp。
坐标 x 向右、y 向下。镜面使用线段，玻璃使用闭合多边形边界。
玻璃块互不重叠、不嵌套，同块玻璃所有边共享非负 objectId 与折射率。
光源从空气中出发，接收器为非吸收式圆形探测器。

## GitHub 协作

每天开始工作前，在仓库根目录运行 git pull --ff-only。
每位成员为自己的任务新建分支，例如：

    git switch -c feature/levels
    # 修改文件并完成本地编译检查
    git add src/levels.cpp src/levels.hpp tools tests CMakeLists.txt README.md docs
    git commit -m "Add three puzzle levels and comparison figures"
    git push -u origin feature/levels

随后在 GitHub 创建 Pull Request，合入 main 后其他成员再拉取。
优先分别修改自己负责的文件。game.cpp 是接入文件，修改前在小组内沟通。
不提交 build 目录、可执行文件、虚拟机磁盘及本机路径配置。

## 验证记录

此次整合时确认 A 包中的算法源码、原算法测试和静态入口与组长原版完全一致。
宿主机 MinGW C++14 的算法检查通过，静态示例可点亮接收器。
交互适配器 --check 也在不启动窗口的独立检查中通过。
2026年12月3日，组长在课程Ubuntu虚拟机完成四项测试，并实际验证三关、键鼠交互、光谱模式与自动循环，已提供截图及运行反馈。

关卡部分由 B 同学交付：三关初始配置、参考正解、levels_tests 全部检查通过，level_lab 在宿主机生成对比图与数据表。

A 同学交付说明记录 Ubuntu 18.04、g++ 7.5、CMake 3.10.2、OpenCV 3.2.0 上的测试通过情况，该记录由 A 同学提供。
B 同学的编译与检查记录见 docs/同学B报告与接入说明.md。
最终报告中的验证结论应以小组实际运行记录为准。

## 色散与分光扩展

按 C 在普通模式和光谱模式间切换。光谱模式将白光采样为 650、550、450 nm 三个波长，
折射率采用以 550 nm 为基准的 Cauchy 模型，色散系数为演示参数 0.012 μm²。
不同波长独立计算路径。玻璃每个交界面按非偏振菲涅耳公式生成反射和透射支路，
全反射时能量全部进入反射支路。绘制按颜色叠加，重合光束呈白色。
接收器由能量至少为 0.05 的任一光谱支路触发，仍采用光路线段与圆盘的几何判定。
这是三波长几何光学近似，暂未包含连续光谱、偏振、干涉和吸收。
每波长最多处理 2048 个支路，深度上限32，能量低于0.005时终止。
第三关固定玻璃平板可观察色散导致的出射位置差异及界面分光。
H 的方向标注仍显示原单光路参考方向，光谱模式的支路以彩线显示。

通关保持3秒后自动切下一关，最后一关回到第一关。N/Enter 可立即前进。
R 重置会取消切关计时。切关恢复下一关初始配置，光谱模式需重新按 C 开启。

新增 spectrum_tests 检查色散顺序、分光支路、界面能量守恒和计算数量。
原算法、三关与无窗口入口检查已在宿主机通过。
2026年12月8日，组长对ad9eaae版本在课程Ubuntu虚拟机重新编译，四项测试全部通过，并确认三关通关、色散分光和自动循环正常。

## 最终交付材料

排版检查后的报告、含视频和项目地址的PPT、逐页演讲稿及运行说明集中在 [deliverables](deliverables/README.md)。
Word和PPTX请下载后查看，PPT视频使用已验证的Microsoft PowerPoint播放。
验收前报告通过WPS排版检查，本次更新实机截图。

## 版本对应说明

18f842e 为小组在Ubuntu验证的功能基线；b0d10e0 为后续交付材料提交。两者的核心源码一致。ad9eaae统一视频说明，并为通关增加追踪上限条件，已由组长在Ubuntu复核通过。源码版本由最终压缩包内 VERSION.txt 记录，文档无需将后续材料提交误称为原实机测试版本。


## 验收后整合记录

刘欣在 student-a/continuous-rotation 的 ce03b9e 提交已整合。按住A/D连续旋转18°/秒，Shift微调2°/秒，松开即停；相切命中，玻璃沿边与擦顶点不误切换介质。Linux窗口新增libx11-dev依赖并使用X11桌面。
本轮Windows/MinGW重新编译执行optics_tests、levels_tests、spectrum_tests全部通过；Ubuntu已在build-continuous重新编译，四项测试全部通过。实机记录覆盖三关通关、角度显示、光谱模式和末关循环。原四项Ubuntu通过记录对应验收前ad9eaae。Demo.mp4保留验收时画面，操作方式以新版Run_Guide为准。

实机验证截图见 docs/ubuntu-validation。
