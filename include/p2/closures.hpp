#pragma once
#include "p2/panels.hpp"

namespace p2 {
// The moving seal and shut face use the same nominal station system.
Json sealSections(const Skin& skin);
std::vector<BodyPanel> shutFaces(const std::vector<BodyPanel>& inners,
                                 const std::vector<BodyPanel>& frames);
std::vector<BodyPanel> doorWeatherstrips(const std::vector<BodyPanel>& inners,
                                         const std::vector<BodyPanel>& frames);
// Split upper pressings, waist rails, mouldings and separate post trim.
Mat sashFinish(const std::string& name);
std::vector<BodyPanel> upperFramePatches(const Skin& skin);
std::vector<BodyPanel> innerDoorPatches(const Skin& skin);
std::vector<BodyPanel> structurePatches(const Skin& skin);
std::vector<BodyPanel> hatchAperture();
std::vector<BodyPanel> endRails();
std::vector<BodyPanel> wheelLiners();
void addHatchFrame(Model&);
void addDoorSashes(Model&,const Skin&);
void addDoorHardware(Model&);
void addStructure(Model&,const Skin&);
Poly sideGlassOutline(bool front);
V sideGlassPoint(P xz);
V sideGlassNormal(V p);
void addCabinLiners(Model&);
void addSeats(Model&);
void addDoorCards(Model&);
void addClosures(Model&,const Skin&);
std::vector<BodyPanel> aerialPatches();
std::vector<BodyPanel> hatchTrimPatches();
std::array<V,2> wiperPivots();
std::vector<BodyPanel> glazingPatches(const Skin&);
std::vector<BodyPanel> claddingPatches(const Skin&);
BodyPanel rearApron(BodyPanel lower,const std::vector<V>& edge);
void addRearTrim(Model&,const Patch& face);
std::vector<BodyPanel> fasciaPatches(const Skin&);
std::vector<BodyPanel> opticalPatches(const Skin&);
std::vector<BodyPanel> insertPatches(const Skin&);
void addInserts(Model&,const Skin&);
std::vector<Poly> deckHoles();
std::vector<std::pair<std::string,Poly>> deckLimits();
std::vector<BodyPanel> compartmentPatches(const Skin&);
void addCompartments(Model&,const Skin&);
void addOptics(Model&,const Skin&);
void addPack(Model&);
std::vector<BodyPanel> cradlePatches();
void addChassis(Model&);
std::vector<BodyPanel> rearShields();
void addRearShields(Model&);
void addUnderbody(Model&);
void addFascias(Model&,const Skin&);
void addCladding(Model&,const Skin&);
void addGlazing(Model&,const Skin&);
} // namespace p2
