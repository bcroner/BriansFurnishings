#pragma once
#include "BriansFurnishingsCAPI.h"
#include <cstdint>
#include <string>
#include <vector>

namespace BriansFurnishings {

enum class MaterialFamily { Wood, Paint, Metal, Stone, Glass, Fabric, Leather, Ceramic, Building };
enum class SurfacePattern { Plain, WoodGrain, Weave, Boucle, Velvet, Pebbled, Marble, Travertine, Brushed, Twill };

// One entry per BF_MaterialType, in the same order. Density and stiffness are
// approximate handbook values, good enough for a weight or shelf-sag estimate.
struct MaterialInfo {
    BF_MaterialType type;
    const char* key;            // stable id used in saved files
    const char* name;
    MaterialFamily family;
    float color[3];             // sRGB, 0..1
    float accent[3];            // second colour of the pattern
    float roughness;
    float metallic;
    float opacity;
    float densityKgM3;          // fabrics and leathers: the padded part as a whole
    float stiffnessGPa;         // 0 when the material does not span
    SurfacePattern pattern;
    float tileCm;               // real-world size of one repeat of the pattern
};

const std::vector<MaterialInfo>& materialCatalog();
const MaterialInfo& materialInfo(BF_MaterialType type);
const char* materialFamilyName(MaterialFamily family);
bool materialFromKey(const std::string& keyOrName, BF_MaterialType& out);

// Seamlessly tiling RGBA image. RGB is the sRGB colour; A is the surface height.
// Wood grain runs along V.
std::vector<uint8_t> renderMaterialTexture(BF_MaterialType type, int size);

} // namespace BriansFurnishings
