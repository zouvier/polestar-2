#pragma once
#include "p2/model.hpp"
#include <string_view>

namespace p2::appearance {
// Finish choices only. All combinations retain the same installed solids.
struct Scheme {
    std::string paint="magnesium",seats="zinc";
};
Scheme choose(std::string paint,std::string seats);
Json report(const Scheme& chosen={});
std::string_view role(const Part& p);
bool bodyPaint(Mat m);
std::string_view tileKey(const Part& p);
std::array<float,2> trimCoords(const Part& p,V point);
const std::vector<uint8_t>& tile(std::string_view slot);
void writeTrim(const fs::path& folder);
void apply(Model& model,const Scheme& scheme);
} // namespace p2::appearance
