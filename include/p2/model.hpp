#pragma once
#include "p2/config.hpp"
#include <manifold/manifold.h>
#include <array>
#include <functional>
#include <iosfwd>
#include <numbers>
#include <map>

namespace p2 {
using V = manifold::vec3;
using P = manifold::vec2;
using Poly = manifold::SimplePolygon;
using Solid = manifold::Manifold;
using Mesh = manifold::MeshGL64;
constexpr double pi=std::numbers::pi;
constexpr double deg=pi/180;
constexpr double sqr(double x) {return x*x;}
constexpr double mix(double a,double b,double t) {return a+(b-a)*t;}
inline V mirrorY(V v){return {v.x,-v.y,v.z};}
inline Solid mirror(const Solid& s){return s.Mirror({0,1,0});}
inline double clamp(double t){return std::clamp(t,0.,1.);}
inline double ease(double t){t=clamp(t); return t*t*(3-2*t);}
inline P polar(double r,double theta){return {r*std::cos(theta),r*std::sin(theta)};}
inline V low(const Solid& s){return s.BoundingBox().min;}
inline V high(const Solid& s){return s.BoundingBox().max;}

struct Finish {
    std::string name, hex;
    double metallic, roughness, glow=0;
};
enum Mat {Paint, Sill, Seal, Black, Glass, Sky, Chrome, Alloy, Graphite, Tyre, Brake, Gold,
          Red, Led, Amber, Sensor, Cabin, Fabric, Screen, Belt, Datum, Reflect, DarkRed, WheelWell, Lamp, Optic, TintedOptic, Washer, PlaqueWhite,
          SnowPaint, ThunderPaint, MidnightPaint, JupiterPaint, SpacePaint, ZincTrim, SlateTrim, CharcoalTrim,
          LightAsh, ZincStitch, NeutralPlastic, Insulator, ZincNap};
const Finish& finish(Mat mat);
enum class Print {Skip, Add, Scribe, Wheel};
struct Part {
    std::string group, name;
    Mat mat;
    Solid solid;
    Print op;
    std::string basis;
    std::vector<V> hemVertices{};
    // Per-vertex finish within one connected component, in linear light.
    std::function<uint8_t(V,V)> tone{};
};
struct Model {
    std::vector<Part> parts;
    void add(std::string group,std::string name,Mat mat,Solid solid,Print op=Print::Skip,
             std::string basis="Reconstruction");
    void both(const std::string& group,const std::string& name,Mat mat,const Solid& solid,
              Print op=Print::Skip, const std::string& basis="Reconstruction");
    void append(const Model& m);
    std::pair<V,V> bounds() const;
};

struct Patch {
    std::string name;
    std::vector<std::vector<V>> poles;
    bool flip=false;
    V at(double u,double v) const;
    int spansU() const {return int(poles.size())-3;}
    int spansV() const {return int(poles.front().size())-3;}
};
struct Skin {
    std::vector<Patch> patches;
    Solid raw, cut;
};
struct Net {
    Mesh mesh;
    std::map<std::array<long long,3>,uint64_t> id;
    uint64_t vertex(V);
    void quad(V a,V b,V c,V d,bool flip=false);
    Solid solid(const std::string& name) const;
};
Solid checked(Solid s,const std::string& label);
Solid unite(const std::vector<Solid>&);
Solid box(V center,V spans);
Solid ellipsoid(V center,V radius,int n=36);
Solid capsule(V a,V b,double r,int n=16);
Solid ovalBox(V center,V spans,double fillet,int n=20);
Poly rect(double u0,double v0,double u1,double v1,double radius=0,int n=5);
Poly ellipse(P c,P r,int n=32);
Poly roundCorners(const Poly& p,double radius,int n=4);
Poly stroke(const Poly& p,double width,bool closed=false);
Solid prism(const Poly&,double base,double depth);
Solid drapeRegion(Solid unitPrism,double spacing,const std::function<V(P)>& top,V offset);
Solid drape(const Poly&,double spacing,const std::function<V(P)>& top,V offset);
Solid sectionPrism(const Poly& xz,double yMin,double yMax);
Solid revolved(const Poly& radialAxial,int seg=144);
Solid cylinderY(double r,double y0,double y1,double x,double z,int n=96);
Solid tube(const std::vector<V>& path,double r,int n=10,bool closed=false);
Solid loftRings(const std::vector<std::vector<V>>& rings, bool closed=true);
std::vector<Poly> sections(const Solid&,char axis,double millimeters);
V surfacePoint(const Solid& skin,V start,V end);

enum class View {Side, Top, Nose, Tail};
struct Project {
    const Solid& shape;
    View view;
    V point(P uv,double offset=0) const;
    Solid badge(Poly boundary,double outer,double depth,double spacing=25) const;
    Solid line(const Poly& path,double radius,double offset=0,bool close=false,double step=14) const;
    Solid web(const Poly& a,const Poly& b,double outer,double depth,int strips=1) const;
    V normal() const;
};

// Use 0 for a common adaptive grid across the ten B-spline patches.
Skin buildSkin(int subdivisions=5);
Solid referenceEnvelope();
std::vector<Patch> makePatches();
Model buildExterior(const Skin&);
Model buildWheels(const Setup&);
Model buildCockpit();
Solid buildPrint(const Skin&,const Model& exterior,const Setup&);
void writeGlb(const fs::path&,const Model&,const Json& inspection=nullptr);
void writeStl(const fs::path&,const Solid&,double scale=1);
void write3mf(const fs::path&,const Solid&,double scale=1,bool gauge=false);
// A point or line contact has fewer than three vertices. Record these
// separately from closed boundaries in the DXF stream.
Poly dxfRing(const Poly&,char axis);
void writeDxfLoop(std::ostream&,const Poly&,char axis,const std::string& layer);
void writeDXF(const fs::path&,const std::vector<Poly>&,char axis,double position,const std::string& label="Illustrative body cross section");
Json measure(const Skin&,const Model&,const Setup&);
Json inspectMesh(const Solid& s);
struct Gauge {
    std::string view;     // Outward normal. Vertical travel except on top / bottom.
    double station,start,end;
    double thickness=4,spacing=.5;
    // Extra translation in the installed view only. Local shape stays fixed.
    double standOff=0.;
};
Json writeGauge(const fs::path& directory,const Gauge&,const Solid& skin,const fs::path& scan={});
Json compareScan(const fs::path&,const fs::path& report,const Solid&,const fs::path& frame={});
Json interfaceNotes();
void writeInterfaces(const fs::path& folder);
void writeDrawings(const fs::path&,const Skin&,const Model&,const Setup&);
struct Mount {std::string id;V center,normal;double diameter;};
using SurveyGrid=std::vector<std::vector<V>>;
Json surveyPatch(const fs::path&,const fs::path& directory,const fs::path& frame={});
Json scanPatch(const fs::path& input,const Json& region,const fs::path& directory);
Json registerStl(const fs::path& input,const fs::path& directory,const fs::path& frame);
Json inspectFrame(const fs::path& file);
Json compareMounts(const fs::path& baseline,const fs::path& candidate,
                   const fs::path& baselineFrame={},const fs::path& candidateFrame={});
Json surveyMounts(const fs::path&,const fs::path& directory,const fs::path& frame={});
#ifdef P2_HAS_STEP
Json writeGaugeCad(const fs::path&,const Poly&,V origin,V travel,V outward,double thickness);
Json writeWheelCad(const fs::path&,const Setup&);
Json writeSurveyCad(const fs::path&,const SurveyGrid&);
Json writeMountCad(const fs::path&,const std::vector<Mount>&);
Json writeCad(const fs::path&,const Skin&,const Setup&,const Model* styled=nullptr);
Json inspectStep(const fs::path&);
#endif
} // namespace p2
