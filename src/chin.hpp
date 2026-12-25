#pragma once
#include "p2/openings.hpp"
#include "p2/surface.hpp"

// Photo-based study of the notched underside moulding. Number and pitch
// of the centre edge eyes are approximate. Receiver design is provisional.
// Each tongue, eye or barb belongs to one of the three mouldings.
namespace p2::nose {
inline double chinX(double y){
    // Quartic fit in (y/600)^2 to the centre of frontRun. The narrow
    // returns and the end cutbacks are independent of this plan curve.
    double a=sqr(y/600.);
    return 19.725+a*(59.105+a*(-78.959+a*(199.996-a*71.818)));
}
struct ChinJoint {
    std::string eye,tab;
    double y,origin,base,top,reach;
    bool upward;
};
inline const std::vector<ChinJoint>& chinJoints(){
    static const auto data=[]{
        std::vector<ChinJoint> rows;
        for(double hand:{-1.,1.}){
            for(double station:{48.,144.,240.,336.,432.})
                rows.push_back({"Lower front lip","Chin inset",hand*station,-14.3,245.4,247.6,3.8,false});
            for(double station:{66.3,198.9,305.}){
                rows.push_back({"Chin inset","Chin inlet",hand*station,-6.65,254.8,257.1,26.,false});
                rows.push_back({"Chin inset","Chin inlet",hand*station,10.6,296.95,299.2,26.,true});
            }
        }
        return rows;
    }();
    return data;
}
// Sweep across Y with the derivative of the supporting moulding. Use
// the same shear for the mating barb and the window through the eye.
inline void chinProfile(const std::string& name,std::vector<openings::Slot>& out,bool cuts){
    if(name!="Chin inset"&&name!="Chin inlet"&&name!="Lower front lip")return;
    for(auto& j:chinJoints()){
        double y=j.y,x=chinX(y),s=(chinX(y+1.)-chinX(y-1.))*.5;
        bool first=j.eye=="Lower front lip";
        double r=j.reach;
        openings::Plane f{{x,y,0.},{0,-1.,0.}};
        f.normal.x=-s;
        if(name==j.eye){
            if(cuts){
                openings::Plane plane{{x,y,0.},{0.,0.,1.}};
                auto q=rect(r-4.7,-5.8,r+4.7,5.8,.9,3);
                for(auto& p:q)p.x+=s*p.y;
                out.push_back({plane,q,j.base-.55,j.top+.55});
            }else{
                // A separate heel at either side of each central eye.
                auto q=Poly{{j.origin,j.base},{r+8.5,j.base},{r+9.7,j.base+.74},
                            {r+9.7,j.top},{j.origin,j.top}};
                double width=first&&std::abs(y)<55.?12.9:9.;
                out.push_back({f,q,-width,width});
            }
        }else if(!cuts&&name==j.tab){
            double z=j.upward?j.base:j.top;
            // Inset barb has a wide base drawn back from the curved
            // A-surface. The smaller grill barbs grow out of its rear.
            double h=first?4.35:1.23;
            double root=first?-8.1:r-1.7,back=r+1.65;
            Poly profile{{root,z+h},{r-1.65,z+h},{r-1.65,z-3.04},
                         {r-5.8,z-3.24},{r-5.8,z-3.94},{r-1.32,z-6.12},
                         {back,z-6.12},{back,z+h+2.05},{root,z+h+2.05}};
            if(!first){
                profile.erase(profile.begin());
                profile.pop_back();
            }
            if(j.upward)for(auto& p:profile)p.y=2.*z-p.y;
            out.push_back({f,profile,-4.35,4.35});
        }
    }
}
} // namespace p2::nose
