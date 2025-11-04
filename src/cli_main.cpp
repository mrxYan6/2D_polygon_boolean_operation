// cli_main.cpp — 命令行布尔运算入口（不依赖 GUI）
// 用法：geom_bool_cli <A.txt> <B.txt> <output_prefix>

#include <iostream>
#include <string>
#include <chrono>

#include "poly.h"
#include "geometry.h"
#include "boolean_ops.h"
#include "utils.h"
// 如果你把 I/O 放在 geometry.cpp 或 io_utils.cpp 里，请确保这里能找到：
// bool read_poly_from_file(Poly& out, const std::string& path, std::string* err);
// bool write_poly_to_file(const Poly& poly, const std::string& path, std::string* err);

static void die_usage(const char* argv0) {
    std::cerr << "用法: " << argv0 << " <A.txt> <B.txt> <output_prefix>\n"
              << "示例: " << argv0 << " cases/A.txt cases/B.txt out/result\n"
              << "将生成: out/result_union.txt, out/result_intersect.txt, out/result_diff_ab.txt\n";
}

static bool read_or_fail(const std::string& path, Poly& P, const char* tag) {
    std::string err;
    if (!read_poly_from_file(P, path, &err)) {
        std::cerr << "[错误] 读取" << tag << "失败: " << path << "  详情: " << err << "\n";
        return false;
    }
    if (P.loops.empty()) {
        std::cerr << "[错误] " << tag << " 中没有有效环: " << path << "\n";
        return false;
    }
    return true;
}

static bool write_or_fail(const std::string& path, const Poly& P, const char* tag) {
    std::string err;
    if (!write_poly_to_file(P, path, &err)) {
        std::cerr << "[错误] 写出" << tag << "失败: " << path << "  详情: " << err << "\n";
        return false;
    }
    std::cerr << "[OK] 已写出 " << tag << ": " << path << "\n";
    return true;
}

int main(int argc, char** argv) {
    if (argc != 4) {
        die_usage(argv[0]);
        return 1;
    }
    const std::string pathA = argv[1];
    const std::string pathB = argv[2];
    const std::string outPrefix = argv[3];

    Poly A, B;
    if (!read_or_fail(pathA, A, "多边形A")) return 2;
    if (!read_or_fail(pathB, B, "多边形B")) return 3;

    auto t0 = std::chrono::steady_clock::now();

    // 运算
    Poly U = poly_union(A, B);
    Poly I = poly_intersect(A, B);
    Poly D = poly_difference(A, B);
    // 如需 B−A：
    Poly DBA = poly_difference(B, A);

    auto t1 = std::chrono::steady_clock::now();
    double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();

    // 写结果
    const std::string outU   = outPrefix + "_union.txt";
    const std::string outI   = outPrefix + "_intersect.txt";
    const std::string outDAB = outPrefix + "_diff_ab.txt";
    const std::string outDBA = outPrefix + "_diff_ba.txt";

    bool ok = true;
    ok &= write_or_fail(outU,   U, "并集 A U B");
    ok &= write_or_fail(outI,   I, "交集 A ∩ B");
    ok &= write_or_fail(outDAB, D, "差集 A - B");
    ok &= write_or_fail(outDBA, DBA, "差集 B - A");

    std::cerr << "[信息] 计算时间: " << ms << " ms\n";
    return ok ? 0 : 4;
}
