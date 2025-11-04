#include <bits/stdc++.h>
#include <geometry.h>
#include <poly.h>
#include <boolean_ops.h>

int main () {
    std::string f1, f2;
    
    // std::cin >> f1 >> f2;
    f1 = "case/01/01.txt";
    f2 = "case/01/02.txt";

    Poly poly1(f1), poly2(f2);

    auto result = poly_intersect(poly1, poly2);
    
    // show results
    std::cout << result.loops.size() << " loops in result.\n";
    for (const auto &loop : result.loops) {
        std::cout << "#loop\n";
        for (const auto &p : loop) {
            std::cout << p.x << " " << p.y << "\n";
        }
        std::cout << (loop.is_clockwise ? "# orientation: clockwise\n" : "# orientation: counter-clockwise\n");
    }
}
