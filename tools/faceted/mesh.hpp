#pragma once
// Binary STL input in model mm. Topology comes only from EXACT vertex equality.
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

namespace facet {
namespace fs = std::filesystem;
using Vec = std::array<double,3>;
using Tri = std::array<unsigned,3>;
inline Vec sub(Vec a, Vec b) { return {a[0]-b[0],a[1]-b[1],a[2]-b[2]}; }
inline double dot(Vec a, Vec b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
inline Vec cross(Vec a, Vec b) {
    return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
}
inline void require(bool ok, const std::string& msg) {
    if (!ok) throw std::runtime_error(msg);
}
inline Vec unit(Vec a) {
    const double n = std::hypot(a[0],a[1],a[2]);
    require(n>0 && std::isfinite(n),"zero or invalid direction");
    return {a[0]/n,a[1]/n,a[2]/n};
}
struct Mesh {
    std::vector<Vec> points;
    std::vector<Tri> triangles;
    std::map<Vec,unsigned> index;
    Vec lo{},hi{};
    double volume=0;
};

// Reject multiple islands and pinched vertices, even if each edge has two uses.
struct Groups {
    std::vector<unsigned> parent;
    explicit Groups(unsigned n):parent(n) { std::iota(parent.begin(),parent.end(),0u); }
    unsigned root(unsigned i) {
        while (i!=parent[i]) {parent[i]=parent[parent[i]]; i=parent[i];}
        return i;
    }
    void join(unsigned i,unsigned j) {parent[root(i)]=root(j);}
};

inline void validate(Mesh& m) {
    const unsigned n=static_cast<unsigned>(m.triangles.size());
    Groups faces(n),fan(3*n);
    std::map<std::pair<unsigned,unsigned>,unsigned> edges;
    auto next=[](unsigned k) {return k%3==2 ? k-2 : k+1;};
    auto vertex=[&](unsigned k) {return m.triangles[k/3][k%3];};
    const auto origin=m.points.front();
    long double six=0;
    for (unsigned i=0;i<n;++i) {
        const auto [a,b,c]=m.triangles[i];
        const Vec normal=cross(sub(m.points[b],m.points[a]),sub(m.points[c],m.points[a]));
        require(normal!=Vec{},"degenerate triangle "+std::to_string(i));
        six+=dot(sub(m.points[a],origin),normal);
        for (unsigned k=3*i;k<3*i+3;++k) {
            const unsigned v=vertex(k), w=vertex(next(k));
            const auto [it,first]=edges.emplace(std::minmax(v,w),k);
            if (first) continue;
            const unsigned other=it->second;
            require(other<3*n,"edge used by more than two triangles");
            require(vertex(other)==w,"inconsistent winding or duplicate triangle");
            it->second=3*n;
            faces.join(i,other/3);
            fan.join(k,next(other));
            fan.join(next(k),other);
        }
    }
    require(2*edges.size()==3*n,"open boundary");
    std::vector<unsigned> seen(m.points.size(),3*n);
    for (unsigned i=0;i<3*n;++i) {
        require(faces.root(i/3)==faces.root(0),"disconnected shells");
        auto& id=seen[vertex(i)];
        require(id==3*n || id==fan.root(i),"non-manifold vertex");
        id=fan.root(i);
    }
    m.volume=static_cast<double>(six/6);
    require(m.volume>0 && std::isfinite(m.volume),"zero volume or inward winding");
}

inline Mesh load(const fs::path& path) {
    static_assert(sizeof(float)==4 && std::numeric_limits<float>::is_iec559);
    auto le=[](const unsigned char* p) {
        return std::uint32_t(p[0]) | std::uint32_t(p[1])<<8 |
               std::uint32_t(p[2])<<16 | std::uint32_t(p[3])<<24;
    };
    std::ifstream f(path,std::ios::binary);
    f.exceptions(std::ios::failbit | std::ios::badbit);
    unsigned char bytes[84];
    f.read(reinterpret_cast<char*>(bytes),84);
    const auto n=le(bytes+80);
    require(n>=4 && n<=std::numeric_limits<unsigned>::max()/10-2 &&
            fs::file_size(path)==84+50ull*n,"invalid binary STL length or triangle count");
    Mesh m;
    m.triangles.reserve(n);
    for (unsigned i=0;i<n;++i) {
        f.read(reinterpret_cast<char*>(bytes),50);
        Tri t;
        for (unsigned j=0;j<3;++j) {
            Vec p;
            for (unsigned k=0;k<3;++k) {
                p[k]=std::bit_cast<float>(le(bytes+12+j*12+k*4));
                require(std::isfinite(p[k]),"nonfinite vertex");
            }
            auto [it,inserted]=m.index.emplace(p,m.points.size());
            t[j]=it->second;
            if (!inserted) continue;
            if (m.points.empty()) m.lo=m.hi=p;
            for (unsigned k=0;k<3;++k) {
                m.lo[k]=std::min(m.lo[k],p[k]);
                m.hi[k]=std::max(m.hi[k],p[k]);
            }
            m.points.push_back(p);
        }
        m.triangles.push_back(t);
    }
    validate(m);
    return m;
}
} // namespace facet
