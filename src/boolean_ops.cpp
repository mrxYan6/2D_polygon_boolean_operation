#include <boolean_ops.h>
#include <geometry.h>

#include <algorithm>
#include <map>
#include <optional>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#ifndef DBG_BOOL
#define DBG_BOOL 1
#endif

// dbg日志
#if DBG_BOOL
  #define DLOG(TAG) (std::cerr << "[DBG][" << TAG << "] ")
#else
  // 关闭时不输出（保持语法合法）
  #define DLOG(TAG) if (true) {} else std::cerr
#endif


// #define DLOG(...) do{ if(DBG_BOOL){ std::fprintf(stderr, __VA_ARGS__); std::fflush(stderr);} }while(0)

static const double EPS_MERGE = 1e-6; 
static const double EPS_COL = 1e-10;
static const double EPS_LEN = 1e-12;

struct Seg {
    Pd a, b;
    bool fromA = true;
};

inline double norm2(const Pd& v) { return v.x * v.x + v.y * v.y; }
inline bool isDegenerate(const Pd& u, const Pd& v) {
    return norm2(v - u) < EPS_LEN * EPS_LEN;
}

static inline double orient(const Pd& a, const Pd& b, const Pd& c) {
    return cross(b - a, c - a);
}

static inline int sgn_eps(double x, double e = EPS_COL) {
    return x < -e ? -1 : x > e ? 1 : 0;
}

//点是否在多边形内，跟顺逆时针没关系
static int point_in_poly_closed(const Pd& p, const Poly& P) {
    int parity = 0;
    for (const auto& loop : P.loops) {
        if (loop.size() < 2) continue;
        int s = 0;
        for (int i = 0, n = loop.size(); i < n; ++i) {
            Pd u = loop[i], v = loop[(i + 1) % n];
            if (onSeg(p, u, v)) return 1; 
            if (sgn(u.y - v.y) <= 0) std::swap(u, v);
            if (sgn(p.y - u.y) > 0 || sgn(p.y - v.y) <= 0) continue;
            if (sgn(cross(v - p, u - p)) == 1) ++s;
        }
        parity ^= (s & 1);
    }
    return parity ? 1 : 0;
}

// 线段相交：返回 NONE / POINT / OVERLAP
enum class HitType { NONE, POINT, OVERLAP };

struct Hit {
    HitType type = HitType::NONE;
    Pd p;                     
    Pd q0, q1;                
    double ta0 = 0, ta1 = 0;  
    double tb0 = 0, tb1 = 0;  
    bool one_dir = false;
};

// 求两段的交（带重叠）
static Hit segment_hit(const Pd& A0, const Pd& A1, const Pd& B0, const Pd& B1) {
    Hit ret;
    Pd r = A1 - A0, s = B1 - B0;
    double rxs = cross(r, s), qpxr = cross(B0 - A0, r);

    if (std::abs(rxs) <= EPS_COL && std::abs(qpxr) <= EPS_COL) {
        // 共线：投影到主轴求区间交
        bool useX = std::abs(r.x) >= std::abs(r.y);
        auto proj = [&](const Pd& P) { return useX ? P.x : P.y; };
        double a0 = proj(A0), a1 = proj(A1);
        if (a0 > a1) std::swap(a0, a1);
        double b0 = proj(B0), b1 = proj(B1);
        if (b0 > b1) std::swap(b0, b1);
        double L = std::max(a0, b0), R = std::min(a1, b1);
        if (R < L - EPS_COL) return ret;  // disjoint

        // 反算端点坐标（按原方向）
        auto pointAt = [&](const Pd& P0, const Pd& P1, double t01) {
            // t01 是在投影轴上归一化后的比例
            Pd dir = P1 - P0;
            double len = useX ? (P1.x - P0.x) : (P1.y - P0.y);
            if (std::abs(len) <= EPS_COL) return P0;  // 退化
            double t = (t01 - (useX ? P0.x : P0.y)) / len;
            return P0 + dir * t;
        };
        Pd P = pointAt(A0, A1, L), Q = pointAt(A0, A1, R);

        // 参数 t（在 A、B 上）
        auto t_on = [&](const Pd& P0, const Pd& P1, const Pd& X) {
            Pd d = P1 - P0;
            double denom = std::abs(d.x) > std::abs(d.y) ? d.x : d.y;
            double num = std::abs(d.x) > std::abs(d.y) ? (X.x - P0.x) : (X.y - P0.y);
            return std::abs(denom) < EPS_COL ? 0.0 : num / denom;
        };
        ret.type = HitType::OVERLAP;
        ret.q0 = P;
        ret.q1 = Q;
        ret.ta0 = std::clamp(t_on(A0, A1, P), 0.0, 1.0);
        ret.ta1 = std::clamp(t_on(A0, A1, Q), 0.0, 1.0);
        ret.tb0 = std::clamp(t_on(B0, B1, P), 0.0, 1.0);
        ret.tb1 = std::clamp(t_on(B0, B1, Q), 0.0, 1.0);
        if (ret.ta0 > ret.ta1) {
            std::swap(ret.ta0, ret.ta1);
            std::swap(ret.q0, ret.q1);
        }
        if (ret.tb0 > ret.tb1) std::swap(ret.tb0, ret.tb1);
        ret.one_dir = sgn(dot(r, s)) > 0;
        DLOG("HIT-OVERLAP")
        << "A(" << A0.x << "," << A0.y << ")->(" << A1.x << "," << A1.y << ") "
        << "B(" << B0.x << "," << B0.y << ")->(" << B1.x << "," << B1.y << ") "
        << " q0(" << ret.q0.x << "," << ret.q0.y << ")"
        << " q1(" << ret.q1.x << "," << ret.q1.y << ")"
        << " ta[" << ret.ta0 << "," << ret.ta1 << "]"
        << " tb[" << ret.tb0 << "," << ret.tb1 << "]"
        << " one_dir=" << (int)ret.one_dir << '\n';
        return ret;
    }

    if (std::abs(rxs) <= EPS_COL) {
        // 平行非共线
        return ret;
    }

    // 一般相交
    double t = cross(B0 - A0, s) / rxs;
    double u = cross(B0 - A0, r) / rxs;
    if (t < -EPS_COL || t > 1 + EPS_COL || u < -EPS_COL || u > 1 + EPS_COL)
        return ret;

    ret.type = HitType::POINT;
    DLOG("HIT-POINT")
    << "I(" << ret.p.x << "," << ret.p.y << ") "
    << "ta=" << ret.ta0 << " tb=" << ret.tb0 << '\n';

    ret.p = A0 + r * t;
    ret.ta0 = ret.ta1 = std::clamp(t, 0.0, 1.0);
    ret.tb0 = ret.tb1 = std::clamp(u, 0.0, 1.0);
    return ret;
}

//  切分：把 A、B 的边按交点/重叠切成最小段 

struct EdgeSplit {
    std::vector<double> tlist;
    std::vector<std::pair<double, double>> overlap_intervals;
};

static void add_t(std::vector<double>& v, double t) {
    // 去重插入
    for (double x : v) if (std::abs(x - t) <= 1e-10) return;
    v.push_back(std::clamp(t, 0.0, 1.0));
}

struct OverLaps{
    Pd a, b;

    bool a_aligned = false;
    bool b_aligned = false;
};



struct Subdivision {
    std::vector<Seg> normals;   // 普通的seg（不在重叠区间里）
    std::vector<OverLaps> overlaps;  // 由重叠产生的seg（只生成一条）
};

// 输入任意一个多边形 P 与对方 Q：把 P 的每条边按与 Q 的交点重叠切分
static void subdivide_one(const Poly& P, const Poly& Q, bool fromA, Subdivision& out) {
    struct EdgeRef {
        int loop, idx;
    };

    std::vector<std::vector<EdgeSplit>> split(P.loops.size());
    for (int L = 0; L < P.loops.size(); ++L) {
        split[L].resize(P.loops[L].size());
        for (int i = 0, n = P.loops[L].size(); i < n; ++i) {
            split[L][i].tlist = {0.0, 1.0};
        }
    }

    for (int La = 0; La < P.loops.size(); ++La) {
        const auto& A = P.loops[La];
        int na = A.size();
        for (int ia = 0; ia < na; ++ia) {
            const Pd A0 = A[ia];
            const Pd A1 = A[(ia + 1) % na];

            for (int Lb = 0; Lb < Q.loops.size(); ++Lb) {
                const auto& B = Q.loops[Lb];
                int nb = B.size();
                for (int ib = 0; ib < nb; ++ib) {
                    const Pd B0 = B[ib];
                    const Pd B1 = B[(ib + 1) % nb];

                    Hit h = segment_hit(A0, A1, B0, B1);
                    if (h.type == HitType::NONE) continue;

                    if (h.type == HitType::POINT) {
                        add_t(split[La][ia].tlist, h.ta0);
                    } else {  // OVERLAP
                        split[La][ia].overlap_intervals.emplace_back(h.ta0, h.ta1);
                        Pd p0 = h.q0, p1 = h.q1;
                        if (isDegenerate(p0, p1)) continue;
                        add_t(split[La][ia].tlist, h.ta0);
                        add_t(split[La][ia].tlist, h.ta1);

                        OverLaps s;
                        s.a = p0;
                        s.b = p1;
                        if(h.one_dir) {
                            s.a_aligned = true;
                            s.b_aligned = true;
                        } else {
                            s.a_aligned = fromA;
                            s.b_aligned = !fromA;
                        }
                        // s.a = p0;
                        // s.b = p1;
                        // s.fromA = true;
                        // s.overlap = true;

                        DLOG("SUBDIV-OVERLAP")
                        << "fromA=" << (int)fromA
                        << " p0(" << p0.x << "," << p0.y << ")"
                        << " p1(" << p1.x << "," << p1.y << ")"
                        << " a_aligned=" << (int)s.a_aligned
                        << " b_aligned=" << (int)s.b_aligned
                        << " ta[" << h.ta0 << "," << h.ta1 << "]\n";

                        out.overlaps.push_back(s);
                    }
                }
            }
        }
    }

    // 生成普通最小段：每条边按 tlist 排序，两相邻 t 形成一个候选小段，
    // 若它的中点落在 重叠区间 里，则跳过（由 overlaps 负责）
    for (int L = 0; L < P.loops.size(); ++L) {
        const auto& A = P.loops[L];
        int na = A.size();
        for (int ia = 0; ia < na; ++ia) {
            const Pd A0 = A[ia];
            const Pd A1 = A[(ia + 1) % na];
            auto& es = split[L][ia];
            auto& tl = es.tlist;
            std::sort(tl.begin(), tl.end());
            tl.erase(std::unique(tl.begin(), tl.end(),
                                [](double x, double y) { return std::abs(x - y) <= 1e-10; }),
                                tl.end());

            auto covered = [&](double tmid) {
                for (auto [l, r] : es.overlap_intervals) {
                    if (l > r) std::swap(l, r);
                    if (tmid > l - 1e-12 && tmid < r + 1e-12) return true;
                }
                return false;
            };

            for (int k = 1; k < tl.size(); ++k) {
                double t0 = tl[k - 1], t1 = tl[k];
                if (t1 - t0 < 1e-12) continue;
                double tm = 0.5 * (t0 + t1);
                if (covered(tm)) continue;  // 由 overlap 负责
                Pd p0 = A0 + (A1 - A0) * t0;
                Pd p1 = A0 + (A1 - A0) * t1;
                if (isDegenerate(p0, p1)) continue;

                Seg s;
                s.a = p0;
                s.b = p1;
                s.fromA = fromA;
                // s.overlap = false;
                out.normals.push_back(s);
                DLOG("SUBDIV-NORMAL")
                << "fromA=" << (int)fromA
                << " p0(" << p0.x << "," << p0.y << ")"
                << " -> p1(" << p1.x << "," << p1.y << ")\n";
            }
        }
    }
}

//  分类：决定保留与方向 

enum class Op { UNION, INTERSECTION, DIFF_AB };

static inline bool F_union(bool a, bool b) { return a || b; }
static inline bool F_inter(bool a, bool b) { return a && b; }
static inline bool F_diff(bool a, bool b) { return a && !b; }

// 生成“要保留的有向段”
static std::vector<Seg> select_and_orient(const Subdivision& SA,
                                          const Subdivision& SB, const Poly& A,
                                          const Poly& B, Op op) {
    std::vector<Seg> kept;
    kept.reserve(SA.normals.size() + SB.normals.size() + SA.overlaps.size() +
                             SB.overlaps.size());

    auto decide_normal = [&](const Seg& e) {
        // 普通段：对“另一个多边形”做中点采样
        Pd m = (e.a + e.b) / 2.0;
        bool inOther = point_in_poly_closed(m, e.fromA ? B : A);

        DLOG("CLASS-NORMAL")
        << "op=" << ((op==Op::UNION) ? "F_union"
                : (op==Op::INTERSECTION) ? "F_inter"
                : "F_diff")
        << " src=" << (e.fromA ? 'A' : 'B')
        << " seg=(" << e.a.x << "," << e.a.y << ")->(" << e.b.x << "," << e.b.y << ")"
        << " mid=(" << m.x << "," << m.y << ")"
        << " inOther=" << int(inOther) << '\n';

        if (op == Op::UNION) {
            if (!inOther) {
                kept.push_back(e);
            }
        } else if (op == Op::INTERSECTION) {
            if (inOther) {
                kept.push_back(e);
            }
        } else {  // DIFF_AB
            if (e.fromA) {
                if (!inOther) {
                    kept.push_back(e);
                }
            } else {
                if (point_in_poly_closed(m, A)) {
                    Seg r = e;
                    std::swap(r.a, r.b);  // A-B：来自 B 的段需要反向
                    kept.push_back(r);
                }
            }
        }
    };

    auto decide_overlap = [&](const OverLaps& s) {
        DLOG("CLASS-OVERLAP")
        << "a(" << s.a.x << "," << s.a.y << ")->"
        << "b(" << s.b.x << "," << s.b.y << ") "
        << "a_aligned=" << (int)s.a_aligned
        << " b_aligned=" << (int)s.b_aligned
        << " op=" << ((op==Op::UNION) ? "F_union"
                : (op==Op::INTERSECTION) ? "F_inter"
                : "F_diff") << '\n';


        bool inA_L=false, inA_R=false, inB_L=false, inB_R=false;

        inA_L = s.a_aligned, inA_R = !s.a_aligned;
        inB_L = s.b_aligned, inB_R = !s.b_aligned;

        auto F = (op==Op::UNION) ? F_union
                : (op==Op::INTERSECTION) ? F_inter
                : F_diff;

        bool fL = F(inA_L, inB_L);
        bool fR = F(inA_R, inB_R);

        DLOG("CLASS-OVERLAP")
        << "sides A(L,R)=(" << (int)inA_L << "," << (int)inA_R << ") "
        << "B(L,R)=(" << (int)inB_L << "," << (int)inB_R << ") "
        << "→ fL=" << (int)fL << " fR=" << (int)fR << '\n';

        if (fL != fR) {
            Seg e; e.a = s.a; e.b = s.b; e.fromA = true; // 来源无所谓
            if (!fL) std::swap(e.a, e.b);                // 结果“内在左”
            DLOG("DECISION") << "→ KEEP overlap, dir=" << (fL?"a->b":"b->a") << '\n';
            kept.push_back(e);
        } else {
            DLOG("DECISION") << "→ DROP overlap (no boundary)\n";
        }
    };


    for (const auto& e : SA.normals) decide_normal(e);
    for (const auto& e : SB.normals) decide_normal(e);
    for (const auto& e : SA.overlaps) decide_overlap(e);


    auto key = [&](const Pd& p) {
        long long X = llround(p.x / EPS_MERGE);
        long long Y = llround(p.y / EPS_MERGE);
        return std::pair<long long, long long>(X, Y);
    };
    struct HSeg {
        std::pair<long long, long long> a, b;
    };
    auto hkey = [&](const Seg& e) {
        auto A = key(e.a), B = key(e.b);
        return HSeg{A, B};
    };
    struct Cmp {
        bool operator()(HSeg const& x, HSeg const& y) const {
            if (x.a != y.a) return x.a < y.a;
            return x.b < y.b;
        }
    };
    std::map<HSeg, Seg, Cmp> uniq;
    for (auto& e : kept) {
        if (isDegenerate(e.a, e.b)) continue;
        uniq[hkey(e)] = e;
    }
    kept.clear();
    for (auto& kv : uniq) kept.push_back(std::move(kv.second));
    return kept;
}

//  拼接：把有向边串成闭合环 

struct NodeId {
    long long x, y;
    bool operator==(const NodeId& o) const { return x == o.x && y == o.y; }
};

struct NodeHasher {
    long long operator()(NodeId const& n) const {
        return std::hash<long long>()(n.x * 1315423911LL ^ n.y);
    }
};

static NodeId nid(const Pd& p) {
    return NodeId{llround(p.x / EPS_MERGE), llround(p.y / EPS_MERGE)};
}

static std::vector<Loop> stitch_loops_from_segments(std::vector<Seg> edges) {
    struct OutEdge {
        Pd to;
        int idx;
        double ang;
    };
    std::unordered_map<NodeId, std::vector<OutEdge>, NodeHasher> adj;
    for (int i = 0; i < (int)edges.size(); ++i) {
        auto& e = edges[i];
        NodeId u = nid(e.a);
        Pd v = e.b - e.a;
        double ang = std::atan2(v.y, v.x);
        adj[u].push_back({e.b, i, ang});
    }
    for (auto& kv : adj) {
        auto& vec = kv.second;
        std::sort(vec.begin(), vec.end(),
            [](const OutEdge& a, const OutEdge& b) { return a.ang < b.ang; });
    }

    std::vector<char> used(edges.size(), 0);
    std::vector<Loop> loops;

    for (int i = 0; i < (int)edges.size(); ++i) {
        if (used[i]) continue;
        
        // 新环
        Loop L;
        int curIdx = i;
        Pd start = edges[i].a;
        Pd curFrom = edges[i].a, curTo = edges[i].b;
        Pd curDir = curTo - curFrom;
        L.push_back(curFrom);
        used[curIdx] = 1;

        while (true) {
            // 走到下一个
            NodeId u = nid(curTo);
            auto it = adj.find(u);
            if (it == adj.end() || it->second.empty()) break;

            // 在 u 的出边里，选“使内在左”的延续：即选择与当前方向夹角“最小的顺时针转角”
            // 实现：在按角度有序的出边中，找到上一方向角度 prevAng，
            // 选 <=prevAng 的最大者；若没有，取最后一个。
            double prevAng = std::atan2(curDir.y, curDir.x);
            auto& vec = it->second;

            int pick = -1;

            int upper = int(std::upper_bound(vec.begin(), vec.end(), prevAng, [](double a, const OutEdge& b) {
                            return a < b.ang;
                        }) - vec.begin());

            pick = (upper - 1 >= 0) ? (upper - 1) : (int(vec.size()) - 1);

            // 可能 pick 已经用过，需要顺着往前找一个未用的
            int cnt = (int)vec.size();
            for (int k = 0; k < cnt; ++k) {
                int j = (pick - k + cnt) % cnt;
                if (!used[vec[j].idx]) {
                    pick = j;
                    break;
                }
                if (k == cnt - 1) pick = -1;
            }
            if (pick < 0) break;

            int nextIdx = vec[pick].idx;
            used[nextIdx] = 1;

            // 推进
            curFrom = edges[nextIdx].a;
            curTo = edges[nextIdx].b;
            curDir = curTo - curFrom;

            if (L.empty() || !(L.back() == curFrom)) L.push_back(curFrom);
            if (curTo == start) { 
                L.push_back(curTo);
                break;
            }
        }

        if (L.size() >= 3) {
            L.update_orientation();
            loops.push_back(std::move(L));
        }
    }

    return loops;
}

static Poly boolean_core(const Poly& A, const Poly& B, Op op) {
    // 1) 分割
    Subdivision SA, SB;
    DLOG("BOOLEAN") << "=== SUBDIVIDE A ===\n";
    subdivide_one(A, B, true, SA);
    DLOG("BOOLEAN") << "=== SUBDIVIDE B ===\n";
    subdivide_one(B, A, false, SB);
    
    DLOG("SELECT") << "=== SUBDIVIDE B ===\n";

    // 2) 分类+定向
    auto kept = select_and_orient(SA, SB, A, B, op);
    if (kept.empty()) return Poly{};

    DLOG("STITCH") << "=== STITCH LOOPS ===\n";
    // 3) 拼接
    Poly R;
    R.loops = stitch_loops_from_segments(std::move(kept));
    if (!R.loops.empty()) R.get_bbox();
    return R;
}

Poly poly_union(const Poly& a, const Poly& b) {
    return boolean_core(a, b, Op::UNION);
}
Poly poly_intersect(const Poly& a, const Poly& b) {
    return boolean_core(a, b, Op::INTERSECTION);
}
Poly poly_difference(const Poly& a, const Poly& b) {
    return boolean_core(a, b, Op::DIFF_AB);
}
