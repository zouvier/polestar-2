// Exact ray/triangle sampling for the *filled display print* only.
// The disconnected, open source sheets are not a signed distance field.
// Project their outermost crossings onto a closed six-chart surface, then
// triangulate adaptively. No voxel grid, procedural body or replacement cage.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <vector>

namespace {
using P = std::array<double, 3>;
using Triangle = std::array<P, 3>;
P minus3(const P& a, const P& b) {
    return {a[0]-b[0], a[1]-b[1], a[2]-b[2]};
}
P cross(const P& a, const P& b) {
    return {a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0]};
}
double dot(const P& a, const P& b) {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
struct Node {
    P low{1e8,1e8,1e8}, high{-1e8,-1e8,-1e8};
    int first=0, last=0, left=-1, right=-1;
};
struct Surface {
    const Triangle* tris;
    std::vector<int> order;
    std::vector<P> center;
    std::vector<Node> nodes;

    Surface(const Triangle* t, int n): tris(t), order(n), center(n) {
        std::iota(order.begin(),order.end(),0);
        for (int i=0;i<n;++i)
            for (int a=0;a<3;++a)
                center[i][a]=(t[i][0][a]+t[i][1][a]+t[i][2][a])/3;
        nodes.reserve(n);
        build(0,n);
    }
    int build(int lo, int hi) {
        int id=int(nodes.size());
        nodes.emplace_back();
        Node node;
        node.first=lo;
        node.last=hi;
        for (int i=lo;i<hi;++i) {
            for (const auto& p:tris[order[i]]) for (int j=0;j<3;++j) {
                node.low[j]=std::min(node.low[j],p[j]-1e-7);
                node.high[j]=std::max(node.high[j],p[j]+1e-7);
            }
        }
        if (hi-lo>8) {
            P span=minus3(node.high,node.low);
            int k=int(std::max_element(span.begin(),span.end())-span.begin());
            int mid=(lo+hi)/2;
            std::nth_element(order.begin()+lo,order.begin()+mid,order.begin()+hi,[&](int a,int b) {
                return center[a][k]<center[b][k] || (center[a][k]==center[b][k] && a<b);
            });
            node.left=build(lo,mid);
            node.right=build(mid,hi);
        }
        nodes[id]=node;
        return id;
    }
    void outer(int id, const P& o, const P& d, const P& reciprocal, double& best) const {
        const Node& a=nodes[id];
        double lo=best, hi=1e7;
        for (int j=0;j<3;++j) {
            double p=(a.low[j]-o[j])*reciprocal[j],q=(a.high[j]-o[j])*reciprocal[j];
            lo=std::max(lo,std::min(p,q));
            hi=std::min(hi,std::max(p,q));
            if (lo>hi) return;
        }
        if (a.left>=0) {
            outer(a.left,o,d,reciprocal,best);
            outer(a.right,o,d,reciprocal,best);
            return;
        }
        for (int i=a.first;i<a.last;++i) {
            const auto& t=tris[order[i]];
            P u=minus3(t[1],t[0]),v=minus3(t[2],t[0]),p=cross(d,v);
            double det=dot(u,p);
            if (std::abs(det)<1e-14) continue;
            P r=minus3(o,t[0]);
            double b=dot(r,p)/det;
            if (b < -1e-10 || b > 1.+1e-10) continue;
            P q=cross(r,u);
            double c=dot(d,q)/det;
            if (c < -1e-10 || c+b > 1.+1e-10) continue;
            best=std::max(best,dot(v,q)/det);
        }
    }
};

// The common cube edges include every sample. Within a chart, mark all
// corners first, then split coarse edges at every adjacent fine vertex.
struct Tile {int u,v,span;};
struct Atlas {
    const double* z;
    int width,height;
    double tolerance;
    std::vector<char> mark;
    std::vector<Tile> tiles;
    std::vector<int> indices;

    Atlas(const double* values,int w,int h,double error):z(values),width(w),height(h),tolerance(error),mark(w*h) {}
    int pos(int u,int v) const {return v*width+u;}
    bool split(int u,int v,int s) const {
        if (s==1) return false;
        double a=z[pos(u,v)], b=z[pos(u+s,v)], c=z[pos(u,v+s)], d=z[pos(u+s,v+s)];
        if (std::abs(a+d-b-c)>2*tolerance) return true;
        for (int j=0;j<=s;++j) {
            double l=a+(c-a)*j/s, r=b+(d-b)*j/s;
            for (int i=0;i<=s;++i)
                if (std::abs(z[pos(u+i,v+j)] - l - (r-l)*i/s)>tolerance) return true;
        }
        return false;
    }
    void refine(int u,int v,int s) {
        if (split(u,v,s)) {
            for (int j:{0,s/2}) for (int i:{0,s/2}) refine(u+i,v+j,s/2);
        } else {
            tiles.push_back({u,v,s});
            for (int j:{0,s}) for (int i:{0,s}) mark[pos(u+i,v+j)]=1;
        }
    }
    void triangle(int a,int b,int c) {
        indices.push_back(a);
        indices.push_back(b);
        indices.push_back(c);
    }
    void run() {
        for (int j=0;j<height;++j) mark[pos(0,j)]=mark[pos(width-1,j)]=1;
        for (int i=0;i<width;++i) mark[pos(i,0)]=mark[pos(i,height-1)]=1;
        for (int v=0;v<height-1;v+=16)
            for (int u=0;u<width-1;u+=16) refine(u,v,16);
        for (auto [u,v,s]:tiles) {
            std::array<int,64> ring;
            int count=0;
            auto push=[&](int k){ if (mark[k]) ring[count++]=k; };
            for (int j=0;j<s;++j) push(pos(u,v+j));
            for (int j=0;j<s;++j) push(pos(u+j,v+s));
            for (int j=0;j<s;++j) push(pos(u+s,v+s-j));
            for (int j=0;j<s;++j) push(pos(u+s-j,v));
            if (count==4) {
                if (std::abs(z[ring[0]]-z[ring[2]]) < std::abs(z[ring[1]]-z[ring[3]])) {
                    triangle(ring[0],ring[1],ring[2]);
                    triangle(ring[2],ring[3],ring[0]);
                } else {
                    triangle(ring[1],ring[2],ring[3]);
                    triangle(ring[3],ring[0],ring[1]);
                }
            } else {
                for (int j=0;j<count;++j)
                    triangle(pos(u+s/2,v+s/2),ring[j],ring[(j+1)%count]);
            }
        }
    }
};
} // namespace

extern "C" int cast_surface(const Triangle* t,int n,const P* rays,int side,double* result) {
    try {
        Surface mesh(t,n);
        for (int face=0;face<6;++face) {
            int width=face<4?3*side:side;
            // Each u has a base point and direction, each v a shared slope.
            P tangent=*rays++;
            for (int i=0;i<=width;++i) {
                P origin=*rays++, direction=*rays++;
                for (int j=0;j<=side;++j) {
                    double v=2.*j/side-1,depth=0;
                    P d, inv;
                    for (int k=0;k<3;++k) {
                        d[k]=direction[k]+v*tangent[k];
                        inv[k]=d[k]==0?1e30:1./d[k];
                    }
                    mesh.outer(0,origin,d,inv,depth);
                    result[std::size_t(j)*(width+1)+i]=depth;
                }
            }
            result+=(width+1)*(side+1);
        }
        return 0;
    } catch (...) {return -1;}
}

extern "C" int tessellate(const double* z,int w,int h,double error,int* tri,int capacity) {
    if ((w-1)%16 || (h-1)%16) return -1;
    try {
        Atlas chart(z,w,h,error);
        chart.run();
        if (chart.indices.size()>std::size_t(capacity)) return -1;
        std::copy(chart.indices.begin(),chart.indices.end(),tri);
        return int(chart.indices.size()/3);
    } catch (...) {return -1;}
}

extern "C" int cast_wheel(const Triangle* t, int n, const P* rays, int count, double* result) {
    try {
        Surface mesh(t,n);
        for (int i=0;i<count;++i) {
            const P& o=rays[2*i];
            const P& d=rays[2*i+1];
            P inv;
            for (int k=0;k<3;++k) inv[k]=d[k]==0?1e30:1./d[k];
            mesh.outer(0,o,d,inv,result[i]);
        }
        return 0;
    } catch (...) {return -1;}
}
