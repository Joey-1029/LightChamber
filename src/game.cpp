#include "levels.hpp"
#include "light_maze_ui.hpp"

#include <cstddef>
#include <iostream>
#include <string>
#include <vector>

namespace {

bool cleared(const light_maze_ui::Level& level, const levels::Solution& solution) {
    const auto view = levels::evaluate(levels::solved(level, solution));
    return !view.reachedLimit && levels::allIlluminated(view);
}

// 无窗口自检：三关必须在初始状态未通关、写入参考正解后全部接收器点亮。
int check() {
    const auto rounds = levels::build();
    const auto solutions = levels::solutions();
    if (rounds.size() != solutions.size()) {
        std::cout << "level and solution count mismatch\n";
        return 1;
    }
    int failures = 0;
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
    std::cout << (failures == 0 ? "levels check passed\n" : "levels check failed\n");
    return failures == 0 ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    const auto rounds = levels::build();
    if (argc == 2 && std::string(argv[1]) == "--check") return check();
    if (argc > 1) {
        std::cerr << "usage: light_maze_game [--check]\n";
        return 1;
    }
    light_maze_ui::run(rounds, levels::evaluate, 1000, 600);
    return 0;
}
