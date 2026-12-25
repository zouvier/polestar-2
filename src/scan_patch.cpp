#include "crop_region.hpp"
#include "p2/contact.hpp"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <map>
#include <stdexcept>

namespace p2 {
namespace {
// Coordinates local to the selected projection are (u,v,depth). All three
// are vehicle coordinates, permuted without a sign change or a scale factor.
using Polygon=std::vector<V>;
using Triangle=std::array<V,3>;
using contact::Region;

double det(V a,V b){return a.x*b.y-a.y*b.x;}
double twiceArea(const Polygon& p){
    double area=0;
    for(size_t i=2;i<p.size();i++)area+=det(p[i-1]-p[0],p[i]-p[0]);
    return area;
}
Polygon clip(const Polygon& in,int axis,double boundary,bool upper){
    Polygon result;
    if(in.empty())return result;
    V a=in.back();
    for(V b:in){
        auto keep=[&](V p){return upper?p[axis]<=boundary:p[axis]>=boundary;};
        if(keep(a)!=keep(b)){
            V p=a+(b-a)*((boundary-a[axis])/(b[axis]-a[axis]));
            p[axis]=boundary;
            result.push_back(p);
        }
        if(keep(b))result.push_back(b);
        a=b;
    }
    return result;
}
Polygon crop(const Polygon& p,double x0,double y0,double x1,double y1){
    return clip(clip(clip(clip(p,0,x0,false),0,x1,true),1,y0,false),1,y1,true);
}
// True when a nonzero length of an original edge runs inside the open
// window. Perimeter edges can terminate at the requested crop boundary.
bool internal(V a,V b,const Region& r){
    double first=0,last=1;
    for(int i:{0,1}){
        double d=b[i]-a[i];
        if(d==0){
            if(a[i]<=r.lo[i]||a[i]>=r.hi[i])return false;
        }else{
            double x=(r.lo[i]-a[i])/d,y=(r.hi[i]-a[i])/d;
            first=std::max(first,std::min(x,y));last=std::min(last,std::max(x,y));
        }
    }
    return last-first>1e-12;
}

struct Scan {
    std::vector<Triangle> selected;
    uint32_t inputCount=0;
    // Every interior edge must occur twice with opposite projected
    // directions. Positive projected faces and a per-cell area check
    // distinguish a single sheet from holes, folds and stacked layers.
    explicit Scan(const fs::path& file,const Region& region){
        static_assert(std::endian::native==std::endian::little&&sizeof(float)==4);
        std::ifstream stream(file,std::ios::binary);
        if(!stream)throw std::runtime_error("Cannot read registered scan");
        stream.exceptions(std::ios::badbit|std::ios::failbit);
        stream.seekg(80);
        stream.read(reinterpret_cast<char*>(&inputCount),4);
        if(!inputCount||fs::file_size(file)!=84+50ull*inputCount)
            throw std::invalid_argument("Expected a binary STL in car coordinates, mm");
        extract(region,0.,[&](uint32_t){
            std::array<float,12> data{};
            uint16_t tag;
            stream.read(reinterpret_cast<char*>(data.data()),48);
            stream.read(reinterpret_cast<char*>(&tag),2);
            auto point=[&](int k){
                V p{data[k],data[k+1],data[k+2]};
                if(!(length(p-V{2303,0,735})<5000))
                    throw std::invalid_argument("Invalid or unregistered triangle in scan");
                return region.local(p);
            };
            return Triangle{point(3),point(6),point(9)};
        });
    }
    uint32_t opposite=0;
    Scan(const Solid& panel,const Region& r,V outward){
        if(!outward[r.w])throw std::invalid_argument("View must be normal to the specified plane");
        const auto mesh=panel.GetMeshGL64();
        if(mesh.NumTri()>std::numeric_limits<uint32_t>::max())throw std::invalid_argument("Panel too large");
        inputCount=uint32_t(mesh.NumTri());
        // XZ reverses handedness, XY and YZ preserve it. The sign is
        // computed from vertex order. STL normal records are unreliable.
        double sense=(r.w==1?-1.:1.)*outward[r.w];
        extract(r,sense,[&](uint32_t i){
            Triangle tri;
            for(size_t j=0;j<3;j++){
                size_t k=mesh.triVerts[3ull*i+j]*mesh.numProp;
                const auto& v=mesh.vertProperties;
                tri[j]=r.local({v[k],v[k+1],v[k+2]});
            }
            return tri;
        });
    }
    template<class Reader>
    void extract(const Region& region,double sense,Reader read){
        using Key=std::array<double,6>;
        std::map<Key,std::array<int,2>> edges;
        for(uint32_t i=0;i<inputCount;++i){
            auto [a,b,c]=read(i);
            bool outside=false;
            for(int k=0;k<3;++k)
                if(std::max({a[k],b[k],c[k]})<region.lo[k]||std::min({a[k],b[k],c[k]})>region.hi[k])outside=true;
            if(outside)continue;
            auto footprint=crop({a,b,c},region.lo.x,region.lo.y,region.hi.x,region.hi.y);
            if(footprint.empty())continue;
            auto [low,high]=std::minmax_element(footprint.begin(),footprint.end(),[](V p,V q){return p.z<q.z;});
            if(high->z<region.lo.z||low->z>region.hi.z)continue;
            double area=det(b-a,c-a);
            if(std::abs(area)<1e-14){
                if(internal(a,b,region)||internal(b,c,region)||internal(c,a,region))
                    throw std::invalid_argument("Edge-on or degenerate face inside region. Change the projection or crop");
                continue;
            }
            if(std::abs(twiceArea(footprint))<1e-15)continue;
            if(sense*area<0.){++opposite;continue;}
            if(low->z<region.lo.z-1e-8||high->z>region.hi.z+1e-8)
                throw std::invalid_argument("The depth interval cuts a triangle. Isolate one complete surface");
            if(area<0)std::swap(b,c);
            auto edge=[&](V p,V q){
                if(!internal(p,q,region))return;
                Key forward{p.x,p.y,p.z,q.x,q.y,q.z},reverse{q.x,q.y,q.z,p.x,p.y,p.z};
                auto& counts=edges[std::min(forward,reverse)];
                if(++counts[reverse<forward]>1)
                    throw std::invalid_argument("Folded, overlapping or repeated scan triangle in selected region");
            };
            edge(a,b);edge(b,c);edge(c,a);
            selected.push_back({a,b,c});
        }
        if(selected.empty())throw std::invalid_argument("No surface inside the requested region");
        for(auto& [key,c]:edges)if(c[0]!=1||c[1]!=1)
            throw std::invalid_argument("Hole, seam or unpaired edge near projected ("+
                std::to_string(key[0])+", "+std::to_string(key[1])+"). Split the region. Do not fill unobserved holes");
    }
};

struct Fit {
    int n;
    std::vector<double> depth,coverage;
    double worst=0,maxAreaError=0;
    V worstPoint{};
    double& sample(int i,int j){return depth.at(i*n+j);}
    Fit(const Scan& mesh,const Region& r):n(r.nv+1),depth((r.nu+1)*n,std::numeric_limits<double>::quiet_NaN()),
                coverage(r.nu*r.nv,0.){
        auto range=[](double a,double b,double c,double start,double step,int cells){
            int lo=int(std::floor((std::min({a,b,c})-start)/step));
            int hi=int(std::ceil((std::max({a,b,c})-start)/step));
            return std::pair{std::clamp(lo,0,cells),std::clamp(hi,0,cells)};
        };
        for(auto [a,b,c]:mesh.selected){
            auto [i0,i1]=range(a.x,b.x,c.x,r.lo.x,r.du,r.nu);
            auto [j0,j1]=range(a.y,b.y,c.y,r.lo.y,r.dv,r.nv);
            V e=b-a,f=c-a;
            double total=det(e,f);
            for(int i=i0;i<=i1;i++)for(int j=j0;j<=j1;j++){
                V local{r.lo.x+i*r.du,r.lo.y+j*r.dv,0};
                double u=det(local-a,f)/total,v=det(e,local-a)/total;
                if(u < -1e-10||v < -1e-10||u+v>1+1e-10)continue;
                double z=a.z+e.z*u+f.z*v;
                auto& prev=sample(i,j);
                if(std::isfinite(prev)&&std::abs(prev-z)>1e-6)
                    throw std::invalid_argument("Multiple depth values at a grid point");
                prev=z;
            }
        }
        for(double z:depth)if(!std::isfinite(z))throw std::invalid_argument("Missing grid samples. Reduce the region");
        worstPoint=r.world({r.lo.x,r.lo.y,sample(0,0)});
        for(auto [a,b,c]:mesh.selected){
            auto [i0,i1]=range(a.x,b.x,c.x,r.lo.x,r.du,r.nu);
            auto [j0,j1]=range(a.y,b.y,c.y,r.lo.y,r.dv,r.nv);
            for(int i=i0;i<i1;i++)for(int j=j0;j<j1;j++){
                double x=r.lo.x+i*r.du,y=r.lo.y+j*r.dv;
                auto poly=crop({a,b,c},x,y,x+r.du,y+r.dv);
                if(poly.size()<3)continue;
                coverage[i*r.nv+j]+=std::abs(twiceArea(poly))*.5;
                double z00=sample(i,j),z10=sample(i+1,j),z01=sample(i,j+1),z11=sample(i+1,j+1);
                auto residual=[&](V p){
                    double u=(p.x-x)/r.du,v=(p.y-y)/r.dv;
                    double dz=mix(mix(z00,z10,u),mix(z01,z11,u),v)-p.z;
                    if(std::abs(dz)>std::abs(worst)){worst=dz;worstPoint=r.world(p);}
                    return dz;
                };
                // On a clipped triangle, bilinear minus affine has no strict
                // interior extremum. On a straight edge it is quadratic. Check
                // each endpoint and the stationary point, including diagonals.
                V p=poly.back();
                double start=residual(p);
                for(V q:poly){
                    double end=residual(q);
                    double k=(z11-z01-z10+z00)*(q.x-p.x)/r.du*(q.y-p.y)/r.dv;
                    if(k!=0){
                        double t=.5*(1+(start-end)/k);
                        if(t>0&&t<1)residual(p+(q-p)*t);
                    }
                    start=end;p=q;
                }
            }
        }
        for(double area:coverage)maxAreaError=std::max(maxAreaError,std::abs(area/(r.du*r.dv)-1));
        if(maxAreaError>1e-7)throw std::invalid_argument("Patch coverage failed. Check for gaps or overlapping layers");
        if(std::abs(worst)>r.tolerance)
            throw std::invalid_argument("Maximum depth deviation "+std::to_string(std::abs(worst))+
                " mm exceeds "+std::to_string(r.tolerance)+" mm near XYZ ("+std::to_string(worstPoint.x)+", "+
                std::to_string(worstPoint.y)+", "+std::to_string(worstPoint.z)+"). Reduce the pitch or window");
    }
};
} // namespace

static Json fitPatch(const fs::path& input,const Json& spec,const fs::path& dir,
                     const Region& r,const Scan& scan,Json source={}){
    if(fs::exists(dir)&&(!fs::is_directory(dir)||!fs::is_empty(dir)))
        throw std::invalid_argument("Use a new or empty directory for each surface patch");
    Fit fit(scan,r);
    fs::create_directories(dir);
    auto file=dir/"sampled-grid.csv";
    std::ofstream out(file);
    out.exceptions(std::ios::badbit|std::ios::failbit);
    out<<std::setprecision(17)<<"id,u,v,x_mm,y_mm,z_mm\n";
    for(int i=0;i<=r.nu;i++)for(int j=0;j<=r.nv;j++){
        auto p=r.world({r.lo.x+i*r.du,r.lo.y+j*r.dv,fit.sample(i,j)});
        out<<"s"<<i<<"_"<<j<<","<<i<<","<<j<<","<<p.x<<","<<p.y<<","<<p.z<<"\n";
    }
    out.close();
    auto result=surveyPatch(file,dir);
    auto p=fit.worstPoint;
    Json record={{"source_file",input.filename().string()},{"region",spec},
        {"input_triangles",scan.inputCount},{"selected_triangles",scan.selected.size()},
        {"depth_axis",std::string(1,"xyz"[r.w])},{"grid_points",fit.depth.size()},
        {"actual_grid_spacing_mm",{r.du,r.dv}},{"max_cell_fraction_error",fit.maxAreaError},
        {"max_absolute_depth_error_mm",std::abs(fit.worst)},{"signed_depth_error_there_mm",fit.worst},
        {"worst_input_point_mm",{p.x,p.y,p.z}},{"fit_verified",false},
        {"comparison","Bilinear grid minus triangle depth along the indicated axis. Computed before STEP serialization."},
        {"limits","Input geometry only. Scan quality, physical features, registration, uncertainty and installation remain unverified."}};
    if(!source.is_null()){
        record["panel"]=source;
        record["opposite_faces_omitted"]=scan.opposite;
        record["limits"]="Digital panel only. The opposite skin is excluded by winding. Gaps and overlaps in the selected face are rejected. Physical fit unverified.";
    }
    writeJson(dir/"deviation.json",record);
    auto stored=readJson(dir/"survey-patch.json");
    stored["description"]="Interpolated from registered STL. Check source_file and deviation.json. Physical fit unverified.";
    if(!source.is_null()){
        stored["description"]="One face of a reconstructed installed component. See deviation.json for identity and grid error. Physical fit unverified.";
        stored["panel"]=std::move(source);
    }
    stored["source_file"]=record["source_file"];
    writeJson(dir/"survey-patch.json",stored);
    result["description"]=stored["description"];
    result["deviation"]=std::move(record);
    return result;
}
Json scanPatch(const fs::path& input,const Json& spec,const fs::path& dir){
    Region r(spec);
    return fitPatch(input,spec,dir,r,Scan(input,r));
}

Json contact::panelPatch(const Selection& target,const std::string& view,const Json& spec,const fs::path& dir){
    if(target.members.size()!=1||target.description.at("kind")!="part")
        throw std::invalid_argument("Select one component by part ID for a panel patch");
    Region r(spec);
    const auto& [id,item]=*target.members.begin();
    auto source=Json{{"member",item.identity},{"selection",target.description},{"view",view}};
    return fitPatch(item.identity.value("stl",id),spec,dir,r,
                    Scan(item.solid(),r,axes(view).out),std::move(source));
}
} // namespace p2
