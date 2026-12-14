// 游戏可执行入口。正常运行创建交互窗口，--check 在终端核对关卡配置和参考解。
#include "levels.hpp"
#include "light_maze_ui.hpp"

#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

namespace {

// 应用参考解后复用正式求值入口，确认接收器全亮且追踪未触及段数上限。
bool cleared(const light_maze_ui::Level& level, const levels::Solution& solution) {
    const auto view = levels::evaluate(levels::solved(level, solution));
    return !view.reachedLimit && levels::allIlluminated(view);
}

// 无窗口自检：三关必须在初始状态未通关、写入参考正解后全部接收器点亮。
// 首先检查关卡和参考解的数量，再分别检查初始未通关与参考姿态可以通关。
int check() {
    const auto rounds = levels::build();
    const auto solutions = levels::solutions();
    if (rounds.size() != solutions.size()) {
        std::cout << "level and solution count mismatch\n";
        return 1;
    }
    int failures = 0;
    // 按同一索引配对关卡和参考解，并输出线段数量等诊断信息。
    for (std::size_t i = 0; i < rounds.size(); ++i) {
        const auto start = levels::evaluate(rounds[i]);
        if (levels::allIlluminated(start)) {
            std::cout << "level " << i + 1 << " already cleared at start\n";
            ++failures;
        }
        if (!cleared(rounds[i], solutions[i])) {
            std::cout << "level " << i + 1 << " reference solution does not clear\n";
            ++failures;
        }
        std::cout << "level " << i + 1 << "  " << rounds[i].name
                  << "  receivers=" << rounds[i].receivers.size()
                  << "  initial_segments=" << start.segments.size()
                  << "  solved_segments="
                  << levels::evaluate(levels::solved(rounds[i], solutions[i])).segments.size()
                  << "  movable=" << rounds[i].movableMirrors.size() << "\n";
    }
    if (light_maze_ui::checkInteraction(rounds, levels::evaluate)) {
        std::cout << "continuous rotation and interaction checks passed\n";
    } else {
        std::cout << "interaction check failed\n";
        ++failures;
    }
    std::cout << (failures == 0 ? "levels check passed\n" : "levels check failed\n");
    return failures == 0 ? 0 : 1;
}

}  // namespace

// 命令行只接受无参数的游戏模式或 --check 检查模式。
int main(int argc, char** argv) {
    const auto rounds = levels::build();
    // 检查模式在创建 HighGUI 窗口之前返回，便于 CTest 在没有图形桌面时运行。
    if (argc == 2 && std::string(argv[1]) == "--check") return check();
    if (argc > 1) {
        std::cerr << "usage: light_maze_game [--check]\n";
        return 1;
    }
    light_maze_ui::run(rounds, levels::evaluate, 1000, 600);
    return 0;
}
