#include "p2/floor.hpp"
#include "p2/surface.hpp"
#include <cmath>

namespace p2::cabin {
namespace {
double smooth(double x,double a,double b){return ease((x-a)/(b-a));}
double pad(double x,double a,double b,double c,double d){return smooth(x,a,b)*smooth(x,d,c);}
struct Return {
    double x,z,width,dx,dz;
};
// The last floor pressing rises under the rear cushion. Its lower
// edge sits over the pack lip. The rail is a separate inverted hat
// with a turned landing at each end of the section. It does not fill
// the space between the rear carrier and the passenger cell.
BodyPanel crossRail(bool upper){
    std::string name=upper?"Seat crossmember hat":"Seat crossmember riser";
    Patch p{name,{},false},q{name+" back",{},false};
    std::vector<Return> profile;
    if(upper)profile={
         {3151.,463.,479.,0.,-1.86},{3161.,463.,476.,0.,-1.86},
         {3170.,464.,472.,.32,-1.78},{3175.,467.,474.,1.48,-1.15},
         {3178.,475.,497.,1.87,-.39},{3182.,499.,498.,1.88,-.29},
         {3185.,537.,508.,1.87,-.2},{3188.,551.,512.,1.88,-.26},
         {3189.,564.,517.,1.86,-.39},{3194.,587.,521.,1.84,-.54},
         {3198.,597.,524.,1.63,-.94},{3202.,601.,526.,.76,-1.62},
         {3208.,602.,527.,.24,-1.83},{3216.,602.,528.,0.,-1.86},
         {3223.,602.,529.,0.,-1.86},{3233.,602.,530.,0.,-1.86},
         {3246.,602.,530.,0.,-1.86},{3259.,602.,530.,0.,-1.86},
         {3271.,602.,530.,0.,-1.86},{3282.,602.,530.,0.,-1.86},
         {3291.,602.,530.,0.,-1.86},{3298.,601.,530.,-.49,-1.8},
         {3303.,598.,530.,-1.44,-1.3},{3306.,592.,530.,-1.78,-.51},
         {3309.,576.,529.,-1.81,-.36},{3312.,567.,529.,-1.76,-.79},
         {3317.,563.,530.,-.68,-1.73},{3322.,562.,531.,-.11,-1.83},
         {3333.,562.,531.,0.,-1.86},{3345.,562.,531.,0.,-1.86}};
    else profile={
         {3150.,0.,484.,0.,-1.83},{3158.,0.,479.,0.,-1.83},
         {3166.,0.,473.,0.,-1.83},{3174.,0.,468.,0.,-1.83},
         {3183.,0.,462.,0.,-1.83},{3192.,0.,456.,0.,-1.83},
         {3200.,0.,451.,0.,-1.83},{3209.,0.,445.,0.,-1.83},
         {3218.,0.,439.,0.,-1.83},{3227.,0.,433.,0.,-1.83},
         {3236.,0.,427.,0.,-1.83},{3242.,1.,424.,.22,-1.80},
         {3248.,4.,422.,.87,-1.71},
         {3255.,454.,425.,1.35,-1.3},{3259.,463.,424.,1.74,-.55},
         {3266.,490.,432.,1.78,-.37},{3273.,523.,477.,1.78,-.37},
         {3277.,541.,510.,1.76,-.54},{3282.,551.,523.,1.5,-1.18},
         {3289.,557.,527.,.83,-1.67},{3296.,558.5,530.,.15,-1.82},
         {3307.,558.5,532.,0.,-1.83},{3320.,558.5,534.,0.,-1.83},
         {3335.,558.5,535.,0.,-1.83},{3352.,558.5,536.,0.,-1.83},
         {3359.5,558.5,537.,0.,-1.83}};
    for(auto r:profile){
        auto& a=p.poles.emplace_back();auto& b=q.poles.emplace_back();
        for(int j=-55;j<=55;j++){
            double y=r.width*j/55.,w=std::abs(y),x=r.x,z=r.z;
            double corner=smooth(w,372.,506.);
            if(upper){
                z+=smooth(x,3186.,3171.)*(finish(x,y)-455.-9.74);
                double pocket=pad(w,40.,89.,243.,294.);
                x+=7.8*pad(z,472.,502.,544.,578.)*pocket*smooth(x,3201.,3187.);
                double relief=pad(w,3.,18.,31.,44.)+pad(w,269.,284.,310.,326.)
                          +pad(w,371.,393.,447.,467.);
                z+=3.6*pad(x,3210.,3227.,3272.,3295.)*relief;
                z-=3.5*pad(x,3213.,3232.,3264.,3280.)*pocket;
                x-=corner*6.*pad(z,478.,508.,532.,591.)*smooth(x,3205.,3193.);
            }else{
                // The outer lips turn up around both kick-up rails.
                if(x<3250.)z+=finish(x,y)-5.78;
                z+=14.*pad(x,3236.,3266.,3273.,3287.)*corner;
                x+=6.1*pad(z,467.,494.,525.,554.)*(pad(w,99.,119.,193.,217.)+
                                 pad(w,273.,301.,330.,352.));
                z+=4.5*pad(x,3211.,3231.,3238.,3250.)*pad(w,68.,93.,272.,299.);
            }
            a.emplace_back(x,y,z);
            b.emplace_back(x+r.dx,y,z+r.dz);
        }
    }
    return {name,closeSheet(p,q)};
}
// Splayed floor wings. Fold the inner edge over the front of the
// kick-up, and finish each panel at the step in front of the arch.
// Work from station heights to avoid stretching a flat section.
BodyPanel wing(){
    struct S{double x,y,z,end,h,tilt;};
    Patch p{"Seat well side R",{},false},q{p.name+" back",{},false};
    for(auto r:std::vector<S>{
          {2940.,676.,283.,688.,285.,0.},{2977.,671.,282.,688.,285.,0.},
          {2990.,661.,281.,688.,285.,0.},{3004.,644.,280.,688.,285.,0.},
          {3018.,621.,279.,687.,285.,0.},{3030.,599.,277.,687.,287.,0.},
          {3040.,581.,277.,687.,295.,0.},{3048.,568.,277.,675.,297.,0.},
          {3055.,559.,277.,662.,298.,0.},{3062.,552.,277.,656.,296.,0.},
          {3069.,546.,278.,656.,349.,9.},{3073.,543.,279.,658.,358.,9.},
          {3079.,540.,284.,655.,360.,2.},{3088.,534.,290.,653.,360.,-3.},
          {3100.,526.,301.,652.,363.,-5.},{3108.,521.,313.,652.,367.,-5.},
          {3118.,515.,328.,655.,370.,-5.},{3127.,509.,344.,661.,373.,-5.},
          {3135.,503.,355.,664.,378.,-5.},{3148.,495.,379.,668.,386.,-4.},
          {3158.,489.,395.,670.,398.,-4.},{3167.,482.,410.,668.,410.,-3.},
          {3177.,476.,421.,665.,420.,-1.},{3184.,471.,428.,635.,429.,0.},
          {3194.,465.,435.,631.,438.,1.},{3204.,459.,436.,634.,446.,2.},
          {3217.,451.,436.,605.,463.,6.},{3228.,444.,437.,582.,477.,8.},
          {3239.,438.,437.,565.,487.,8.},{3245.,434.,437.,555.,489.,7.}}){
        auto& a=p.poles.emplace_back();auto& b=q.poles.emplace_back();
        double stop=14.+34.*smooth(r.x,3081.,3133.)+29.*smooth(r.x,3133.,3155.)
                  -42.*smooth(r.x,3165.,3228.);
        stop=std::min(stop,r.end-r.y);
        for(double t:{0.,.018,.042,.061,.091,.118,.155,.201,.248,.328,.394,.452,.494,
                  .53,.588,.658,.699,.732,.761,.79,.813,.841,.865,.896,.931,.967,1.}){
            double y=mix(r.y,r.end,t);
            double rise=smooth(y,r.y,r.y+stop);
            double h=mix(r.z,r.h,rise)+r.tilt*pad(t,.12,.29,.62,.89);
            h+=4.2*pad(r.x,3039.,3057.,3202.,3221.)*pad(t,.433,.51,.577,.658);
            h+=3.4*smooth(t,.918,.994);
            double slope=(r.h-r.z)*6.*clamp((y-r.y)/stop)*clamp(1.-(y-r.y)/stop)/stop;
            double th=1.95/std::hypot(slope,1.);
            a.emplace_back(r.x,y,h);b.emplace_back(r.x,y+th*slope,h-th);
        }
    }
    return {p.name,closeSheet(p,q)};
}
// Return from the seat cross rail to the inboard edge of each arch.
// The stamping tapers into a narrow flange above the suspension liner.
BodyPanel haunch(){
    Patch p{"Seat well gusset R",{},false};
    Patch q{p.name+" back",{},false};
    struct S{double x,foot,z,top,h,r;};
    for(auto st:std::vector<S>{
            {3145.,663.,392.,557.,437.,2.},{3152.,661.,399.,523.,444.,1.},
            {3162.,662.,407.,499.,451.,0.},{3170.,661.,420.,496.,463.,0.},
            {3177.,651.,427.,501.,488.,0.},{3182.,635.,433.,512.,521.,3.},
            {3186.,630.,439.,520.,561.,7.},{3192.,627.,445.,527.,584.,10.},
            {3201.,624.,452.,532.,594.,11.},{3221.,592.,472.,535.,594.,9.},
            {3231.,571.,483.,535.,596.,11.},{3244.,556.,497.,535.,599.,7.},
            {3250.,550.,494.,535.,599.,3.},{3262.,543.,504.,535.,601.,0.},
            {3277.,542.,520.,535.,600.,0.},{3283.,542.,530.,535.,599.,0.},
            {3293.,540.,548.,535.,599.,0.},{3306.,540.,558.,535.,583.,0.},
            {3315.,539.,563.,535.,567.,0.}}){
        auto& a=p.poles.emplace_back();auto& b=q.poles.emplace_back();
        for(double t:{0.,.021,.041,.084,.154,.205,.243,.304,.371,.46,.542,.574,
                .628,.688,.741,.821,.895,.931,.966,1.}){
            double z=mix(st.z,st.h,t);
            double y=mix(st.foot,st.top,t);
            y-=st.r*pad(t,0.,.26,.49,.85);
            y+=4.8*pad(t,.48,.57,.68,.78)*pad(st.x,3178.,3198.,3221.,3255.);
            double w=smooth(st.x,3160.,3198.);
            auto u=normalize(V{0.,.45+w,1.-w});
            a.emplace_back(st.x,y,z);
            b.push_back(a.back()+u*1.74);
        }
    }
    return {p.name,closeSheet(p,q)};
}
BodyPanel other(BodyPanel p){
    p.name.back()='L';
    for(auto& s:p.faces){
        for(auto& row:s.poles)for(auto& pt:row)pt=mirrorY(pt);
        s.flip=!s.flip;
    }
    return p;
}
} // namespace
std::vector<BodyPanel> seatTransition(){
    auto cheek=haunch();
    auto side=wing();
    return {crossRail(false),crossRail(true),cheek,other(cheek),side,other(side)};
}
} // namespace p2::cabin
