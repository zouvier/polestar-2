#pragma once
#include "p2/model.hpp"

namespace p2::ducts {
// Coordinates on the instrument carrier before narrowing at the A posts.
inline double spigot(bool driver){return driver?587.:551.;}
inline double halfWidth(bool driver){return driver?15.6:25.8;}
void add(Model&,V (*pad)(V));
} // namespace p2::ducts
