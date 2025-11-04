#include <poly.h>

// ===== 文件 I/O 接口（#loop 格式） =====
bool read_poly_from_file(Poly& out, const std::string& path, std::string* err );

bool point_in_ring_closed(const Pd& p, const Loop& R);
 
double ring_signed_area(const Loop& L);
bool write_poly_to_file(const Poly& poly, const std::string& path, std::string* err);