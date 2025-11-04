#include <utils.h>

// —— 小工具 —— //
double ring_signed_area(const Loop& L){
    double s = 0;
    for (size_t i=0,n=L.size(); i<n; ++i){
        const auto& a = L[i];
        const auto& b = L[(i+1)%n];
        s += (a.x*b.y - b.x*a.y);
    }
    return 0.5*s;
}
static inline bool almost_equal(const Pd& a, const Pd& b, double eps=1e-12){
    return std::abs(a.x-b.x) <= eps && std::abs(a.y-b.y) <= eps;
}
bool point_in_ring_closed(const Pd& p, const Loop& R){
    // Odd-even 射线(含边上算内)
    int n = (int)R.size();
    for (int i=0;i<n;i++){
        const Pd &u=R[i], &v=R[(i+1)%n];
        if (onSeg(p,u,v)) return true;
    }
    int s=0;
    for (int i=0;i<n;i++){
        Pd u=R[i], v=R[(i+1)%n];
        if ((u.y<=p.y && v.y>p.y) || (u.y>p.y && v.y<=p.y)){
            double t = (p.y - u.y)/(v.y - u.y);
            double x = u.x + t*(v.x - u.x);
            if (x > p.x) s ^= 1;
        }
    }
    return s==1;
}

bool read_poly_from_file(Poly& out, const std::string& path, std::string* err = nullptr) {
    std::ifstream fin(path);
    if(!fin){ if(err) *err="cannot open file"; return false; }

    std::vector<Loop> loops;
    std::string line;
    bool inLoop=false;
    Loop cur;

    auto flush_loop = [&](){
        if (cur.empty()) return;
        // 去掉首尾重复
        if (cur.size()>=2 && almost_equal(cur.front(), cur.back())) cur.pop_back();
        if (cur.size()>=3) loops.push_back(cur);
        cur.clear();
    };
    while (std::getline(fin, line)){
        // 去掉行首空白
        size_t p=0; while (p<line.size() && std::isspace((unsigned char)line[p])) ++p;
        if (p>=line.size()) continue;
        if (line.compare(p,5,"#loop")==0){
            if (inLoop) flush_loop();
            inLoop=true;
            continue;
        }
        std::istringstream ss(line);
        double x,y;
        if (!(ss>>x>>y)) continue;
        std::cout << "Read point: " << x << ", " << y << "\n";
        cur.push_back(Pd{x,y});
    }
    if (inLoop) flush_loop();

    if (loops.empty()){ if(err) *err="no valid loop parsed"; return false; }

    out.loops = std::move(loops);
    out.get_bbox();
    return true;
}


bool write_poly_to_file(const Poly& poly, const std::string& path, std::string* err = nullptr){
    // 先把每个环的“孔/外”性质判定出来：奇偶嵌套
    const int n = (int)poly.loops.size();
    if (n==0){ if(err) *err="empty poly"; return false; }

    // 取每个环的质心作为探测点
    auto centroid = [](const Loop& L){
        double ax=0, ay=0; for (auto &p : L){ ax+=p.x; ay+=p.y; }
        int m=(int)L.size(); return Pd{ax/m, ay/m};
    };
    std::vector<int> depth(n,0);
    for (int i=0;i<n;i++){
        Pd c = centroid(poly.loops[i]);
        int d=0;
        for (int j=0;j<n;j++){
            if (i==j) continue;
            if (point_in_ring_closed(c, poly.loops[j])) d++;
        }
        depth[i]=d; // 偶数=外层，奇数=洞或洞内的外层（奇偶交替）
    }
    // 构造“每个外环及其直接洞”的分组：depth 偶数的是外环，洞为 depth=外环+1
    struct Item{ int idx; bool hole; };
    std::vector<std::vector<Item>> groups; // 每个外环一组
    std::vector<int> outer_idx;
    for (int i=0;i<n;i++) if ((depth[i]&1)==0) outer_idx.push_back(i);
    // 按 bbox.x (或索引) 排序可选
    for (int oi : outer_idx){
        std::vector<Item> g; g.push_back({oi,false});
        for (int j=0;j<n;j++){
            if ((depth[j]&1)==1 && depth[j]==depth[oi]+1){
                // j 是 oi 的“直接洞”的可能，只需点包含再确认一次
                Pd c = centroid(poly.loops[j]);
                if (point_in_ring_closed(c, poly.loops[oi])) g.push_back({j,true});
            }
        }
        groups.push_back(std::move(g));
    }

    // 写文件
    std::ofstream fout(path);
    if (!fout){ if(err) *err="cannot open for write"; return false; }

    auto write_loop = [&](const Loop& L, bool asHole){
        // 复制一份并按需要方向调整
        Loop R = L;
        double area = ring_signed_area(R);
        if (asHole){
            // 洞需 CW（面积<0）
            if (area>0) std::reverse(R.begin(), R.end());
        }else{
            // 外环需 CCW（面积>0）
            if (area<0) std::reverse(R.begin(), R.end());
        }
        fout << "#loop\n";
        for (auto &p : R) fout << std::fixed << std::setprecision(6) << p.x << " " << p.y << "\n";
        // 闭合点重复一遍
        if (!R.empty()){
            auto &p = R.front();
            fout << std::fixed << std::setprecision(6) << p.x << " " << p.y << "\n";
        }
    };

    for (auto &g : groups){
        // 先写外环
        int oi=-1;
        for (auto &it : g) if (!it.hole){ oi=it.idx; break; }
        if (oi>=0) write_loop(poly.loops[oi], /*asHole=*/false);
        // 再写它的洞
        for (auto &it : g) if (it.hole) write_loop(poly.loops[it.idx], /*asHole=*/true);
    }

    return true;
}
