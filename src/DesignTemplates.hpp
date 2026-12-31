#pragma once
#include "FurnitureDesign.hpp"

namespace BriansFurnishings {
// The parts exactly as the template and its parameters describe them, before
// any hand edits. Keys are stable from one set of parameters to the next.
std::vector<Part> buildTemplateParts(const FurnitureDesign& design);
}
