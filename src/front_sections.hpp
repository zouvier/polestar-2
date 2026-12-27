#pragma once
#include "p2/surface.hpp"

namespace p2::nose {
// Assembly planes in the local forebody layout. These three heights are
// inferred from head-on views. The rear termination of the air duct and
// the reinforcement above it have independent fixed sections.
inline constexpr double barRise=25.;
inline constexpr double lipRise=21.;
// A distinct lower return bends under the inset. Its fixing shelf
// follows the angle comparison at the centre and the side profiles
// out to the arch. The opening above and the tray seats stay fixed.
inline double returnDrop(double x){
    return (15.9-.2*ease((x-85.)/79.))*ease((359.-x)/139.);
}
inline double centerLift(double z){return lipRise+(barRise-lipRise)*ease((z-301.)/51.);}
inline double heel(double x){return ease((401.-x)/96.);}
inline double pocketLift(double z){
    return lipRise+12.*ease((z-283.)/63.)+4.*ease((z-350.)/76.)-5.*ease((z-496.)/81.);
}
inline double beamHeight(double z){
    // Leave the brow and the top row in place. Most of the draw is
    // concentrated around the lower lens edge.
    return z+47.*ease((753.-z)/129.);
}
// Estimated corner sweep on the shared design poles. The inboard
// lamp stop, SmartZone and outer wing stay on their existing datums.
inline V cornerDraw(V p){
    const double x=p.x,y=std::abs(p.y),z=p.z;
    // The lower lens seat and the bumper below it share this diagonal
    // station. Open up the middle of the lens without moving the stops,
    // hood edge, fixed header, fog mouth or the wing joint.
    const double sweep=x+y;
    const double foot=ease((sweep-799.)/171.)*ease((1218.-sweep)/140.);
    const double band=ease((z-613.)/65.)*ease((749.-z)/64.);
    p.z-=18.5*foot*band*ease((y-552.)/72.);
    // Fair the crown over the fog opening along the same section.
    // Roll it back into the outer wing before the lamp slide.
    const double arc=ease((sweep-1042.)/153.)*ease((1330.-sweep)/120.);
    const double reach=ease((z-614.)/65.)*ease((773.-z)/85.);
    // Continue the lower blade around the marker, then turn up to the
    // wing. Keep the crest of the fog opening and the slide feet fixed.
    const double ledge=ease((z-619.)/59.)*ease((749.-z)/64.);
    const double blade=ease((1238.-sweep)/115.)-ease((1218.-sweep)/140.);
    p.z-=18.5*blade*ledge;
    const double tuck=ease((sweep-1000.)/171.)*ease((1268.-sweep)/88.);
    const double relief=4.8*arc*reach*ease((433.-x)/60.)
                      +4.1*tuck*ease((z-619.)/60.)*ease((773.-z)/85.);
    p.x+=relief;
    p.y-=std::copysign(relief,p.y);
    if(y<=285.||y>=776.||x>=445.||z<=446.)return p;
    const double turn=ease((y-502.)/112.)*ease((776.-y)/160.);
    const double edge=111.+.73*(y-600.);
    // Continue through the visible lamp shelf. Clear the bumper beam,
    // tow cap and the rising outer fog trim as the draw fades.
    const double sill=446.+115.*ease((y-693.)/75.);
    const double low=ease((z-sill)/(684.-sill));
    const double level=mix(ease((z-597.)/102.),low,ease((y-565.)/80.));
    const double brow=level*ease((edge+111.-x)/96.);
    const double rise=ease((y-285.)/235.)*ease((754.-y)/135.);
    const double crown=ease((z-738.)/70.)*ease((445.-x)/146.);
    // Preserve the transverse split. The brow turns behind the
    // leading corner, while the cassette below still needs full draw.
    const double split=149.+58.*sqr(y/700.);
    const double rail=mix(1.,ease((split+20.-x)/99.),ease((z-669.)/141.));
    p.x+=13.0*turn*brow*rail;
    const double lip=.16*ease((y-455.)/115.);
    p.z-=6.0*rise*crown*mix(lip,1.,ease((x-192.)/91.));
    return p;
}
} // namespace p2::nose
