#pragma once
#include "p2/hinges.hpp"

namespace p2::latch {
// Local frame of the right striker. X points towards its mounting face,
// Y outboard and Z up the shut face. Left parts reflect the entire frame.
// Use the same reach at both ends. Loose 31391833 photos suggest
// comparable loops. The extra section seats the front fork farther
// inside the door so its swept face clears the fixed jamb.
constexpr double leg(bool){return posts::reach+5.65;}
// Estimated front mounting line. Preserve the engaged leg and guide
// registration while keeping both screws inside the post return.
inline constexpr double frontScrewY=-3.5,frontHalfPitch=18.;
// Conditional scale from a loose rear strike on a numbered mat.
inline constexpr double rearHalfPitch=18.;
inline constexpr double throwArm=13.8;
inline constexpr double post=posts::bend+posts::flat;

void hardware(std::vector<posts::Fitting>&,bool rear);
void piercings(const std::string&,std::vector<openings::Hole>&);
void window(const std::string&,std::vector<openings::Slot>&);
} // namespace p2::latch
