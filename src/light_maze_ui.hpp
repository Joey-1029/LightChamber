// 界面与关卡模块共享的场景、绘制结果和求值接口，便于求值与窗口解耦。
#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace light_maze_ui {

// 使用二维屏幕坐标，x 向右，y 向下，运算阶段保留浮点精度。
struct Point { double x, y; };
enum class Material { Wall, Mirror, Glass };
// a、b 是端点。objectId 和 index 供玻璃材质的求值使用。
struct Surface { Point a, b; Material material; int objectId; double index; };
struct Receiver { Point center; double radius; };
struct Ray { Point origin, direction; };

// 关卡数据包含源射线、场景表面、接收器与允许玩家操作的镜面索引。
struct Level {
    std::string name;
    std::vector<Surface> surfaces;
    Ray source;
    std::vector<Receiver> receivers;
    std::vector<std::size_t> movableMirrors;
    // 运行时光谱模式选项，关卡重置时随模板一起恢复。
    bool spectrum=false;
};

// 波长为零表示普通光路。光谱线段另外记录波长与相对能量。
struct Segment { Point a, b; double wavelength=0; double energy=1; };
// hit 是交点，三个向量供原理模式绘制法线与入射、出射箭头。
struct Interaction { Point hit, normal, incoming, outgoing; };
// 求值回调返回的绘制数据。illuminated 的顺序必须与关卡接收器一致。
struct TraceView {
    std::vector<Segment> segments;
    std::vector<Interaction> interactions;
    std::vector<bool> illuminated;
    bool reachedLimit = false;
};

// 界面只依赖这个回调类型。调用者决定怎样将关卡几何转换成光路。
using Evaluate = std::function<TraceView(const Level&)>;
// 无窗口检查正式三关的交互状态。使用模拟的按键状态和帧时长，无需等待或访问系统键盘。
bool checkInteraction(const std::vector<Level>& levels, Evaluate evaluate);
// 启动窗口并阻塞到退出。宽高只描述可操作画布，状态栏由界面另行绘制。
void run(const std::vector<Level>& levels, Evaluate evaluate, int width = 960, int height = 640);

}
