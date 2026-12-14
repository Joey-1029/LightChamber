#pragma once

// 关卡与效果评估模块（同学 B）。
// 负责三关的初始配置、参考正解、以及把 UI 关卡转换成 optics::Scene 的求值入口。
// 画布坐标 x 向右、y 向下，单位像素；旋转角度以度书写，内部转弧度。

#include <cstddef>
#include <string>
#include <vector>

#include "light_maze_ui.hpp"
#include "optics.hpp"

namespace levels {

// 一面可动镜面在某一关卡中的目标位姿。surface 为该关卡 surfaces 的下标。
// surface 指向关卡表面数组，center 与 degrees 描述同一面镜子的参考姿态。
struct MirrorPose {
    std::size_t surface;
    light_maze_ui::Point center;
    double degrees;
};

// 一关的参考正解，只描述可动镜面，长度沿用关卡初始数据。
// 一套参考解可包含多面镜子的姿态。测试和绘图使用相同的解数据。
struct Solution {
    std::string name;
    std::vector<MirrorPose> mirrors;
};

// 三关初始配置，顺序即游戏推进顺序，下标与 solutions() 一一对应。
std::vector<light_maze_ui::Level> build();

// 三关的参考正解。
std::vector<Solution> solutions();

// 关卡转换与求值：把 UI 关卡转成 optics::Scene，再调用 optics::trace。
// toScene 转换几何，evaluate 执行追踪和探测，allIlluminated 汇总目标状态。
optics::Scene toScene(const light_maze_ui::Level& level);
light_maze_ui::TraceView evaluate(const light_maze_ui::Level& level);
bool allIlluminated(const light_maze_ui::TraceView& view);

// 把正解写进关卡副本（保留镜面长度，只改中点与角度），用于验收与出图。
light_maze_ui::Level solved(const light_maze_ui::Level& level, const Solution& solution);

// 以中点和长度为基准构造一面镜面，供关卡数据与参数扫描共用。
// 角度以度为单位，镜面以中心与全长构造，玻璃接口使用半长与半厚。
light_maze_ui::Surface makeMirror(light_maze_ui::Point center, double length, double degrees);

// 以中心、半长、半厚、倾角构造矩形玻璃块的闭合四条边，四条边共享 objectId 与折射率。
std::vector<light_maze_ui::Surface> makeGlass(light_maze_ui::Point center, double halfLength,
                                              double halfThickness, double degrees,
                                              int objectId, double index);

// 参数扫描用：只改某面可动镜面的角度，保留中点与长度。
light_maze_ui::Level withMirrorAngle(const light_maze_ui::Level& level, std::size_t surface,
                                     double degrees);

// 参数扫描用：只改某块玻璃的折射率。
light_maze_ui::Level withGlassIndex(const light_maze_ui::Level& level, int objectId, double index);

}  // namespace levels
