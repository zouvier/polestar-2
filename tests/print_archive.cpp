// Small single-solid and separate-component fixtures. No vehicle build required.
#include "p2/assembly.hpp"
#include <zlib.h>
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <string_view>

namespace {
using namespace p2;
void require(bool ok,const char* why){
    if(!ok)throw std::runtime_error(why);
}
template<class F> void reject(F fn){
    try{fn();}catch(const std::exception&){return;}
    throw std::runtime_error("Expected rejection");
}
struct Folder {
    fs::path path="print-archive-"+std::to_string(std::random_device{}());
    Folder(){require(fs::create_directory(path),"Reserve test directory");}
    ~Folder(){std::error_code ec;fs::remove_all(path,ec);}
};
std::string bytes(const fs::path& file){
    std::ifstream in(file,std::ios::binary);
    in.exceptions(std::ios::badbit|std::ios::failbit);
    return {std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()};
}

// Independent one-shot compression with this platform's zlib. Compare packed
// bytes too, so a flush or a data descriptor cannot silently change exports.
std::string unpack(std::string_view packed,uint32_t size,uint32_t crc){
    require(size>0&&size<2000000&&packed.size()<2000000,"Fixture size");
    std::string plain(size+1,'\0');
    z_stream z{};
    z.next_in=reinterpret_cast<Bytef*>(const_cast<char*>(packed.data()));
    z.avail_in=uInt(packed.size());
    z.next_out=reinterpret_cast<Bytef*>(plain.data());
    z.avail_out=uInt(plain.size());
    require(inflateInit2(&z,-MAX_WBITS)==Z_OK,"Inflate init");
    int rc=inflate(&z,Z_FINISH);
    require(inflateEnd(&z)==Z_OK&&rc==Z_STREAM_END&&z.total_out==size&&!z.avail_in,"Inflate");
    plain.resize(size);
    auto raw=reinterpret_cast<Bytef*>(plain.data());
    require(crc32(0,raw,size)==crc,"Wrong CRC");
    std::string expected(packed.size()+1,'\0');
    z={};
    require(deflateInit2(&z,6,Z_DEFLATED,-MAX_WBITS,8,Z_DEFAULT_STRATEGY)==Z_OK,"Deflate init");
    z.next_in=raw;z.avail_in=size;
    z.next_out=reinterpret_cast<Bytef*>(expected.data());z.avail_out=uInt(expected.size());
    rc=deflate(&z,Z_FINISH);
    require(deflateEnd(&z)==Z_OK&&rc==Z_STREAM_END&&!z.avail_in,"Deflate");
    expected.resize(z.total_out);
    require(expected==packed,"Raw DEFLATE bytes changed");
    return plain;
}
std::string inspect(std::string_view data){
    auto field=[&](size_t offset,size_t width=4){
        uint32_t x=0;
        for(size_t i=0;i<width;i++)x|=uint32_t(uint8_t(data.at(offset+i)))<<(8*i);
        return x;
    };
    require(data.size()>22&&data.size()<6000000,"Fixture length");
    const size_t end=data.size()-22;
    require(field(end)==0x06054b50&&field(end+4)==0&&field(end+8)==0x00030003&&
            field(end+20,2)==0,"End of directory");
    size_t pos=0,cd=field(end+16);
    require(cd<=end&&field(end+12)==end-cd,"Directory location");
    std::string result;
    for(std::string_view name:{"[Content_Types].xml","_rels/.rels","3D/3dmodel.model"}){
        require(field(pos)==0x04034b50&&field(pos+4)==20&&field(pos+8)==8&&field(pos+12,2)==33&&
                field(pos+26)==name.size()&&data.substr(pos+30,name.size())==name,"Local header");
        require(field(cd)==0x02014b50&&field(cd+4,2)==20&&data.substr(cd+6,26)==data.substr(pos+4,26)&&
                field(cd+32)==0&&field(cd+36)==0&&field(cd+40,2)==0&&field(cd+42)==pos&&
                data.substr(cd+46,name.size())==name,"Central header");
        size_t start=pos+30+name.size(),packed=field(pos+18);
        result=unpack(data.substr(start,packed),field(pos+22),field(pos+14));
        pos=start+packed;cd+=46+name.size();
    }
    require(pos==field(end+16)&&cd==end,"Unexpected bytes or missing record");
    return result;
}
} // namespace

int main()try{
    Folder dir;
    const auto file=dir.path/"sample.3mf";
    auto solid=ellipsoid({12.45,-3.75,0},{2,3,5},48);
    write3mf(file,solid,1,true);
    const auto gauge=bytes(file);
    require(inspect(gauge).find("1:1 reference gauge")!=std::string::npos,"Gauge metadata");
    Model m;
    m.add("Panels","Front door \"A\" & <B> L",Paint,solid);
    m.add("Clearance study","Sample",Gold,box({0,0,0},{3,4,5}));
    writeAssembly3mf(file,m,1./24);
    const auto valid=bytes(file);
    auto xml=inspect(valid);
    require(xml.size()>65536&&xml.find("unit=\"millimeter\"")!=std::string::npos&&
            xml.find("Front door &quot;A&quot; &amp; &lt;B&gt; L")!=std::string::npos&&
            xml.find("partnumber=\"clearance-study-sample\"")!=std::string::npos,"Assembly XML");
    writeAssembly3mf(file,m,1./24);
    require(bytes(file)==valid,"Non-deterministic assembly");
    auto corrupt=valid;
    corrupt[14]^=1;
    reject([&]{inspect(corrupt);});
    reject([&]{inspect(std::string_view(valid).substr(0,valid.size()-1));});
    reject([&]{writeAssembly3mf(file,{});});
    reject([&]{write3mf(file,Solid{});});
    m.parts.back().solid=Solid{}; // fail after the first mesh has streamed
    reject([&]{writeAssembly3mf(file,m);});
    require(bytes(file)==valid,"Prior output changed");
    fs::remove(file);
    reject([&]{writeAssembly3mf(file,m);});
    require(fs::is_empty(dir.path),"Partial archive or staging file left behind");
    std::cout<<"3MF headers, raw streams and atomic replacement passed\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
