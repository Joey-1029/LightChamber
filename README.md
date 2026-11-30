# LightChamber 光路迷城

计算机图形学三人课程项目，运行目标为 VirtualBox Ubuntu。
当前已整合光路算法与同学 A 的 OpenCV 交互界面，包含一个镜面反射示例关卡。

## Ubuntu 构建与运行

先检查 g++、cmake、pkg-config 以及 OpenCV 是否已安装。缺少工具时执行：

    sudo apt update
    sudo apt install build-essential cmake pkg-config libopencv-dev git

首次下载：

    git clone https://github.com/Joey-1029/LightChamber.git
    cd LightChamber
    mkdir -p build
    cd build
    cmake ..
    cmake --build . -- -j2
    ctest --output-on-failure
    ./light_maze_game

静态示例运行 ./light_maze_demo，生成 reflection_demo.svg。
仅编译算法时，在 build 目录执行 cmake -DLIGHT_MAZE_BUILD_GAME=OFF ..。

## 操作

- 左键选中镜面并拖动。
- A/D 每次旋转 5 度。
- R 重置当前关卡。
- H 切换法线、入射与出射方向标注。
- 通关后 Enter/N 进入下一关，Esc 退出。
- 当前只有一个示例关卡，正式三关由 B 同学接入。

## 分工与代码位置

- 周湛蓝负责 src/optics.hpp、src/optics.cpp、tests/optics_tests.cpp，以及编译整合。
- 同学 A 负责 src/light_maze_ui.hpp、src/light_maze_ui.cpp 与 src/game.cpp 的交互接入。
- 同学 B 负责正式关卡及正确解配置，现阶段从 src/game.cpp 的 demonstrationLevels() 接入。
- docs 中保留分工文档及 A 同学提交的报告与接入说明。

接口说明见 optics.hpp 和 light_maze_ui.hpp。
坐标 x 向右、y 向下。镜面使用线段，玻璃使用闭合多边形边界。
玻璃块互不重叠、不嵌套，同块玻璃所有边共享非负 objectId 与折射率。
光源从空气中出发，接收器为非吸收式圆形探测器。
当前交互只允许移动镜面，玻璃由关卡固定配置。

## GitHub 协作

每天开始工作前，在仓库根目录运行 git pull --ff-only。
每位成员为自己的任务新建分支，例如：

    git switch -c feature/levels
    # 修改文件并完成本地编译检查
    git add src/game.cpp
    git commit -m "Add puzzle levels"
    git push -u origin feature/levels

随后在 GitHub 创建 Pull Request，合入 main 后其他成员再拉取。
优先分别修改自己负责的文件。game.cpp 是接入文件，修改前在小组内沟通。
不提交 build 目录、可执行文件、虚拟机磁盘及本机路径配置。

## 验证记录

此次整合时确认 A 包中的算法源码、原算法测试和静态入口与组长原版完全一致。
宿主机 MinGW C++14 的算法检查通过，静态示例可点亮接收器。
交互适配器 --check 也在不启动窗口的独立检查中通过。
本次未在 Ubuntu/OpenCV 实机运行完整窗口，键鼠操作仍需实机复核。

A 同学交付说明记录 Ubuntu 18.04、g++ 7.5、CMake 3.10.2、OpenCV 3.2.0 上的测试通过情况，该记录由 A 同学提供。
最终报告中的验证结论应以小组实际运行记录为准。
