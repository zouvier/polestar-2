#pragma once
// Extract a product from THIS generator's AP214 output without a second
// surface translation. Preserve original entity numbers, spelling, units,
// colours and tolerances. This is deliberately not a general STEP parser.
// XDE reads both source and result independently in products.cpp.
#include <algorithm>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace verification {
class ProductRecords {
    using Id=uint32_t;
    using View=std::string_view;
    std::string text;
    std::vector<Id> offsets{0};
    std::vector<bool> visited;
    struct Roots { Id representation,category,style; };
    std::map<std::string,Roots> roots;

    static void check(bool ok){
        if(!ok)throw std::runtime_error("Unexpected AP214 record structure in P2 generator output");
    }
    static auto number(View s){
        Id id=0;
        const auto [p,err]=std::from_chars(s.begin(),s.end(),id);
        check(err==std::errc{}&&id>0);
        return std::pair<Id,size_t>{id,size_t(p-s.begin())};
    }
    View line(Id id)const{
        check(id&&size_t(id)+1<offsets.size());
        return View(text).substr(offsets[id],offsets[id+1]-offsets[id]);
    }
    View entity(Id id)const{
        auto value=line(id);
        auto split=value.find(" = ");
        check(split!=View::npos);
        return value.substr(split+3);
    }
    template<class Fn>
    static void eachRef(View value,Fn fn){
        bool quote=false;
        for(size_t i=0;i<value.size();++i){
            if(value[i]=='\'')quote=!quote; // A doubled quote restores the same state.
            if(!quote&&value[i]=='#'){
                auto [id,n]=number(value.substr(i+1));
                fn(id);
                i+=n;
            }
        }
        check(!quote);
    }
    std::vector<Id> links(Id id,View prefix,size_t n)const{
        auto value=entity(id);
        check(value.starts_with(prefix));
        std::vector<Id> out;
        eachRef(value,[&](Id ref){out.push_back(ref);});
        check(out.size()==n);
        return out;
    }
    static std::string name(View product){
        check(product.starts_with("PRODUCT("));
        auto start=product.find('\'');
        check(start!=View::npos);
        std::string out;
        for(size_t i=start+1;i<product.size();++i){
            if(product[i]=='\''){
                if(i+1>=product.size()||product[i+1]!='\'')return out;
                ++i;
            }
            out+=product[i];
        }
        throw std::runtime_error("Invalid product name");
    }
public:
    explicit ProductRecords(const std::filesystem::path& file){
        auto bytes=std::filesystem::file_size(file);
        check(bytes>0&&bytes<std::numeric_limits<Id>::max());
        text.resize(bytes);
        std::ifstream stream(file,std::ios::binary);
        check(bool(stream.read(text.data(),std::streamsize(bytes))));
        View doc(text);
        auto start=doc.find("\nDATA;\n#");
        auto end=doc.rfind("\nENDSEC;");
        check(start!=View::npos&&end!=View::npos&&start<end);
        std::vector<Id> defs;
        std::map<Id,Id> category,presentation;
        size_t pos=start+7;
        offsets.reserve(bytes/70);
        while(pos<=end){
            // Wrapped B-spline point lists can put a reference at column 1.
            auto delimiter=doc.find(";\n#",pos);
            auto next=delimiter==View::npos?end:delimiter+1;
            check(next>pos&&text[pos]=='#'&&text[next-1]==';');
            auto record=doc.substr(pos+1,next-pos-1);
            auto [id,n]=number(record);
            check(id==offsets.size()&&record.substr(n,3)==" = ");
            offsets.push_back(Id(pos));
            auto value=record.substr(n+3);
            if(value.starts_with("SHAPE_DEFINITION_REPRESENTATION("))defs.push_back(id);
            if(value.starts_with("PRODUCT_RELATED_PRODUCT_CATEGORY(")){
                eachRef(value,[&](Id product){check(category.emplace(product,id).second);});
            }
            if(value.starts_with("MECHANICAL_DESIGN_GEOMETRIC_PRESENTATION_REPRESENTATION(")){
                Id context=0;
                eachRef(value,[&](Id item){context=item;});
                check(context&&presentation.emplace(context,id).second);
            }
            pos=next+1;
        }
        offsets.push_back(Id(end+1));
        visited.resize(offsets.size());
        check(entity(1).starts_with("APPLICATION_PROTOCOL_DEFINITION("));
        size_t assemblies=0;
        for(Id sdr:defs){
            auto refs=links(sdr,"SHAPE_DEFINITION_REPRESENTATION(",2);
            Id rep=refs[1];
            if(entity(rep).starts_with("SHAPE_REPRESENTATION(")){
                ++assemblies;
                continue;
            }
            auto body=links(rep,"ADVANCED_BREP_SHAPE_REPRESENTATION(",3);
            check(entity(body[1]).starts_with("MANIFOLD_SOLID_BREP("));
            Id definition=links(refs[0],"PRODUCT_DEFINITION_SHAPE(",1).front();
            Id formation=links(definition,"PRODUCT_DEFINITION(",2).front();
            Id product=links(formation,"PRODUCT_DEFINITION_FORMATION(",1).front();
            Roots row{sdr,category.at(product),presentation.at(body.back())};
            check(roots.emplace(name(entity(product)),row).second);
        }
        check(assemblies==1&&roots.size()==presentation.size()&&roots.size()+1==category.size());
    }
    size_t write(const std::string& product,const std::filesystem::path& file){
        const auto& entry=roots.at(product);
        std::vector<Id> ids;
        auto append=[&](Id id){
            check(id&&size_t(id)+1<offsets.size());
            if(!visited[id]){
                ids.push_back(id);
                visited[id]=true;
            }
        };
        // Both category and colour reference a product from outside its
        // geometric dependency graph. Include their dependencies as well.
        for(Id seed:{Id(1),entry.representation,entry.category,entry.style})append(seed);
        for(size_t i=0;i<ids.size();++i)eachRef(entity(ids[i]),append);
        std::sort(ids.begin(),ids.end());
        std::ofstream stream(file,std::ios::binary);
        stream.exceptions(std::ios::failbit|std::ios::badbit);
        stream<<View(text).substr(0,offsets[1]);
        for(auto id:ids){
            stream<<line(id);
            visited[id]=false;
        }
        stream<<View(text).substr(offsets.back());
        stream.close();
        return ids.size();
    }
};
}
