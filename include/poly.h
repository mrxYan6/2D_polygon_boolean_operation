#pragma once

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <iomanip>
#include <vector>

#include <geometry.h>

// Polygon represented as a list of loops; each loop can describe an outer boundary
// or a hole depending on winding/order. Extends std::vector for convenient indexing.
struct Loop : public std::vector<Pd> {
    using Base = std::vector<Pd>;
    using Base::Base;

    bool is_clockwise = false;

    Loop() = default;

    explicit Loop(Base pts) : Base(std::move(pts)) { update_orientation(); }

    void update_orientation() {
        const std::size_t n = this->size();
        if (n < 3) {
            is_clockwise = false;
            return;
        }
        db area = 0.0;
        for (std::size_t i = 0; i < n; ++i) {
            const Pd &p1 = (*this)[i];
            const Pd &p2 = (*this)[(i + 1) % n];
            area += (p2.x - p1.x) * (p2.y + p1.y);
        }
        is_clockwise = area < 0;
    }
};

struct Poly {
    std::vector<Loop> loops;

    std::pair<Pd, Pd> bbox;

    void get_bbox() {
        if (loops.empty() || loops[0].empty()) {
            throw std::runtime_error("Cannot compute bounding box of an empty polygon.");
        }
        double minX = loops[0][0].x, maxX = loops[0][0].x;
        double minY = loops[0][0].y, maxY = loops[0][0].y;

        for (const auto& loop : loops) {
            for (const auto& pt : loop) {
                if (pt.x < minX) minX = pt.x;
                if (pt.x > maxX) maxX = pt.x;
                if (pt.y < minY) minY = pt.y;
                if (pt.y > maxY) maxY = pt.y;
            }
        }
        bbox = {Pd{minX, minY}, Pd{maxX, maxY}};
    }

    Poly() = default;

    bool check_valid() const {
    }

    explicit Poly(const std::string &filename) {
        std::ifstream file(filename);
        if (!file) {
            throw std::runtime_error("无法打开文件: " + filename);
        }

        auto trim = [](std::string &s) {
            size_t i = 0, j = s.size();
            while (i < j && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
            while (j > i && std::isspace(static_cast<unsigned char>(s[j - 1]))) --j;
            s = s.substr(i, j - i);
        };

        auto finish_loop = [&](std::vector<Pd> &pts, int last_line_no) {
            if (pts.empty()) {
                throw std::runtime_error("第 " + std::to_string(last_line_no) + " 行：空的 loop。");
            }
            if (pts.size() < 3) {
                throw std::runtime_error("到第 " + std::to_string(last_line_no) + " 行结束时，某个 loop 顶点数少于 3。");
            }
            loops.emplace_back(Loop(std::move(pts)));
            pts = {};
        };

        std::string line;
        int lineno = 0;
        bool in_loop = false;
        std::vector<Pd> current;

        while (std::getline(file, line)) {
            ++lineno;
            trim(line);
            if (line.empty()) continue;

            if (line.rfind("#loop", 0) == 0) { // starts with "#loop"
                if (in_loop) {
                    finish_loop(current, lineno - 1);
                }
                in_loop = true;
                current.clear();
                continue;
            }

            if (!in_loop) {
                throw std::runtime_error("第 " + std::to_string(lineno) + " 行：在未遇到 '#loop' 之前出现了坐标数据。");
            }

            std::istringstream iss(line);
            double x, y;
            if (!(iss >> x >> y)) {
                throw std::runtime_error("第 " + std::to_string(lineno) + " 行：坐标行应为两列浮点数，例如 '0.3 0.7'。");
            }
            current.push_back(Pd{x, y});
        }

        if (in_loop) {
            finish_loop(current, lineno);
        }

        if (loops.empty()) {
            throw std::runtime_error("文件中未找到任何 '#loop'。");
        }
        
        get_bbox();

        check_valid();
    }

};
