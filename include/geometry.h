#pragma once
#include <iostream>
#include <vector>
#include <algorithm>
#include <cmath>
#include <deque>

using i64 = long long;
using db = double;
constexpr db eps = 1e-6;

int sgn(db x);

int sgn(i64 x);

template<typename T>
struct Point {
    T x, y;

    template<class Y>
    Point(const Point<Y>& cp):x(cp.x), y(cp.y) {}

    Point() : x(0), y(0) {}

    Point(T _x, T _y) : x(_x), y(_y) {}

    friend std::istream& operator >>(std::istream& is, Point& rhs) { return is >> rhs.x >> rhs.y; }

    friend std::ostream& operator <<(std::ostream& os, const Point& rhs) { return os << '(' << rhs.x << ',' << rhs.y << ')'; }

    Point operator -(const Point& rhs) const { return {x - rhs.x, y - rhs.y}; }

    Point& operator -=(const Point& rhs) { return (*this) = (*this) - rhs; }

    Point operator +(const Point& rhs) const { return {x + rhs.x, y + rhs.y}; }

    Point& operator +=(const Point& rhs) { return (*this) = (*this) + rhs; }

    template<class Y>
    Point operator *(const Y& rhs) const { return {x * rhs, y * rhs}; }

    template<class Y>
    Point<db> operator /(const Y& rhs) { return {x / rhs, y / rhs}; }

    friend db abs(const Point& lhs) { return std::sqrt(lhs.x * lhs.x + lhs.y * lhs.y); }

    friend i64 abs2(const Point& lhs) { return (lhs.x * lhs.x + lhs.y * lhs.y); }

    Point<db> trunc(db r) {
        return (*this) / abs(*this) * r;
    }

    friend T cross(const Point& lhs, const Point& rhs) { return lhs.x * rhs.y - lhs.y * rhs.x; }

    friend T dot(const Point& lhs, const Point& rhs) { return lhs.x * rhs.x + lhs.y * rhs.y; }

    friend db angle(const Point& rhs) { return atan2(rhs.y, rhs.x); }

    Point rotate90() const { return {-y, x}; }

    Point<db> rotate(db deg) { return {x * cos(deg) - y * sin(deg), x * sin(deg) + y * cos(deg)}; }

    bool operator <(const Point& rhs) const { return sgn(x - rhs.x) == 0 ? sgn(y - rhs.y) < 0 : sgn(x - rhs.x) < 0; }

    bool operator ==(const Point& rhs) const { return sgn(x - rhs.x) == 0 && sgn(y - rhs.y) == 0; }

    bool up() const { return sgn(y) == 0 ? sgn(x) >= 0 : sgn(y) > 0; }
};

using Pl = Point<i64>;
using Pd = Point<db>;
template<typename T>
struct Line {
    Point<T> a, v;

    Line(const Point<T>& a, const Point<T>& b) : a(a), v(b - a) {}

    template<class Y>
    Line(const Point<Y>& cp) : a(cp.a), v(cp.v) {}

    Pd point(db t) {
        return a + v * t;
    }

    friend Point<db> intersection(const Line<T> lhs, const Line<T> rhs) {
        db t = (db) cross(rhs.a - lhs.a, rhs.v) / cross(lhs.v, rhs.v);
        return lhs.v * t + Point<db>(lhs.a);
    }

    db dis(const Point<T>& rhs) {
        return std::abs(cross(rhs - a, v)) / v.abs();
    }

    Line rotate(db deg) {
        Line<db> ans(*this);
        ans.v = Rotate(v, deg);
        return ans;
    }
};

using Ld = Line<db>;
using Ll = Line<i64>;

bool isCross(Pd a, Pd b, Pd i, Pd j);

bool onSeg(Pd a, Pd i, Pd j);
//判点在是否在多边形内或边上
template<typename Point> bool point_in_polygon(Pl p, std::vector<Pl> a) ;

bool onLeft(Pd p, Ld l);