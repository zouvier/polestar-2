#pragma once
#include "p2/assembly.hpp"
#include "p2/linkages.hpp"
#include <algorithm>
#include <bit>
#include <fstream>
#include <set>
#include <stdexcept>

// A deliberately narrow reader for the native exporter. No approximate
// welding, simplified shells, transformed nodes or external buffers.
namespace wheelSpeedTest {
using namespace p2;
inline void require(bool ok,std::string why){
    if(!ok)throw std::runtime_error(why);
}
struct Bounds {
    V lo{1.e8},hi{-1.e8};
    void add(V p){
        for(int k=0;k<3;++k){
            lo[k]=std::min(lo[k],p[k]);
            hi[k]=std::max(hi[k],p[k]);
        }
    }
    double gap(Bounds b)const{
        V d;
        for(int k=0;k<3;++k)d[k]=std::max({lo[k]-b.hi[k],b.lo[k]-hi[k],0.});
        return length(d);
    }
    Bounds pose(links::Rigid r)const{
        Bounds box;
        for(int i=0;i<8;++i)
            box.add(r.apply({i&1?lo.x:hi.x,i&2?lo.y:hi.y,i&4?lo.z:hi.z}));
        return box;
    }
};
inline Bounds bounds(const Solid& s){return {low(s),high(s)};}
inline double drift(Bounds a,Bounds b){return std::max(length(a.lo-b.lo),length(a.hi-b.hi));}
struct Glb {
    static_assert(std::endian::native==std::endian::little);
    std::ifstream in;
    Json doc;
    std::streamoff bin;
    std::map<std::string,const Json*> rows;
    std::map<std::string,Bounds> boxes;
    void read(void* data,size_t size){
        if(!in.read(static_cast<char*>(data),size))throw std::runtime_error("Short GLB");
    }
    uint32_t word(){uint32_t u;read(&u,4);return u;}
    const Json& primitive(const std::string& id)const{
        return doc.at("meshes").at(rows.at(id)->at("mesh").get<size_t>()).at("primitives").at(0);
    }
    const Json& info(const std::string& id)const{return rows.at(id)->at("extras");}
    template<class T> std::vector<T> block(size_t i){
        const auto& a=doc.at("accessors").at(i);
        const auto& v=doc.at("bufferViews").at(a.at("bufferView").get<size_t>());
        constexpr bool ints=std::is_same_v<T,uint32_t>;
        std::vector<T> data(a.at("count").get<size_t>()*(ints?1:3));
        require(a.at("type")== (ints?"SCALAR":"VEC3")&&a.at("componentType")== (ints?5125:5126)
                &&!a.contains("sparse")&&a.value("byteOffset",0)==0&&v.at("buffer")==0
                &&!v.contains("byteStride")&&data.size()*sizeof(T)==v.at("byteLength"),
                "Unexpected GLB accessor");
        in.seekg(bin+v.at("byteOffset").get<std::streamoff>());
        read(data.data(),data.size()*sizeof(T));
        return data;
    }
    static V mm(const float* p){return {1000.*p[0],-1000.*p[2],1000.*p[1]};}
    explicit Glb(const fs::path& path):in(path,std::ios::binary){
        require(in.good()&&word()==0x46546c67&&word()==2&&word()==fs::file_size(path),"GLB header");
        auto size=word();
        require(word()==0x4e4f534a&&size<fs::file_size(path),"JSON chunk");
        std::string json(size,' ');read(json.data(),size);
        doc=Json::parse(json);
        auto bytes=word();
        require(word()==0x004e4942&&bytes+size+28==fs::file_size(path),"BIN chunk");
        bin=in.tellg();
        auto& extras=doc.at("extras");
        require(extras.at("units")=="metre"&&extras.at("source_units")=="mm"&&
                extras.at("axes")=="source(X,Y,Z) to glTF(X,Z,-Y)"&&extras.at("fit_verified")==false,
                "Model frame");
        for(auto& node:doc.at("nodes")){
            for(auto key:{"matrix","rotation","translation","scale"})
                require(!node.contains(key),"Unexpected node transform");
            if(!node.contains("mesh"))continue;
            std::string id=node.at("extras").at("component_id");
            require(rows.emplace(id,&node).second,"Duplicate "+id);
            auto j=primitive(id).at("attributes").at("POSITION").get<size_t>();
            auto points=block<float>(j);
            Bounds box;
            for(size_t k=0;k<points.size();k+=3)box.add(mm(&points[k]));
            boxes.emplace(id,box);
        }
        require(rows.size()==doc.at("meshes").size(),"Missing GLB node");
    }
    Solid solid(const std::string& id,bool normals=false){
        auto& p=primitive(id);
        auto xyz=block<float>(p.at("attributes").at("POSITION"));
        auto ix=block<uint32_t>(p.at("indices"));
        std::vector<float> ns;
        if(normals){
            ns=block<float>(p.at("attributes").at("NORMAL"));
            require(ns.size()==xyz.size(),"Normal count");
        }
        Mesh m;
        std::map<std::array<float,3>,uint64_t> ids;
        std::vector<uint64_t> map;
        for(size_t j=0;j<xyz.size();j+=3){
            auto [it,newPoint]=ids.emplace(std::array{xyz[j],xyz[j+1],xyz[j+2]},ids.size());
            if(newPoint){
                V v=mm(&xyz[j]);
                m.vertProperties.insert(m.vertProperties.end(),{v.x,v.y,v.z});
            }
            map.push_back(it->second);
            if(normals)require(std::abs(length(mm(&ns[j]))-1000.)<.001,"Nonunit GLB normal");
        }
        for(auto i:ix)m.triVerts.push_back(map.at(i));
        for(size_t j=0;j<ix.size();j+=3){
            auto v=[&](size_t i){return mm(&xyz.at(ix.at(j+i)*3));};
            auto n=cross(v(1)-v(0),v(2)-v(0));
            if(!(length(n)>0.))throw std::runtime_error("Collapsed GLB face "+id);
            if(normals){
                V avg{};
                for(int i=0;i<3;++i)avg+=mm(&ns.at(ix.at(j+i)*3));
                require(dot(avg,n)>0.,"Reversed GLB normal "+id);
            }
        }
        auto s=checked(Solid(m),id);
        require(s.NumTri()*3==ix.size()&&drift(bounds(s),boxes.at(id))<1.e-6,"Mesh drift "+id);
        return s;
    }
};
}
