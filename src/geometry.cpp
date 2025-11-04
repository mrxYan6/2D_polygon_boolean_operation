#include <geometry.h>


int sgn(i64 x) {
    return x < 0 ? -1 : x > 0;
}

int sgn(db x) {
    return x < -eps ? -1 : x > eps;
}

bool isCross(Pd a, Pd b, Pd i, Pd j) {
    return sgn(cross(i - a, j - i)) * sgn(cross(i - b, j - i)) == -1 && sgn(cross(b - i, a - b)) * sgn(cross(b - j, a - b)) == -1;
}

bool onSeg(Pd a, Pd i, Pd j) {
    return sgn(cross(i - a, j - a)) == 0 && sgn(dot(a - i, a - j)) < 0;
}

//判点在是否在多边形内或边上, 0表示不在，1表示在边上，2表示在内部，不需要考虑多边形本身是顺时针还是逆时针。
template<typename Point>
int point_in_polygon(Point p, std::vector<Point> a) {
    int n = a.size();
    int s = 0;
    for (int i = 0; i < n; i++) {
        auto u = a[i], v = a[(i + 1) % n];
        if (onSeg(p, u, v))return 1;
        if (sgn(u.y - v.y) <= 0)std::swap(u, v);
        if (sgn(p.y - u.y) > 0 || sgn(p.y - v.y) <= 0)continue;
        if (sgn(cross(v - p, u - p)) == 1)++s;
    }
    return s & 1 ? 2 : 0;
}

bool onLeft(Pd p, Ld l) {
    return cross(l.v, p - l.a) > 0;
}
