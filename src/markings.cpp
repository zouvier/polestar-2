#include "p2/rim.hpp"
#include "p2/inflation.hpp"
#include "p2/seat.hpp"
#include <memory>
#include <map>
#include <set>
#include <algorithm>
#include <manifold/cross_section.h>
#include <manifold/polygon.h>
#include <cmath>
#include <string_view>

namespace p2 {
namespace {
// Reconstructed two-line graphic. These are hand-drawn strokes, in
// fractions of the cap height. No font, decal cutter file or texture
// is needed. The relief exaggerates the ink for the mesh inspector.
using std::string_view;
Poly curve(Poly p,P a,P b,P c){
    auto o=p.back();
    constexpr int steps=9;
    for(int i=1;i<=steps;++i){
        double t=double(i)/steps,s=1.-t;
        p.push_back(o*(s*s*s)+a*(3.*t*s*s)+b*(3.*s*t*t)+c*(t*t*t));
    }
    return p;
}
Solid path(Poly p,double w=.112){
    auto ink=stroke(p,w);
    std::reverse(ink.begin(),ink.end());
    return Solid::Extrude(manifold::CrossSection(ink).Simplify(.0009).ToPolygons(),1.);
}
Solid bar(double x,double y,double a,double b){return prism(rect(x,y,a,b),0.,1.);}
Solid bulb(P c,P r,P stroke){
    return prism(ellipse(c,r,40),0.,1.)-prism(ellipse(c,r-stroke,40),-1.,3.);
}
Solid letter(char ch){
    switch(ch){
    case 'P':{
        Poly p=curve({{0,0},{0,1},{.383,1}},{.595,1},{.696,.88},{.696,.709});
        p=curve(p,{.696,.514},{.57,.412},{.386,.412});
        p.insert(p.end(),{{.129,.412},{.129,0}});
        Poly q=curve({{.129,.517},{.129,.895},{.37,.895}},{.515,.895},{.563,.819},{.563,.709});
        q=curve(q,{.563,.589},{.503,.517},{.37,.517});
        return prism(p,0,1)-prism(q,-1,3);
    }
    case 'o':return bulb({.336,.358},{.334,.372},{.118,.101});
    case 'l':return bar(0,0,.112,1.);
    case 'e':{
        Poly e=curve({{.60,.212}},{.555,.08},{.472,.035},{.34,.035});
        e=curve(e,{-.035,.035},{-.034,.68},{.34,.68});
        e=curve(e,{.50,.68},{.594,.549},{.594,.397});
        e.push_back({.595,.377});e.push_back({.089,.377});
        return path(e,.108);
    }
    case 's':{
        Poly s=curve({{.534,.51}},{.512,.745},{.075,.73},{.075,.525});
        s=curve(s,{.075,.319},{.549,.445},{.549,.206});
        s=curve(s,{.549,-.012},{.092,-.024},{.052,.216});
        return path(s,.111);
    }
    case 't':{
        auto t=curve({{.159,.902},{.159,.163}},{.159,.055},{.208,.043},{.331,.058});
        return path(t)+bar(.002,.613,.327,.712);
    }
    case 'a':{
        auto a=curve({{.082,.503}},{.087,.718},{.536,.748},{.536,.54});
        a=curve(a,{.536,.34},{.063,.497},{.063,.194});
        a=curve(a,{.063,-.024},{.438,.006},{.538,.206});
        auto end=curve({{.536,.547},{.536,.145}},{.536,.058},{.56,.047},{.63,.052});
        return path(a,.103)+path(end,.11);
    }
    case 'r':return bar(0.,0.,.112,.715)+
            path(curve({{.063,.342}},{.071,.591},{.181,.678},{.364,.674}),.114);
    case '2':{
        auto p=curve({{.07,.69}},{.069,.998},{.604,1.054},{.604,.728});
        p=curve(p,{.604,.425},{.095,.418},{.061,.058});
        p.push_back({.655,.058});
        return path(p,.118);
    }
    case '7':{
        auto p=curve({{.005,.933},{.626,.933}},{.391,.675},{.232,.377},{.207,.0});
        return path(p,.118);
    }
    case '8':return bulb({.335,.735},{.293,.262},{.118,.099})+
                    bulb({.335,.281},{.335,.292},{.12,.106});
    case 'k':return bar(0.,0.,.112,1.)+path({{.076,.282},{.558,.733}},.108)+
                    path({{.263,.462},{.60,.017}},.125);
    case 'W':return prism({{.0,1.},{.131,1.},{.322,.173},{.518,1.},{.657,1.},
            {.852,.176},{1.047,1.},{1.176,1.},{.917,0.},{.791,0.},{.586,.83},{.387,0.},{.253,0.}},0,1);
    case 'h':{
        auto p=curve({{.064,.335}},{.064,.733},{.527,.8},{.527,.503});p.push_back({.527,0});
        return bar(0.,0.,.112,1.)+path(p);
    }
    case 'E':return prism({{0.,0.},{.646,0.},{.646,.109},{.13,.109},{.13,.47},
                {.601,.47},{.601,.576},{.13,.576},{.13,.892},{.636,.892},{.636,1.},{0.,1.}},0.,1.);
    case 'n':{
        auto p=curve({{.064,.352}},{.064,.733},{.553,.81},{.553,.501});p.push_back({.553,0});
        return bar(0.,0.,.112,.715)+path(p);
    }
    case 'i':return bar(0.,0.,.115,.715)+bar(0.,.866,.115,1.);
    case 'd':return bulb({.321,.358},{.321,.37},{.115,.1})+bar(.535,0.,.649,1.);
    case 'g':{
        auto p=curve({{.572,.346}},{.572,.067},{.628,-.216},{.306,-.216});
        p=curve(p,{.175,-.216},{.091,-.17},{.076,-.083});
        return bulb({.313,.364},{.313,.364},{.115,.1})+bar(.515,.287,.628,.715)+path(p,.11);
    }
    case '/':return path({{.04,-.02},{.373,1.02}},.088);
    case '3':{
        auto p=curve({{.069,.72}},{.08,1.008},{.59,1.03},{.59,.738});
        p=curve(p,{.59,.594},{.487,.529},{.319,.529});
        auto q=curve({{.263,.528}},{.505,.528},{.623,.476},{.623,.285});
        q=curve(q,{.623,-.032},{.061,-.047},{.055,.296});
        return path(p)+path(q,.119);
    }
    case 'p':return letter('d').Rotate(0.,0.,180.).Translate({.651,.717,0.});
    case '0':return bulb({.344,.5},{.342,.512},{.131,.119});
    case '4':return bar(.437,0.,.559,.985)+bar(.018,.238,.705,.356)+
        prism({{.018,.354},{.437,.985},{.553,.985},{.142,.328},{.018,.316}},0.,1.);
    case '6':return letter('9').Rotate(0.,0.,180.).Translate({.65,1.,0.});
    case 'L':return bar(0.,0.,.133,1.)+bar(.0,0.,.594,.12);
    case 'X':return prism({{0.,0.},{.161,0.},{.789,1.},{.624,1.}},0.,1.)+
             prism({{.627,0.},{.79,0.},{.159,1.},{0.,1.}},0.,1.);
    case 'R':return letter('P')+path({{.394,.469},{.677,.031}},.136);
    case 'c':return letter('C').Scale({.785,.735,1.});
    case 'O':return bulb({.416,.5},{.412,.515},{.14,.117});
    case 'T':return bar(0.,.883,.765,1.)+bar(.317,0.,.45,.94);
    case 'D':{
        auto p=curve({{0.,0.},{.31,0.}},{.679,0.},{.768,.215},{.768,.50});
        p=curve(p,{.768,.785},{.679,1.},{.31,1.});
        p.push_back({0.,1.});
        auto q=curve({{.136,.119},{.321,.119}},{.52,.119},{.628,.211},{.628,.5});
        q=curve(q,{.628,.789},{.52,.881},{.321,.881});
        q.push_back({.136,.881});
        return prism(p,0.,1.)-prism(q,-.5,2.);
    }
    case 'U':{
        auto p=curve({{.066,1.},{.066,.347}},{.066,.159},{.166,.058},{.377,.058});
        p=curve(p,{.579,.058},{.682,.159},{.682,.347});
        p.push_back({.682,1.});
        return path(p,.132);
    }
    case 'S':return letter('s').Scale({1.24,1.361,1.});
    case 'I':return bar(0.,0.,.148,1.);
    case 'N':return bar(0.,0.,.127,1.)+bar(.58,0.,.707,1.)+
        prism({{0.,1.},{.148,1.},{.701,0.},{.553,0.}},0.,1.);
    case 'C':{
        auto p=curve({{.694,.737}},{.627,1.058},{.061,1.048},{.061,.498});
        return path(curve(p,{.061,-.03},{.604,-.08},{.709,.25}),.125);
    }
    case '1':return bar(.236,0.,.369,1.)+path({{.016,.751},{.305,.937}},.116);
    case '9':{
        auto p=curve({{.598,.686}},{.63,.277},{.526,.065},{.325,.065});
        p=curve(p,{.194,.065},{.106,.113},{.082,.24});
        return bulb({.327,.678},{.329,.33},{.125,.115})+path(p,.121);
    }
    case '5':{
        auto p=curve({{.626,.93},{.162,.93},{.095,.467}},{.313,.699},{.618,.611},{.618,.318});
        p=curve(p,{.618,-.021},{.15,-.04},{.071,.231});
        return path(p,.119);
    }
    default:throw std::logic_error("Unexpected decal character");
    }
}
constexpr double raised=.080,base=.19,offset=.16;
manifold::Polygons label(bool plaque){
    std::vector<Solid> print;
    double left=plaque?-15.28:-63.;
    auto text=[&](string_view row,double length,double z){
        std::vector<Solid> line;
        double cursor=0.;
        for(auto ch:row){
            if(ch==' '){cursor+=.151;continue;}
            auto shape=letter(ch);
            auto hi=high(shape).x,lo=low(shape).x;
            line.push_back(shape.Translate({cursor-lo,0.,0.}));
            cursor+=hi-lo+.087;
        }
        print.push_back(unite(line).Scale({length/(cursor-.087),plaque?4.17:15.4,raised+.046}).Translate({left,z,base-.046}));
    };
    if(plaque){
        text("Polestar",19.83,.17);
        text("Engineered",28.12,-11.48);
        print.push_back(prism(rect(left,-3.73,left+5.77,-3.31),base-.046,raised+.046));
    }else{
        text("Polestar 2",76.,6.35);
        text("78 kWh / 335 kW",126.,-20.35);
        print.push_back(prism(rect(left,-.52,-44.1,.87),base-.046,raised+.046));
    }
    return manifold::CrossSection(unite(print).Slice(base+raised*.41)).Simplify(plaque?.012:.039).ToPolygons();
}

// A matching triangle under every painted or bare patch keeps the
// backing continuous on the curved door. The subdivisions on the ink
// sidewalls coincide with those on both faces.
Solid conform(manifold::Polygons ink,bool plaque,const std::function<V(P,double)>& install){
    Net net;
    double chord=plaque?1.78:3.82;
    auto walls=[&](Poly& loop,double bottom,double height){
        Poly edge;
        for(size_t i=0;i<loop.size();++i){
            auto a=loop[i],b=loop[(i+1)%loop.size()];
            int n=int(std::ceil(length(a-b)/(chord*.77)));
            for(int j=0;j<n;++j)edge.push_back(a+(b-a)*(double(j)/n));
        }
        loop=std::move(edge);
        for(size_t i=0;i<loop.size();++i){
            auto a=loop[i],b=loop[(i+1)%loop.size()];
            if(plaque&&bottom==0.){
                // Rounded enamel edge. The ink and backing retain the
                // same boundary curve at the ends of the short roll.
                P u=a,v=b;
                double z=bottom;
                for(auto q:Poly{{.14,.22},{.37,.42},{.47,.65},{.44,.76},{.28,.92},{0.,1.}}){
                    auto roll=[&](P p){return p+q.x*P{p.x/20.5,p.y/17.2};};
                    P f=roll(a),g=roll(b);
                    double next=q.y*height;
                    net.quad(install(u,z),install(v,z),install(g,next),install(f,next));
                    u=f;v=g;z=next;
                }
            }else net.quad(install(a,bottom),install(b,bottom),install(b,height),install(a,height));
        }
    };
    auto surface=[&](const manifold::Polygons& loops,double z){
        Poly vertices;
        for(auto& p:loops)vertices.insert(vertices.end(),p.begin(),p.end());
        auto split=[&](auto&& self,P a,P b,P c)->void{
            double u=length(a-b),v=length(b-c),w=length(c-a);
            if(std::max({u,v,w})>chord){
                if(v>u&&v>=w){P m=(b+c)*.5;self(self,b,m,a);self(self,m,c,a);}
                else if(w>u){P m=(a+c)*.5;self(self,c,m,b);self(self,m,a,b);}
                else{P m=(a+b)*.5;self(self,a,m,c);self(self,m,b,c);}
                return;
            }
            net.quad(install(a,z),install(b,z),install(c,z),install(a,z));
            net.quad(install(a,0),install(c,0),install(b,0),install(a,0));
        };
        auto faces=manifold::Triangulate(loops,-1.,false);
        // The long blank runs between the text rows can contain very thin
        // triangles after subdivision. At millimetre STL precision their
        // projections can invert on the curved substrate. Improve interior
        // diagonals in the plane, keeping the glyph boundaries fixed.
        auto quality=[&](int a,int b,int c){
            P u=vertices[b]-vertices[a],v=vertices[c]-vertices[a],w=u-v;
            return (u.x*v.y-u.y*v.x)/(dot(u,u)+dot(v,v)+dot(w,w));
        };
        if(!plaque)for(int pass=0;pass<64;++pass){
            std::map<std::pair<int,int>,std::pair<int,int>> seen;
            std::set<int> changed;
            for(int i=0;i<int(faces.size());++i)for(int e=0;e<3;++e){
                int a=faces[i][e],b=faces[i][(e+1)%3],c=faces[i][(e+2)%3];
                auto it=seen.find({b,a});
                if(it==seen.end()){seen[{a,b}]={i,c};continue;}
                auto [j,d]=it->second;
                if(changed.contains(j))continue;
                double before=std::min(quality(a,b,c),quality(b,a,d));
                double after=std::min(quality(c,a,d),quality(d,b,c));
                if(after>before+1.e-9&&after>0.){
                    faces[i]={c,a,d};
                    faces[j]={d,b,c};
                    changed.insert(i);changed.insert(j);
                    break;
                }
            }
            if(changed.empty())break;
        }
        for(auto t:faces)split(split,vertices[t.x],vertices[t.y],vertices[t.z]);
    };
    auto border=plaque?rect(-20.5,-17.2,20.5,17.2,1.36,7):rect(-68.,-24.9,68.,25.9,1.64,5);
    walls(border,0.,base);
    manifold::Polygons field{border};
    for(auto& p:ink){
        walls(p,base,base+raised);
        field.emplace_back(p.rbegin(),p.rend());
    }
    surface(field,base);
    surface(ink,base+raised);
    return net.solid("Decal");
}
} // namespace

Solid seat::dateStamp(bool left){
    auto row=[&](string_view name,double height){
        double len=0.;
        std::vector<Solid> letters;
        for(auto c:name){
            auto glyph=letter(c);
            letters.push_back(glyph.Translate({len-low(glyph).x,0.,0.}));
            len+=high(glyph).x-low(glyph).x+.126;
        }
        return unite(letters).Scale({13.65/(len-.126),4.54,.36})
            .Translate({-6.825,height,1.18}).Rotate(90);
    };
    auto stamp=row("SINCE",-23.47)+row("1959",-29.28);
    return left?stamp.Mirror({1.,0.,0.}):stamp;
}

void addDoorMarkings(Model& car){
    auto blank=label(false);
    for(int side:{-1,1}){
        std::string end=side<0?" L":" R";
        auto it=std::find_if(car.parts.begin(),car.parts.end(),[&](const auto& p){return p.name=="Front door"+end;});
        if(it==car.parts.end())throw std::logic_error("Missing decal substrate");
        auto skin=it->solid;
        auto seat=[skin,side](double x,double z){
            return surfacePoint(skin,{x,side*965.,z},{x,side*740.,z}).y;
        };
        auto ink=conform(blank,false,[&](P v,double thickness){
            double x=1569.2-side*v.x,z=414.6+v.y+.0128*(x-1569.2);
            return V{x,seat(x,z)+side*(offset+thickness),z};
        });
        car.add("Markings","Front door power decal"+end,Paint,ink,Print::Skip,
                "US MY24 configuration, reconstructed two-line door marking. Film, position and raised ink inferred");
        car.parts.back().tone=[seat,side](V p,V)->uint8_t{
            return (p.y-seat(p.x,p.z))*side > offset+base+raised*.5?5:255;
        };
    }
}
void addEngineeredPlaque(Model& car,const rim::Face& face){
    // Letter heights and offsets from the MY24 Polestar close-up.
    // Nominal depth applies only to the unmarked part of the tablet.
    using Key=std::array<int,3>;
    auto key=[](V p)->Key{return {int(std::lround(1000*p.x)),int(std::lround(1000*p.y)),int(std::lround(1000*p.z))};};
    auto lettering=std::make_shared<std::set<Key>>();
    auto plaque=conform(label(true),true,[&](P uv,double layer){
        auto p=face.point({137.5-uv.x,671.5+uv.y},layer>=base?2.55+layer-base:mix(.75,2.55,layer/base));
        if(layer>base+.01)lettering->insert(key(p));
        return p;
    });
    car.add("SmartZone","Performance plaque",PlaqueWhite,plaque,Print::Skip,
        "MY24 Polestar Engineered plaque. Placement, outline and ink relief estimated from front and detail views");
    car.parts.back().tone=[lettering,key](V p,V)->uint8_t{return lettering->contains(key(p))?8:255;};
}
// An annular mask for the side of the casing. The markings form part
// of the rubber. No texture, floating text or mirrored letters.
manifold::Polygons inflation::legend(const Wheel& w,bool stock){
    manifold::Polygons ink;
    double radius=w.rimRadius(),h=w.radius()-radius;
    auto row=[&](double centre,double arc,double baseline,double height,const std::string& words){
        std::vector<Solid> run;
        double cursor=0.;
        for(char ch:words){
            if(ch==' '){cursor+=.318;continue;}
            auto shape=letter(ch);
            run.push_back(shape.Translate({cursor-low(shape).x,0.,0.}));
            cursor+=high(shape).x-low(shape).x+.108;
        }
        auto loops=manifold::CrossSection(unite(run).Slice(.422)).Simplify(.0029).ToPolygons();
        for(auto& path:loops){
            Poly p;
            for(size_t j=0;j<path.size();j++){
                P a=path[j],d=path[(j+1)%path.size()]-a;
                int n=int(std::ceil(length(d)*height*h/4.5));
                for(int k=0;k<n;k++){
                    auto q=a+d*(double(k)/n);
                    double theta=centre*deg+arc*(q.x/(cursor-.108)-.5)/(radius+baseline*h);
                    p.push_back(polar(radius+(baseline+height*q.y)*h,theta));
                }
            }
            ink.emplace_back(p.rbegin(),p.rend());
        }
    };
    auto code=[](double n){return std::to_string(int(std::lround(n)));};
    std::string dims=code(w.section)+"/"+code(w.aspect)+" R"+code(w.inches);
    row(3.,stock?231.:191.,.43,.168,dims+(stock?" XL":""));
    if(stock){
        row(113.,243.,.429,.167,"Continental");
        row(233.,265.,.437,.154,"SportContact 6");
        row(21.,73.,.292,.066,"OUTSIDE");
        row(-1.,99.,.292,.066,dims);
        // Small tapered checks at the edges of the letter panels.
        for(double centre:{56.,167.,300.}){
            for(int j=-7;j<=7;j++){
                double k=1.-std::abs(j)/9.;
                for(int l=-2;l<=2;l++)if((j+l)%2==0){
                    double m=(k*.88+.12)*(.88-.095*std::abs(l));
                    double angle=centre*deg+j*.0176;
                    double r=radius+(.507+.043*l)*h;
                    auto& diamond=ink.emplace_back();
                    for(auto q:rect(-2.6,-2.07,2.6,2.07,.33,2))
                        diamond.push_back(polar(r+q.y*m,angle-q.x*m/r));
                }
            }
        }
    }
    return manifold::CrossSection(ink).Simplify(.017).ToPolygons();
}
} // namespace p2
