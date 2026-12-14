# 构建描述。光学库和关卡库可用于无窗口测试，交互程序单独链接 OpenCV。
cmake_minimum_required(VERSION 3.5)
project(LightMaze LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# optics 是多个程序共用的光学核心。公开 src 头文件路径供依赖目标使用。
add_library(optics src/optics.cpp)
target_include_directories(optics PUBLIC src)
# 独立示例与核心算法测试都直接链接 optics。
add_executable(light_maze_demo src/main.cpp)
target_link_libraries(light_maze_demo optics)
enable_testing()
add_executable(optics_tests tests/optics_tests.cpp)
target_link_libraries(optics_tests optics)
add_test(NAME optics_tests COMMAND optics_tests)

# 关卡与效果评估模块（同学 B）：三关数据、参考正解与求值入口
# levels 为关卡配置、参考解与界面求值提供统一入口，供游戏、工具和测试共用。
add_library(levels src/levels.cpp)
target_link_libraries(levels PUBLIC optics)
add_executable(levels_tests tests/levels_tests.cpp)
target_link_libraries(levels_tests PRIVATE levels)
add_test(NAME levels_tests COMMAND levels_tests)

# 出图与取数工具：生成三关对比图、角度与折射率对比图、CSV 数据表
# 离线实验工具只需要关卡库，即使关闭窗口程序也可构建。
add_executable(light_maze_lab tools/level_lab.cpp)
target_link_libraries(light_maze_lab PRIVATE levels)

# 通过选项控制窗口目标。无 OpenCV 环境可关闭该选项并构建算法及离线工具。
option(LIGHT_MAZE_BUILD_GAME "Build the OpenCV game interface" ON)
# 只在构建游戏时查找 OpenCV，同时注册使用 --check 的游戏集成检查。
if(LIGHT_MAZE_BUILD_GAME)
    find_package(OpenCV REQUIRED COMPONENTS core imgproc highgui)
    add_executable(light_maze_game src/game.cpp src/light_maze_ui.cpp)
    target_include_directories(light_maze_game PRIVATE ${OpenCV_INCLUDE_DIRS})
    target_link_libraries(light_maze_game PRIVATE optics levels ${OpenCV_LIBS})
    # HighGUI 的 waitKey 只报告按下事件。窗口内长按/松开由系统键态补充，算法和离线工具不依赖窗口库。
    if(WIN32)
        target_link_libraries(light_maze_game PRIVATE user32)
    elseif(APPLE)
        find_library(APPLICATION_SERVICES ApplicationServices REQUIRED)
        target_link_libraries(light_maze_game PRIVATE ${APPLICATION_SERVICES})
    else()
        find_package(X11 REQUIRED)
        target_include_directories(light_maze_game PRIVATE ${X11_INCLUDE_DIR})
        target_link_libraries(light_maze_game PRIVATE ${X11_X11_LIB})
    endif()
    add_test(NAME game_integration COMMAND light_maze_game --check)
endif()

# 光谱测试通过核心库直接检查波长、分光能量和追踪边界。
add_executable(spectrum_tests tests/spectrum_tests.cpp)
target_link_libraries(spectrum_tests PRIVATE optics)
add_test(NAME spectrum_tests COMMAND spectrum_tests)
