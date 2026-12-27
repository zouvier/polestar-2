#include "lamp_retention.hpp"
#include "p2/smartzone.hpp"
#include "front_sections.hpp"
#include "p2/rim.hpp"
#include <cmath>

namespace p2 {
void addEngineeredPlaque(Model&,const rim::Face&);
namespace {
using rim::Opening;
struct Lamps{
    Opening head,tail,screen;
    static const Loop& size(const Loop& array,size_t n){
        if(array.size()!=n)throw std::logic_error("Aperture changed from "+std::to_string(n)+" to "+std::to_string(array.size())+". Recheck lamp lands");
        return array;
    }
    explicit Lamps(const FasciaOpenings& e):
        head(size(e.headlampR,288),16,150,161,-2,{-.76,.65,0},686.),
        tail(size(e.tailLampR,276),0,143,160,-41,{.62,.78,0},482.),
        screen(size(e.shield,390),-112,112,143,-143,{-1.,0,0},990.){}
};
// A lower bar and two upper wings end at the hatch split. The adjacent
// reversing units remain on the quarters when the hatch is removed.
void hatchLights(std::vector<BodyPanel>& parts,const Skin& skin){
    Project rear{skin.raw,View::Tail};
    for(bool upper:{false,true}){
        std::string name=upper?"Liftback upper light R":"Liftback light bar";
        Patch plaque{name,{},false},housing{name+" back",{},false};
        int n=upper?32:98;
        for(int i=0;i<n;i++){
            auto& row=plaque.poles.emplace_back();
            auto& wall=housing.poles.emplace_back();
            double u=greville(i,n);
            for(int j=0;j<8;j++){
                double v=greville(j,8);
                double y=upper?mix(394.-43.*v,621.,u):mix(-621.,621.,u);
                double z=upper?mix(963.+9.*ease((.26-u)/.26),1001.,v):
                               mix(822.5,857.,v);
                double fade=ease((std::abs(y)-522.)/97.);
                double a=10.5+2.2*v*(1.-v)-4.6*fade;
                double seat=upper?liftbackRelief(y,971.)*.42:0.;
                row.push_back(rear.point({y,z},a-seat));
                double h=upper?liftbackRelief(y,971.):3.3;
                wall.push_back(rear.point({y,z},3.35-h));
            }
        }
        BodyPanel part{name,closeSheet(plaque,housing)};
        if(upper)rim::pair(parts,std::move(part));else parts.push_back(std::move(part));
    }
    // Each moving lamp has a dark inner return around the end of
    // the painted central panel. Keep it independent of the fixed pod.
    Patch edging{"Liftback light return R",{},false};
    for(P r:Poly{{857.65,542.},{858.2,570.},{859.5,595.},{860.7,604.},{864.,610.},
            {868.,612.},{881.,612.},{933.,612.},{950.,612.},{955.,610.},
            {958.,605.},{960.,595.},{961.2,564.},{962.3,540.}}){
        auto& row=edging.poles.emplace_back();
        for(int i=0;i<=10;i++){
            double u=greville(i,11),y=mix(r.y,621.,u);
            double h=6.1+.8*std::sin(u*pi);
            row.push_back(rear.point({y,r.x},h-liftbackRelief(y,r.x)*.60));
        }
    }
    rim::pair(parts,{edging.name,closeSheet(edging,{-2.7,0.,0.})});
    Patch cap{"Liftback light edge R",{},false};
    for(P c:Poly{{621.41,5.4},{621.68,6.27},{622.71,6.39},{624.84,6.25},{625.7,5.55},{625.87,4.12}}){
        auto& row=cap.poles.emplace_back();
        for(int i=0;i<41;i++){
            double z=mix(822.84,1000.74,greville(i,41));
            row.push_back(rear.point({c.x,z},c.y));
        }
    }
    rim::pair(parts,{cap.name,closeSheet(cap,{-2.96,0.,0.})});
}
void shieldPanels(std::vector<BodyPanel>& parts,const Opening& opening){
    // Two replaceable painted mouldings. Run the outer rail continuously
    // around each corner. Its narrow ends climb beside the upper panel.
    auto at=[&](double a,double h,double stand){
        double t=.5+a/990.;
        auto low=opening.bottom(t),high=opening.top(t);
        auto p=opening.base(t,(h-low.z)/(high.z-low.z));
        p.x-=stand;
        return p;
    };
    Patch rail{"Lower shield surround",{},false};
    struct Bend{double outer,lower,inner,upper;};
    // Relative coordinates along the aperture, heights in model space.
    // The return curls towards the cassette across the width of the trim.
    std::vector<Bend> sections;
    for(int i=0;i<=42;++i){
        double a=i*10.;
        auto b=opening.bottom(.5+a/990.).z;
        sections.push_back({a,b+5.4,a,b+31.3+1.4*ease((a-385.)/35.)});
    }
    for(auto k:std::vector<Bend>{
        {430.,585.3,430.,613.4},{440.,591.58,440.,620.7},
        {450.,598.33,450.,628.7},{460.,605.62,459.,636.5},
        {470.,612.45,466.,643.1},{480.,617.47,469.2,647.3},
        {484.,620.5,471.4,651.2},{486.9,626.,472.3,655.6},
        {487.6,633.,473.0,662.},{488.,643.,473.7,671.},
        {488.,658.,474.4,682.},{488.,681.,475.3,697.},
        {488.,704.,476.4,716.},{488.,723.,477.4,733.},
        {488.,739.,478.1,743.},{488.,747.5,478.5,747.4}})
        sections.push_back(k);
    for(int i=-int(sections.size())+1;i<int(sections.size());++i){
        auto k=sections[std::abs(i)];
        auto& row=rail.poles.emplace_back();
        for(int j=0;j<11;++j){
            double v=greville(j,11);
            double a=std::copysign(mix(k.outer,k.inner,v),double(i));
            row.push_back(at(a,mix(k.lower,k.upper,v),1.8+2.8*std::sin(pi*v)));
        }
    }
    // Turn the hidden edge toward the bumper. The return follows the
    // lower lip and rolls outboard as the trim turns up the sides.
    // Keep the painted front, vent and cassette mounting lands unchanged.
    auto skirt=rail;
    skirt.name+=" inside";
    for(auto& row:skirt.poles){
        double y=std::abs(row.front().y);
        double turn=ease((row.front().z-612.)/19.);
        double drop=(4.25-1.25*ease((y-366.)/72.))*(1.-turn);
        double side=std::copysign(3.45*ease((row.front().z-614.)/14.),row.front().y);
        for(int j=0;j<int(row.size());j++){
            double fade=1.-ease(greville(j,int(row.size()))/.47);
            // Retreat along X as the edge turns out. A lateral offset
            // alone folds the return through the curved outside wall.
            row[j]+=V{3.25+.46*std::abs(side)*fade,side*fade,-drop*fade};
        }
    }
    parts.push_back({rail.name,closeSheet(rail,skirt)});
    Patch face{"SmartZone face",{},false};
    for(int i=0;i<108;i++){
        double u=greville(i,108);
        auto& row=face.poles.emplace_back();
        for(int j=0;j<19;j++){
            // A shallow turned edge underneath the fixed nose brow.
            constexpr double hem[]{17.,15.,14.,12.4,6.6,0.};
            double v=greville(j,19);
            double f=mix(.026,.0205,v)+.003*std::pow(1.-v,8);
            double t=mix(f,1.-f,u);
            double y=990.*std::abs(t-.5);
            auto low=opening.bottom(t),high=opening.top(t);
            double z1=std::max(606.+49.*ease((y-349.)/122.),low.z+43.);
            double z2=high.z-8.8;
            double z=j<=12?mix(z1,z2-23.,greville(j,16)/greville(12,16)):z2-hem[j-13];
            double roll=std::max(0.,z-(z2-14.));
            row.push_back(at(990.*(t-.5),z,5.8+1.4*std::sin(pi*(z-z1)/(z2-z1))-.188*roll));
        }
    }
    auto back=face;
    back.name+=" inside";
    for(auto& row:back.poles){
        double rise=4.3-1.45*ease((std::abs(row.back().y)-335.)/130.);
        for(int j=0;j<int(row.size());j++){
            row[j].x+=3.85;
            row[j].z+=rise*ease((greville(j,int(row.size()))-.81)/.19);
        }
    }
    parts.push_back({face.name,closeSheet(face,back)});
}
void shieldDetails(Model& m,const rim::Face& face,const rim::Face& tray){
    auto add=[&](std::string name,Mat mat,Solid part){
        m.add("SmartZone",name,mat,part,Print::Skip,
             "Visual front panel detail. Sensor keep-outs are not measured");
    };
    // One connected removable grid. Two rails and 21 uprights
    // including the central double-width land. Ends follow the open
    // carrier rather than running through the two tapered returns.
    Loop rails;
    for(int j=-20;j<=20;++j){
        double y=j*19.4;
        double low=575.+24.1*sqr(clamp((std::abs(y)-287.)/96.));
        rails.emplace_back(495.+y,low,611.);
    }
    auto grille=tray.ribbon(rails,6.5,5.6,3.);
    std::vector<Solid> tools;
    for(int i=-11;i<=10;i++){
        double a=35.45*i+(i==0?5.7:2.15),b=35.45*(i+1)-(i==-1?5.7:2.15);
        a=std::max(a,-376.6);b=std::min(b,376.6);
        auto low=[](double y){return 578.6+27.4*sqr(clamp((std::abs(y)-284.)/96.));};
        auto cut=roundCorners({{a,low(a)},{b,low(b)},{b,606.},{a,606.}},1.52,4);
        tools.push_back(prism(cut,-20.,121.).Rotate(90.,0.,90.));
    }
    add("Vent vanes",Sill,grille-unite(tools));
    smart::add(m);
    addEngineeredPlaque(m,face);
}
void hatchDetails(Model& m,const rim::Face& face,bool upper){
    auto add=[&](std::string label,Mat mat,Poly contour,double height,double thick){
        auto light=face.piece(contour,height,thick,8.);
        if(upper)m.both("Tail lamps","Liftback upper "+label,mat,light);
        else m.add("Tail lamps","Liftback lower "+label,mat,light);
    };
    double h=upper?985.:841.;
    auto run=[&](double k){
        double x=upper?10.:1.;
        return Poly{{x,h-k*.56},{x+24,h-k},{face.width-1,h-k},
                    {face.width-1,h+k},{x+24,h+k},{x,h+k*.54}};
    };
    add("light channel",Black,run(10.7),1.54,1.05);
    add("light guide",Red,run(3.85),2.94,.96);
    if(upper)
        add("lower reflector",Graphite,{{40,971},{face.width-2,964.9},{face.width-2,968},
                   {51,973},{42,973}},1.0,.47);
}
std::vector<BodyPanel> carriers(const Lamps& bay,const Skin& skin,Patch* rearDatum=nullptr){
    std::vector<BodyPanel> parts;
    auto light=[&](const Opening& rim,std::string stem){
        auto cover=stem+" cover R",tub=stem+" carrier R";
        bool front=stem=="Headlamp";
        auto clear=rim.fit(cover,84,14,front?5.8:6.8,5.4,1.85,3.8);
        // Both shell edges and the lens follow the same opening rails.
        // The wing tapers into a point just ahead of the wheel.
        auto shell=front?clear:rim.fit(tub,84,14,16.,9.,-13.5,-16.);
        shell.name=tub;
        for(auto* patch:{&shell,&clear}){
            double a=patch==&shell?1.:.35;
            for(size_t i=0;i<patch->poles.size();++i){
                double u=greville(int(i),int(patch->poles.size()));
                auto& row=patch->poles[i];
                for(size_t j=0;j<row.size();++j){
                    double v=greville(int(j),int(row.size()));
                    auto& p=row[j];
                    if(front){
                        double tip=ease((u-.71)/.23);
                        p.x-=tip*2.1;p.y-=tip*2.1;
                        p.z-=tip*1.33*ease(v);
                    }else{
                        p.y+=(patch==&shell?10.8:1.33)*ease((.14-u)/.14);
                        p.x+=a*10.*ease((u-.60)/.33);
                        p.z+=a*(3.2-6.4*v);
                        if(patch==&clear)p.x+=5.5*ease((.12-u)/.12);
                    }
                }
            }
        }
        // Seat the clear lens on a return around all four sides of
        // the front carrier. Relieve the brow under the three rolled
        // edges of the header, the moving hood and the fender.
        for(size_t i=0;i<shell.poles.size();++i){
            auto& row=shell.poles[i];
            double u=greville(int(i),int(shell.poles.size()));
            for(size_t j=0;j<row.size();++j){
                double v=greville(int(j),int(row.size()));
                double draw=ease(std::min(u,1.-u)*20.)*ease(std::min(v,1.-v)*10.);
                if(front){
                    double t=ease(std::min(u,1.-u)*24.)*ease(std::min(v,1.-v)*9.);
                    double deep=24.+13.*ease((u-.09)/.3)*ease((.96-u)/.36);
                    // Roll the pocket forward around the outboard support
                    // and tuck the upper flange under the separate wing.
                    double tip=ease((u-.728)/.058)*ease((.909-u)/.060)*ease((.58-v)/.30);
                    deep-=(15.5+4.8*tip)*ease((u-.60)/.146)*ease((.94-u)/.096);
                    row[j].y+=1.65*tip*ease(v/.12);
                    row[j].z-=6.4*ease((u-.45)/.17)*ease((.94-u)/.15)*ease((v-.58)/.30);
                    double brow=ease((v-.47)/.5)*ease((.89-u)/.31);
                    double foot=ease((.38-v)/.35)*ease((.69-u)/.14)*ease((u-.235)/.045);
                    row[j].z-=7.9*brow+3.7*foot;
                    double corner=ease((u-.76)/.13)*ease((.69-v)/.57);
                    row[j].x-=4.8*corner;
                    row[j]-=rim.outward*(2.3+2.1*brow+1.37*foot+3.04*corner+t*deep);
                    // Return the lower carrier rim behind the bumper lip.
                    double turn=ease((u-.93)/.07);
                    if(j==0){
                        row[j].x+=2.6*turn;
                        row[j].y-=7.4*ease((u-.748)/.071);
                        row[j].z-=11.4*ease((u-.77)/.089);
                    }else row[j]+=V{1.3,-4.8,-5.6}*(turn*ease((.235-v)/.205));
                    // Bend the next two rows back toward the lens seat.
                    if(j==1 || j==2)
                        row[j]+=rim.outward*((j==1?11.:6.)*ease((u-.81)/.11)*ease((1.-u)/.026));
                }else row[j]-=rim.outward*(17.*draw);
            }
        }
        rim::pair(parts,{tub,closeSheet(shell,-rim.outward*4.2)});
        if(!front){
            // Keep the internal optical datum and move only the lens perimeter
            // toward the quarter and bumper. Fade before the rising outboard tip.
            if(rearDatum)*rearDatum=clear;
            for(size_t i=0;i<clear.poles.size();++i){
                auto& row=clear.poles[i];
                double u=greville(int(i),int(clear.poles.size()));
                double top=3.4*ease((u-.10)/.22)*(1.-ease((u-.80)/.18));
                double bottom=3.4*ease((u-.09)/.22)*(1.-ease((u-.47)/.21));
                for(size_t j=0;j<row.size();++j){
                    double v=greville(int(j),int(row.size()));
                    double foot=bottom*ease((.19-v)/.19);
                    row[j].z+=top*ease((v-.81)/.19)-foot;
                    row[j]+=rim.outward*(.28*foot);
                }
            }
        }
        rim::pair(parts,{cover,closeSheet(clear,-rim.outward*1.85)});
    };
    light(bay.head,"Headlamp");light(bay.tail,"Outer tail lamp");
    auto n=bay.screen.outward;
    auto tray=bay.screen.fit("Shield cassette",96,19,5.8,7.8,-3.,-14.);
    parts.push_back({tray.name,closeSheet(tray,-n*4.2)});
    shieldPanels(parts,bay.screen);
    hatchLights(parts,skin);
    return parts;
}
// A separate ribbed lower casing. The ledges, web pattern and service
// bosses follow detached High LED lamps. The carrier location and the
// rear depth are inferred. No mounting-hole coordinates were measured.
// Shear an extruded moulding through a piecewise-linear surface. Clip
// triangles in their unrolled chart first. Inside each cell the applied
// map is affine with positive determinant, including on narrow rib walls
// that are parallel to the extrusion. A nonlinear per-vertex warp can
// otherwise turn sliver triangles back across their neighbours.
template<class Relief> Solid mould(const Solid& source,Relief depth){
    constexpr double du=5.723,dv=3.351;
    auto clip=[](const Loop& ring,V normal,double c){
        Loop out;
        if(ring.empty())return out;
        V a=ring.back();
        double da=dot(a,normal)-c;
        for(V b:ring){
            double db=dot(b,normal)-c;
            if((da>0.)!=(db>0.))out.push_back(a+(b-a)*(da/(da-db)));
            if(db>=0.)out.push_back(b);
            a=b;da=db;
        }
        return out;
    };
    auto data=source.GetMeshGL64();
    Net net;
    for(size_t f=0;f<data.triVerts.size();f+=3){
        Loop tri;
        V lo{1.e8,1.e8,1.e8},hi=-lo;
        for(int j=0;j<3;j++){
            V p(&data.vertProperties[data.numProp*data.triVerts[f+j]]);
            tri.push_back(p);
            for(int k=0;k<2;k++){lo[k]=std::min(lo[k],p[k]);hi[k]=std::max(hi[k],p[k]);}
        }
        for(int i=int(std::floor(lo.x/du));i<=int(std::floor(hi.x/du));++i){
            double u=i*du;
            auto column=clip(clip(tri,{1.,0.,0.},u),{-1.,0.,0.},-u-du);
            if(column.size()<3)continue;
            double low=hi.y,high=lo.y;
            for(auto p:column){low=std::min(low,p.y);high=std::max(high,p.y);}
            for(int j=int(std::floor(low/dv));j<=int(std::floor(high/dv));++j){
                double v=j*dv;
                auto cell=clip(clip(column,{0.,1.,0.},v),{0.,-1.,0.},-v-dv);
                if(cell.size()<3)continue;
                const double a=depth(u,v),b=depth(u+du,v),c=depth(u+du,v+dv),d=depth(u,v+dv);
                for(int sign:{-1,1}){
                    auto poly=clip(cell,{sign/du,-sign/dv,0.},sign*(i-j));
                    if(poly.size()<3)continue;
                    for(auto& p:poly){
                        auto t=(p.x-u)/du,w=(p.y-v)/dv;
                        double h=sign>0?(b-a)*t+(c-b)*w:(c-d)*t+(d-a)*w;
                        p=V{p.z+a+h,p.x,p.y};
                    }
                    for(size_t k=2;k<poly.size();k++)net.quad(poly[0],poly[k-1],poly[k],poly[0]);
                }
            }
        }
    }
    return net.solid("Lamp moulding").WithPrecision(1.1e-6).RemoveDegenerates();
}
void headCase(Model& m){
    auto add=[&](std::string name,Mat mat,Solid s){
        m.both("Headlights",std::move(name),mat,s,Print::Skip,
               "Lamp housing study from donor photos. Neither depth nor interfaces surveyed");
    };
    // Work in an unrolled lateral/elevation chart, then bend the complete
    // molding round the bumper. Keep a real hollow space behind the ribs.
    Poly wall=roundCorners({{522,702},{522,663},{566,655},{593,634},
            {608,593},{698,583},{722,568},{752,536},{769,527},{804,527},
            {832,546},{842,616},{844,701},{800,718},{714,724},{660,711},
            {608,683},{577,680},{554,692}},8.);
    auto x=[](double y,double z){
        double w=y-520.;
        return 106.+.451*w+.00128*w*w+19.*ease((z-588.)/58.)
                   +19.5*ease((y-570.)/115.)*ease((z-596.)/47.);
    };
    auto wrap=[&](const Solid& s){return mould(s,x);};
    // Pocket the rear of the deep lower shell and return the outside
    // edges. The upper scallop leaves room for the inner radiator shroud.
    Poly pocket=roundCorners({{526,694},{526,667},{568,659},{597,637},
            {612,598},{701,588},{726,571},{755,540},{770,532},{802,532},
            {827,549},{838,616},{840,698},{800,713},{715,719},{662,706},
            {609,678},{577,675},{552,687}},6.);
    Solid caseRim=prism(wall,5.,49.)-prism(pocket,9.,52.);
    auto web=prism(wall,-15.,25.);
    std::vector<Solid> ribs;
    for(int j=0;j<15;j++){
        double y=528.+j*21.5;
        ribs.push_back(box({y,604.,-1.},{2.1,236.,15.}));
    }
    for(int j=0;j<13;j++){
        double z=534.+j*14.;
        ribs.push_back(box({682.,z,-.2},{336.,2.1,13.4}));
    }
    add("Lower lamp housing",Sensor,wrap(caseRim+(unite(ribs)^web)));
    add("Lamp service plate",Black,wrap(prism(wall,55.4,3.2)));
    // Rearward facing service hatch and terminal. The connector is a
    // closed placeholder, with no pin layout or electrical specification.
    add("Lamp access lid",Graphite,wrap(prism(rect(702.,594.,805.,680.,12.),60.11,12.)));
    add("Lamp harness socket",Seal,wrap(prism(rect(627.,616.,686.,665.,5.2),60.08,29.)
        -prism(rect(631.,620.,682.,661.,4.),69.,25.)));
    add("Lamp socket insert",Graphite,wrap(prism(rect(633.,622.,680.,659.,3.4),70.5,9.)));
}
// Depths are measured from the lens exterior. The high/low beam optics
// and light guides are separate solids inside the two fitted carriers.
void headDetails(Model& m,const rim::Face& face){
    auto lamp=[&](std::string id,Mat mat,Poly p,double depth,double thick=1.25){
        m.both("Headlights",id,mat,face.piece(std::move(p),-depth,thick,5.8));
    };
    auto trim=[&](std::string id,Mat mat,Poly p,double d,double r){
        lamp(id,mat,roundCorners(p,r),d);
    };
    Poly guide{{11,701},{102,706},{236,713},{366,722},{415,726},
         {403,657},{428,660},{446,710},{470,752},{598,839},{550,835},
         {440,756},{404,749},{232,734},{105,724},{14,718}};
    Poly crown{{15,704},{96,708},{220,715},{367,725},{418,729},
         {407,661},{425,663},{443,711},{468,752},{590,837},{554,832},
         {441,753},{401,746},{235,731},{100,721},{16,715}};
    trim("Guide backing",Alloy,guide,5.0,3.2);
    trim("Daytime light guide",Led,crown,3.1,2.);
    lamp("LED comb",Chrome,{{26,711},{321,731},{375,736},{357,737},{23,712.6}},2.45,.29);
    trim("Amber marker bezel",Black,{{439,669},{463,724},{481,754},{604,838},
               {666,839},{551,744},{505,700}},5.4,2.);
    trim("Upper amber reflector",Amber,{{484,751},{546,755},{654,835},{609,835}},3.45,1.);
    trim("Lower amber reflector",Amber,{{443,672},{465,720},{480,745},{545,748},
                 {498,698},{475,679}},3.45,.85);
    // Prismatic fields follow the two triangular US marker reflectors.
    // The pitch and profile are illustrative. Each tine has two facets.
    for(int band=0;band<2;band++){
        std::vector<Solid> flutes;
        for(int i=0;i<19;i++){
            double z=band?756.435+3.955*i:683.+3.2*i;
            double a=band?493.+1.475*(z-756.):451.+.478*(z-683.);
            double b=band?539.+1.36*(z-756.):477.+.982*(z-683.);
            auto tine=drape({{a,z},{b,z+.9},{b+1.6,z+2.13},{a+1.7,z+1.21}},
                          3.3,[&](P p){return face.point(p,-2.29-.262*(p.y-z));},face.n*.535);
            flutes.push_back(tine);
        }
        // The tines are part of one curved moulding in each field.
        Poly web=band?Poly{{498.,756.5},{537.,757.5},{634.,829.4},{604.,828.5}}
                     :Poly{{454.,683.4},{475.,684.},{534.,742.5},{481.,742.5}};
        flutes.push_back(face.piece(web,-2.947,.288,3.8));
        m.both("Headlights",band?"Upper marker prisms":"Lower marker prisms",Gold,unite(flutes));
    }
    lamp("Marker blade",Alloy,{{507,750.5},{513,753.25},{534,754.3},{528,750.95}},2.47,.45);
    // Blue-grey projector bowls and the little stepped chrome facets
    // of the upper LED row are visible through the polycarbonate.
    trim("Low beam aperture",Black,{{113,704},{188,641},{389,645},{401,717}},12.2,9.);
    trim("Low beam reflector",Lamp,{{236,700},{253,657},{281,650},{348,650},{378,657},{392,711}},9.8,7.6);
    trim("Low beam shutter",Sensor,{{248,701},{263,663},{311,655},{368,661},{378,711}},7.8,6.35);
    // Crown the projector instead of putting a flat patch behind the guide.
    // Keep the clear outer cover and the silver lower step independent.
    auto glass=drape(roundCorners({{262,699},{269,670},{288,663},{345,662},{368,671},{374,708}},8.6),
                 3.4,[&](P p){
                     double h=sqr((p.x-317.)/57.)+sqr((p.y-684.)/31.);
                     return face.point(p,-3.04-2.74*clamp(h));
                 },face.n*.72);
    m.both("Headlights","Projector eye",Lamp,glass);
    trim("Lens catchlight",Reflect,{{343,704},{358,696},{360,670},{366,682},{367,705}},2.5,1.);
    trim("Projector rim",Chrome,{{254,665},{281,657},{345,656},{373,663},{361,653},
             {342,650},{277,651},{257,655}},4.9,2.);
    for(int j=0;j<3;j++){
        double x=119.+16.*j,z=694.-11.8*j;
        auto name="Reflector step "+std::to_string(j+1);
        trim(name,Chrome,{{x,z},{x+104.-5*j,z+10.},{x+84.-5*j,z+2.1},{x+12,z-4.5}},6.5,.74);
        trim(name+" lip",Alloy,{{x+3,z+.2},{x+85.-5*j,z+7.6},{x+66.-5*j,z+4.4},{x+11,z-1.35}},4.58,.43);
    }
    trim("Reflector shoe",Alloy,{{163,658},{245,671},{189,653},{210,640},
            {359,643},{381,650},{369,641},{342,638},{187,634}},5.6,1.4);
    trim("Reflector foot",Reflect,{{157,655},{164,658},{194,638},{186,634}},4.08,.5);
    std::vector<Solid> teeth;
    for(int i=0;i<7;i++){
        double a=162.7+i*3.65,b=655.45-i*2.89;
        teeth.push_back(face.piece({{a,b-1.},{a+.4,b+1.1},{a+6.8,b+.6},{a+2.,b-1.6}},-2.88,.89,3.));
    }
    teeth.push_back(face.piece({{162.6,655.1},{165.,656.3},{188.,638.5},{185.1,636.6}},
                               -3.34,.47,3.));
    m.both("Headlights","Reflector foot ribs",Lamp,unite(teeth));
    m.both("Headlights","Upper optic tray",Black,face.ribbon(
       {{134,741,742},{154,742,752},{190,746,762},{293,754,779},
        {388,762,793},{443,767,806},{466,793,815},{482,813,817}},-10.,1.25,4.));
    for(int i=0;i<5;++i){
        double x=203.+44.5*i,z=742.+3.95*i;
        std::string id="LED cell "+std::to_string(i+1);
        trim(id+" reflector",Alloy,{{x-2.3,z+15.8},{x+1.,z},{x+37.,z+3.05},{x+40.,z+20.8},
                                    {x+36.,z+16.},{x+33.,z+8.4},{x+2.,z+6.6}},6.,.73);
        trim(id+" lens",Lamp,{{x+1.,z+8.},{x+34.,z+10.4},{x+40.,z+24.},{x+7.,z+21.}},
             4.,.91);
    }
}
void rearDetails(Model& m,const rim::Face& face){
    // Thin opaque masks lie between the outer cover and the rear
    // housing, behind the active optical surfaces. Continue the
    // return down the side of the outer wing, where the lens tapers.
    for(bool top:{false,true}){
        std::string name=top?"Upper outer lamp mask":"Lower outer lamp mask";
        Patch outside{name,{},false};
        for(int j=0;j<128;j++){
            double u=greville(j,128);
            auto& row=outside.poles.emplace_back();
            // Back the gaps at the 1004 mm quarter and 824 mm bumper
            // rails (panels.cpp). Follow the drop toward the wheel,
            // then the rising lens tip. Recess the top farther to clear
            // the raked cover. These are estimated model offsets.
            V edge=face.plate.at(u*face.plate.spansU(),top?face.plate.spansV():0.);
            double sill=824.+.6-2.2*ease((u-.54)/.11);
            edge.z=top?1004.-.7:std::max(sill,edge.z-5.85);
            row.push_back(edge-face.n*(top?4.9:3.45));
            // Wrap the two black edges around the narrow outer end. The
            // upper return overlaps the unused part of the lens in projection
            // and the lower lip steps back to clear it.
            double corner=ease((u-.915)/.071);
            double skirt=.146*ease((u-.664)/.160)+.854*ease((u-.864)/.098);
            // Share the tapered height between the lips. At the tip,
            // .919 plus the .068 edge band leaves .013 of the span open.
            double lip=top?.642*corner:(.919-.642*corner)*skirt;
            for(P section:Poly{{.002,2.26},{.029,2.28},{.046,2.33},{.068,2.39}}){
                double h=section.x+lip*(section.x/.068);
                double v=top?1.-h:h;
                V q=face.plate.at(u*face.plate.spansU(),v*face.plate.spansV());
                double step=top?0.:1.42*skirt*ease((section.x-.015)/.034);
                row.push_back(q-face.n*(section.y+step));
            }
        }
        m.both("Tail lamps",name,Sensor,sampleBand(closeSheet(outside,-face.n*.41),3,3));
    }
    auto rear=[&](std::string id,Mat mat,Poly p,double depth,double thick=1.25){
        m.both("Tail lamps",id,mat,face.piece(std::move(p),-depth,thick,6.5));
    };
    auto pane=[&](std::string id,Mat mat,Poly p,double d,double r){
        rear(id,mat,roundCorners(p,r),d);
    };
    m.both("Tail lamps","Red side chamber",DarkRed,face.ribbon(
          {{118,849,988},{193,838,992},{320,839,992},{340,840,992},{368,861,991},
           {402,896,991},{430,917,991},{455,955,987},{465,972,981}},-8.45,1.25));
    pane("Marker prism",DarkRed,{{260,932},{297,949},{421,944},{407,900},
          {359,879},{283,886}},6.4,7.);
    pane("Side light blade",Red,{{294,916},{401,918},{398,925},{297,924}},3.5,2.);
    std::vector<Solid> knurl;
    for(int i=0;i<28;i++){
        double x=291.+4.18*i;
        knurl.push_back(face.ribbon({{x,931.,942.},{x+1.5,931.,942.}},-4.32,1.22,3.));
        knurl.push_back(face.ribbon({{x,905.,912.},{x+1.5,905.,912.}},-4.44,1.12,3.));
    }
    knurl.push_back(face.ribbon({{290.,904.,943.},{407.,904.,943.}},-5.19,.57,3.9));
    m.both("Tail lamps","Marker diffusion grating",DarkRed,unite(knurl));
    // The clear reverse optic is a rounded trapezoid. The close-up
    // shows two pairs of fluted bars with a vertical prism field between.
    auto clear=[&](std::string name,Mat mat,Loop rows,double offset,double depth){
        m.both("Tail lamps",std::move(name),mat,face.ribbon(rows,-offset,depth,3.4));
    };
    clear("Reversing bezel",Black,{{15,870,957},{16,863,963},{20,858,967},
              {28,853,971},{103,852,978},{116,853,977},{122,857,973},{125,865,964}},11.45,1.32);
    clear("Reverse reflector",Chrome,{{22,872,951},{24,864,962},{32,860,965},
              {98,856,970},{109,858,968},{116,863,963},{117,871,957}},9.4,1.39);
    clear("Reverse inner mask",Lamp,{{25,876,952},{29,868,959},{38,865,962},
              {98,860,967},{109,863,964},{114,876,958}},7.8,1.);
    std::vector<Solid> prisms;
    for(int j=0;j<4;++j){
        double z=874.+14.6*j+(j>=2?26.:0.);
        double rake=j<2?-2.2:2.25;
        std::string suffix=std::to_string(j+1);
        clear("Reverse reflector "+suffix,Reflect,{{32,z+.6,z+6.7},{35,z,z+7.3},
               {106,z+rake,z+7.3+rake},{109,z+.9+rake,z+6.+rake}},5.92,1.03);
        clear("Reverse edge "+suffix,Alloy,{{33,z+7.85,z+9.15},{108,z+rake+7.85,z+rake+9.15}},5.71,.72);
        std::vector<Solid> etching;
        etching.push_back(face.ribbon({{35.,z+.42,z+6.53},{105.,z+rake+.42,z+rake+6.53}},
                                      -5.295,.365,3.5));
        for(int k=0;k<22;k++){
            double u=36.+3.16*k,v=z+1.+(u-35.)*rake/71.;
            etching.push_back(face.ribbon({{u,v,v+4.92},{u+.79,v,v+4.92}},-4.81,.67,2.));
        }
        m.both("Tail lamps",j?"Reverse flutes "+suffix:"Reverse flutes",Lamp,unite(etching));
    }
    for(int k=0;k<19;k++){
        double x=30.5+k*4.32;
        prisms.push_back(face.ribbon({{x,903.,923.4},{x+1.49,903.,923.4}},-6.78,.58,3.));
        prisms.push_back(face.ribbon({{x+1.65,903.,923.4},{x+2.96,903.,923.4}},-5.93,1.42,3.));
    }
    prisms.push_back(face.ribbon({{30.,902.7,923.72},{112.,902.7,923.72}},-7.11,.425,3.5));
    m.both("Tail lamps","Reverse prisms",Chrome,unite(prisms));
    for(int j=0;j<6;++j){
        double z=874.+15.12*j;
        pane("Brake cell "+std::to_string(j+1),Red,{{133,z+1.},{142,z-.8},{157,z+3.},
             {159,z+11.},{146,z+12.},{133,z+9.}},5.4,1.2);
        pane("Brake prism "+std::to_string(j+1),DarkRed,
               {{134,z+6.},{149,z+2.3},{157,z+8.},{151,z+6.3},{145,z+7.}},3.85,.71);
    }
    Poly trace{{3,841},{143,841},{162,843},{174,852},{177,866},
               {177,960},{174,975},{164,983},{143,986},{3,986}};
    trace=openSpline(trace,3);
    rear("Outer guide bezel",DarkRed,stroke(trace,18.),6.1,1.7);
    rear("Outer light guide",Red,stroke(trace,7.8),3.15,1.65);
    Poly echo{{192,990},{205,981},{211,964},{211,862},{205,849},{192,837}};
    rear("Side guide reflection",Red,stroke(openSpline(echo,6),3.45),3.2,1.1);
    rear("Side guide vein",DarkRed,stroke(openSpline(echo,6),9.9),5.1,1.1);
    // A return keeps the dark end of the reversing chamber behind
    // the split when the lamps and lid are viewed from an angle.
    clear("Tail pod edge",Black,{{3.6,854,975},{12,854,975}},5.9,2.6);
    Patch land{"Inboard lamp return",{},false};
    for(P c:Poly{{-6.4,5.3},{-7.7,6.2},{-8.3,8.6},{-8.7,12.},{-8.2,24.},{-8.1,28.}}){
        auto& row=land.poles.emplace_back();
        for(int i=0;i<32;i++){
            double h=greville(i,32);
            V q=face.plate.at(0,face.plate.spansV()*h);
            row.push_back(q+V{-c.y,c.x,0});
        }
    }
    m.both("Tail lamps","Inboard lamp return",Seal,sampleBand(closeSheet(land,{0,1.18,0}),3,3));
}
} // namespace

std::vector<BodyPanel> opticalPatches(const Skin& skin){
    return carriers(Lamps(fasciaOpenings(skin)),skin);
}
void addOptics(Model& model,const Skin& skin){
    Lamps bay(fasciaOpenings(skin));
    headCase(model);
    pod::install(model);
    Patch rearDatum;
    const auto all=carriers(bay,skin,&rearDatum);
    auto& cassette=all.at(8).faces.front();
    for(auto& part:all){
        bool head=part.name.starts_with("Headlamp"),tail=part.name.starts_with("Outer tail")||part.name.starts_with("Liftback");
        Mat mat=part.name.find(" cover ")!=std::string::npos?(head?Optic:TintedOptic):Sensor;
        if(part.name=="SmartZone face"){
            shieldDetails(model,{part.faces.front(),bay.screen.outward,990.},
                          {cassette,bay.screen.outward,990.});
        }
        if(part.name=="SmartZone face"||part.name=="Lower shield surround")mat=Paint;
        if(part.name.starts_with("Liftback"))mat=part.name.starts_with("Liftback light ")&&part.name!="Liftback light bar"?Black:DarkRed;
        if(part.name=="Liftback light bar"||part.name=="Liftback upper light R"){
            bool upper=part.name.ends_with(" R");
            hatchDetails(model,{part.faces.front(),{1,0,0},upper?249.:1242.},upper);
        }
        if(part.name=="Headlamp cover R")headDetails(model,{part.faces.front(),bay.head.outward,686.,nose::beamHeight});
        if(part.name=="Outer tail lamp cover R")rearDetails(model,{rearDatum,bay.tail.outward,482.});
        model.add(head?"Headlights":tail?"Tail lamps":"SmartZone",part.name,mat,
             openings::pierce(smart::mould(part.name,sampleBand(part.faces,3,3)),part.name),Print::Skip,"Separate shell fitted to the reconstructed panel opening");
    }
}
} // namespace p2
