#pragma once
#include "p2/openings.hpp"

namespace p2::smart {
struct Plate {
    std::string name;
    Mat finish;
    Poly outline;
    double front,back;
    std::vector<Poly> ports;
};
struct Turning {
    std::string name;
    Mat finish;
    openings::Plane axis;
    Poly profile;
    double drive=0.;
};
std::vector<Turning> hardware();
Poly bit();
void screws(std::vector<Turning>& parts);
void returns(const std::string& part,std::vector<openings::Slot>& press);
void windows(const std::string& part,std::vector<openings::Slot>& cuts);
openings::Plane datum();
std::vector<V> cameraRelief();
std::vector<Plate> components();
std::vector<openings::Slot> hooks(const std::string& part);
Solid mould(const std::string& part,Solid host);
void slots(const std::string& part,std::vector<openings::Slot>& cuts);
void add(Model& m);
} // namespace p2::smart
