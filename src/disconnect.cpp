#include "p2/pack_modules.hpp"
#include <array>
#include <utility>

namespace p2::pack_interior {
namespace {
// Exterior display envelopes only. Position the visible equipment in the
// two separate aft wells using the MY24 service illustration as a guide.
// The illustration's highlights identify functions, not material finishes.
// No contacts, pin patterns, conductors or electrical behaviour are modelled.
struct Builder {
    std::vector<Piece> items;
    Piece& piece(std::string name,Mat mat,double x,double y){
        items.push_back({std::move(name),mat,{{1.,0.,0.},{0.,1.,0.},{0.,0.,1.},{x,y,0.}},{},{},{}});
        return items.back();
    }
    static void pad(Piece& p,double w,double d,double a,double b,double r,double x=0.,double y=0.){
        p.z.extrude(rect(x-w*.5,-y-d*.5,x+w*.5,-y+d*.5,r),a,b);
    }
    static void inset(Piece& p,double w,double d,double a,double b,double r,double x=0.,double y=0.){
        p.z.cut.push_back({profile::Feature::Extrusion,rect(x-w*.5,-y-d*.5,x+w*.5,-y+d*.5,r),{},a,b});
    }

    void cradle(int s){
        std::string suffix=s<0?" L":" R";
        // The base ends inside the rolled seal. Keep separate thin returns
        // and a floor, including the small step beneath the moulded insert.
        auto& floor=piece("Cradle lower pan"+suffix,Alloy,2891.,210.*s);
        pad(floor,208.,290.,435.85,443.8,12.);
        inset(floor,202.,284.,438.6,446.,9.);
        auto& bed=piece("Cradle liner"+suffix,Sensor,2891.,210.*s);
        pad(bed,200.,282.,439.,441.8,8.);
        pad(bed,198.,280.,440.3,447.2,7.);
        // Cuts apply after all unions. Preserve a full circular seat at
        // each corner by pulling the pocket clear of the boss footprint.
        Poly corner;
        for(int i=0;i<=4;i++)corner.push_back(P{94.,122.5}+polar(2.,pi*i/8));
        for(int i=0;i<=9;i++)corner.push_back(P{91.,132.}+polar(7.5,-pi*.5-pi*i/18));
        for(int i=0;i<=4;i++)corner.push_back(P{81.5,135.}+polar(2.,pi*i/8));
        Poly recess;
        for(auto p:corner)recess.push_back(p);
        for(auto it=corner.rbegin();it!=corner.rend();++it)recess.push_back({-it->x,it->y});
        for(auto p:corner)recess.push_back({-p.x,-p.y});
        for(auto it=corner.rbegin();it!=corner.rend();++it)recess.push_back({it->x,-it->y});
        bed.z.cut.push_back({profile::Feature::Extrusion,std::move(recess),{},441.8,449.6});
        // Visual corner bosses are closed. They are not mounting bores.
        for(int a:{-1,1})for(int b:{-1,1}){
            double dx=91.*a,dy=132.*b;
            bed.z.pin(6.1,441.,449.,{dx,-dy});
        }
        for(int a:{-1,1})for(int b:{-1,1}){
            auto& stud=piece(std::string("Cradle pad ")+(a<0?"front ":"rear ")+
                         (b==s?"outer":"inner")+suffix,Chrome,2891.+91.*a,210.*s+132.*b);
            stud.z.turn({{0.,449.32},{4.9,449.32},{4.9,450.42},{4.1,450.8},{3.6,452.7},
                         {2.95,453.1},{1.8,453.1},{1.8,452.25},{0.,452.25}},32);
        }
    }

    // Four contactor envelopes and a larger, separately formed breaker.
    // Broad flanged bases, covers and external mounting ears sit on the
    // insert but do not merge with the enclosure when exported to STEP.
    void pod(std::string name,double x,double y,double w,double d,double h,bool large=false){
        auto& block=piece(name+" enclosure",Graphite,x,y);
        pad(block,w+4.,d+4.,442.16,446.,5.);
        pad(block,w,d,444.,h-7.,4.);
        pad(block,w+1.2,d+1.2,h-12.,h-6.5,4.5);
        for(int s:{-1,1}){
            double dx=s*(w*.5+1.0),dy=s*(d*.5-8.);
            block.z.pin(5.7,442.4,449.,{dx,-dy},32);
            block.z.pin(3.15,448.,450.5,{dx,-dy},32);
        }
        // The narrow bright strip visible on the four early donor covers
        // is modelled as a separate folded retainer. Its construction on
        // the updated MY24 unit is uncertain. No electrical details.
        if(!large){
            for(int s:{-1,1}){
                const double ys=s*(d*.5+1.35);
                pad(block,w*.24,6.1,h-15.,h-8.25,1.3,0.,ys);
                pad(block,w*.16,4.4,h-10.,h-7.,.84,0.,ys);
            }
            double end=y<=-250.&&x<2870.?-1.:1.;
            const double band=w*.26,cover=w-band-.48,offset=-end*(band+.48)/2.;
            auto& shell=piece(name+" shroud",Insulator,x,y);
            pad(shell,cover,d+.4,h-6.05,h-.94,2.4,offset);
            pad(shell,cover-.92,d-.88,h-2.1,h,1.9,offset);
            inset(shell,cover-5.,d-5.5,h-7.,h-2.48,1.35,offset);
            for(int s:{-1,1}){
                double a=offset+end*(cover*.5-9.3);
                inset(shell,4.95,4.54,h-4.,h+.5,.51,a,7.4*s);
                pad(shell,6.25,3.8,h-5.5,h-1.4,1.15,offset-3.*end,s*(d*.5-.1));
            }
            // The thin lands and two windows are deliberately shallow.
            // The folded edge wraps down to the enclosure rim.
            double u=(w-band)*.5*end;
            auto& metal=piece(name+" shroud retainer",Alloy,x,y);
            pad(metal,band,d-.32,h-6.05,h-.27,1.54,u);
            inset(metal,band-2.86,d-3.16,h-6.8,h-1.62,.7,u);
            for(int s:{-1,1}){
                pad(metal,band*.58,2.92,h-5.7,h-1.8,.72,u,s*(d*.5-.32));
            }
            return;
        }
        auto& shell=piece(name+" shroud",Sill,x,y);
        pad(shell,w+.4,d+.4,h-6.05,h-1.35,4.);
        pad(shell,w-2.,d-2.,h-3.,h,3.5);
        inset(shell,w-7.,d-7.,h-7.,h-2.5,2.);
        for(int s:{-1,1}){
            for(double u:{5.,8.,11.})pad(shell,1.48,d*.59,h-.8,h+.76,.58,(w*.5-u)*s);
            pad(shell,12.2,5.2,h-5.45,h-.9,1.24,3.8,s*d*.5);
            pad(shell,8.4,4.6,h-2.,h-.27,.93,3.8,s*d*.5);
        }
        auto& guard=piece(name+" cap band",Alloy,x,y);
        pad(guard,w*.53,d-10.,h+.34,h+1.75,2.);
        inset(guard,w*.53-4.,d-14.,h+1.12,h+2.,1.);
        for(double u:{-17.,17.})inset(guard,4.3,7.,h-.72,h+2.,.77,u,-26.);
    }

    void instrument(std::string name,double x,double y,double w,double d,double h,Mat material){
        auto& foot=piece(name+" housing",Black,x,y);
        pad(foot,w+3.2,d+3.2,442.16,445.2,3.);
        pad(foot,w,d,444.1,h-3.15,2.3);
        auto& guard=piece(name+" cap",material,x,y);
        pad(guard,w+.8,d+.8,h-2.75,h,2.8);
        inset(guard,w-5.,d-5.,h-.58,h+1.,1.);
    }

    void bridge(){
        auto& pedestal=piece("Centre bridge shoe",Alloy,2892.,0.);
        pad(pedestal,167.,68.,418.65,423.,5.);
        pad(pedestal,157.,58.,421.,444.,5.);
        inset(pedestal,150.,51.,417.,440.5,4.);
        auto& well=piece("Centre bridge tray",Graphite,2873.,0.);
        pad(well,123.,58.,444.4,449.42,4.6);
        inset(well,117.,52.,446.82,451.,3.);
        auto& unit=piece("Control unit envelope",Sensor,2866.,0.);
        pad(unit,83.,48.,447.2,465.,3.);
        pad(unit,76.,44.,463.,470.,2.5);
        auto& cover=piece("Control unit shroud",Black,2866.,0.);
        pad(cover,81.,46.,470.35,473.,3.);
        for(int i=-1;i<=1;++i)pad(cover,3.,41.,472.,475.2,1.,i*8.);
    }

    void pocket(){
        // The separate passenger-side pocket sits forward of the unit.
        // The visible jacket is blind. No mating geometry is specified.
        auto& boss=piece("Pocket disconnect collar",Sensor,2506.,380.);
        pad(boss,44.,64.,261.93,268.2,15.);
        pad(boss,40.,61.,267.,273.6,14.);
        // Form of the raised cover and three grip ribs follows the
        // illustration on page 3 of SMB 00-043P. The bail is represented
        // folded down. Its closed orientation and proportions are estimates.
        auto& grip=piece("Pocket disconnect cap",Insulator,2506.,380.);
        grip.zFirst=true;
        pad(grip,46.,69.,274.07,275.93,15.);
        pad(grip,42.2,65.,275.2,285.4,14.);
        pad(grip,43.6,66.,284.1,286.34,13.);
        pad(grip,31.2,58.2,285.23,288.45,9.5);
        pad(grip,30.32,57.32,288.,288.86,9.);
        pad(grip,8.95,4.64,274.83,286.16,.82,0.,32.4);
        pad(grip,7.,3.,276.,285.,.46,0.,33.82);
        for(int s:{-1,1}){
            grip.x.pin(3.65,19.95*s-2.2,19.95*s+2.2,{-4.,281.6},36);
            pad(grip,2.81,4.84,275.38,286.28,.92,s*20.36,13.9);
        }
        auto& tab=piece("Pocket cap latch",Sill,2506.,380.);
        tab.zFirst=true;
        // The U-shaped handle is a separate part, with a stepped grip
        // and recessed pivot bosses, clear of the cap even at the ears.
        for(int s:{-1,1}){
            const double a=s*24.16;
            tab.x.extrude(roundCorners({{-9.2,279.7},{-6.,276.49},{3.,276.49},{12.,279.86},
                         {31.7,282.9},{37.1,285.3},{37.1,290.5},{30.4,289.7},
                         {3.6,285.28},{-6.6,286.99},{-9.2,284.28}},1.14,6),a-1.63,a+1.63);
            tab.x.pin(5.12,a-1.59,a+1.59,{-4.,281.6},44);
            tab.x.pin(3.75,25.96*s-1.12,25.96*s+1.12,{-4.,281.6},40);
            tab.x.bore(profile::axis(2.16,27.23*s-.98,27.23*s+.98),{-4.,281.6},36);
        }
        pad(tab,51.58,7.93,285.46,290.24,3.21,0.,-38.44);
        pad(tab,34.4,9.17,286.2,290.76,1.22,0.,-38.44);
        for(int n=-1;n<=1;n++)pad(tab,29.5,1.38,289.62,291.84,.53,0.,-38.44+n*2.65);
    }
};
} // namespace

std::vector<Piece> disconnect(){
    Builder b;
    b.cradle(-1);b.cradle(1);
    b.bridge();
    b.pod("Charge contactor A",2830.,-301.,55.,56.,469.);
    b.pod("Charge contactor B",2898.,-296.,56.,58.,488.);
    b.pod("Main contactor L",2856.,-208.,67.,61.,482.);
    b.pod("Main contactor R",2864.,137.,64.,61.,486.);
    b.pod("Fast breaker",2895.,293.,93.,85.,480.,true);
    b.instrument("Filter cage",2946.,-199.,55.,45.,460.,Alloy);
    b.instrument("Sensor block",2953.,171.,50.,59.,459.,Sill);
    b.instrument("Twin guard",2908.,-113.,96.,56.,459.,Insulator);
    b.pocket();
    return std::move(b.items);
}
} // namespace p2::pack_interior
