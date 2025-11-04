// #include <boolean_ops.h>

// #include <QPainterPath>
// #include <QPolygonF>
// #include <QRectF>
// #include <QTransform>
// #include <cmath>


// //main idea: 先把所有的相交处理完毕，把A和B处理成相交于端点的新多边形。
// // 然后对于每个新的边，使用中点判断其所属，属于A或者属于B，对于重复边，直接根据朝向判断是否保留。



// Poly poly_union(const Poly &a, const Poly &b) {
//     Poly result;

//     return result;
// }

// Poly poly_difference(const Poly &a, const Poly &b) {
//     Poly result;
//     return result;
// }

// Poly poly_intersect(const Poly &a, const Poly &b) {
//     Poly result;
//     return result;
// }
#include <boolean_ops.h>
#include <geometry.h>
#include <QPainterPath>
#include <QPolygonF>
#include <QVector>
#include <QTransform>

// 把 Poly 转成 QPainterPath（OddEven 规则，与 GUI 一致）
static QPainterPath poly_to_path(const Poly& p) {
    QPainterPath path;
    path.setFillRule(Qt::OddEvenFill);

    for (const auto& loop : p.loops) {
        if (loop.size() < 3) continue;

        QPolygonF poly;
        poly.reserve(static_cast<int>(loop.size()) + 1);
        for (const auto& pt : loop) {
            poly.push_back(QPointF(pt.x, pt.y));
        }
        // 若首尾未闭合，可选择补首点；QPainterPath::addPolygon 本身会封闭多边形
        // poly.push_back(QPointF(loop.front().x, loop.front().y));

        path.addPolygon(poly);
    }
    return path;
}

// 把 QPainterPath 的填充区域拆成若干填充多边形，转回 Poly
static Poly path_to_poly(const QPainterPath& path) {
    Poly res;
    // toFillPolygons: 用当前 fill rule（OddEven）把图形分解成若干简单多边形
    QVector<QPolygonF> fillPolys = path.toFillPolygons();

    res.loops.reserve(static_cast<size_t>(fillPolys.size()));
    for (const QPolygonF& qp : fillPolys) {
        Loop loop;
        loop.reserve(static_cast<size_t>(qp.size()));

        for (const QPointF& qpt : qp) {
            loop.push_back(Pd{ qpt.x(), qpt.y() });
        }
        // 某些平台下 toFillPolygons 返回的 polygon 已经首尾闭合（首点==尾点）
        if (!loop.empty()) {
            const auto& a = loop.front();
            const auto& b = loop.back();
            if (sgn(a.x - b.x) == 0 && sgn(a.y - b.y) == 0) {
                loop.pop_back();
            }
        }
        if (loop.size() >= 3) {
            res.loops.push_back(std::move(loop));
        }
    }

    res.get_bbox();
    return res;
}
Poly poly_union(const Poly &a, const Poly &b) {
    QPainterPath pa = poly_to_path(a);
    QPainterPath pb = poly_to_path(b);
    QPainterPath pr = pa.united(pb);
    pr.setFillRule(Qt::OddEvenFill);       // ★ 关键：结果也用奇偶
    return path_to_poly(pr);
}

Poly poly_difference(const Poly &a, const Poly &b) {
    QPainterPath pa = poly_to_path(a);
    QPainterPath pb = poly_to_path(b);
    QPainterPath pr = pa.subtracted(pb);   // A - B
    pr.setFillRule(Qt::OddEvenFill);       // ★ 关键：结果也用奇偶
    return path_to_poly(pr);
}

Poly poly_intersect(const Poly &a, const Poly &b) {
    QPainterPath pa = poly_to_path(a);
    QPainterPath pb = poly_to_path(b);
    QPainterPath pr = pa.intersected(pb);
    pr.setFillRule(Qt::OddEvenFill);       // ★ 关键：结果也用奇偶
    return path_to_poly(pr);
}
