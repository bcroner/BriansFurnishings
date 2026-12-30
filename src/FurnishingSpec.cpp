#include "FurnishingSpec.hpp"
#include <sstream>
#include <iomanip>

namespace BriansFurnishings {

FurnishingSpec::FurnishingSpec(std::string sku, std::string name, AssetCategory category,
                               Dimensions dims, MaterialType primaryMaterial,
                               UtilityRequirements utils)
    : sku_(std::move(sku)), name_(std::move(name)), category_(category),
      dims_(dims), primaryMaterial_(primaryMaterial), utils_(utils) {}

void FurnishingSpec::resize(double width_cm, double depth_cm, double height_cm) {
    dims_ = {width_cm, depth_cm, height_cm};
}

double FurnishingSpec::calculateVolumeCubicMeters() const {
    return (dims_.width_cm * dims_.depth_cm * dims_.height_cm) / 1000000.0;
}

std::string FurnishingSpec::getCategoryString() const {
    switch (category_) {
        case AssetCategory::Furniture: return "FURNITURE";
        case AssetCategory::PlumbingFixture: return "PLUMBING";
        case AssetCategory::Appliance: return "APPLIANCE";
        case AssetCategory::Cabinetry: return "CABINETRY";
    }
    return "UNKNOWN";
}

std::string FurnishingSpec::getMaterialString() const {
    switch (primaryMaterial_) {
        case MaterialType::SolidWalnut: return "Solid Walnut";
        case MaterialType::BrushedAluminum: return "Brushed Aluminum";
        case MaterialType::VitreousChina: return "Vitreous China";
        case MaterialType::BrushedBrass: return "Brushed Brass";
        case MaterialType::StainlessSteel: return "316 Stainless Steel";
        case MaterialType::TemperedGlass: return "Tempered Glass";
        case MaterialType::CarbonFiber: return "Carbon Fiber";
    }
    return "Unknown";
}

std::string FurnishingSpec::exportManufacturingSchematic() const {
    std::ostringstream oss;
    oss << "[" << getCategoryString() << " | " << sku_ << "] " << name_
        << " | CAD Dims: " << dims_.width_cm << "x" << dims_.depth_cm << "x" << dims_.height_cm << " cm"
        << " | Mat: " << getMaterialString()
        << " | Vol: " << std::fixed << std::setprecision(3) << calculateVolumeCubicMeters() << " m^3";

    if (utils_.requiresWaterSupply || utils_.requiresDrainage || utils_.voltage > 0) {
        oss << " | Rough-In: [Water:" << (utils_.requiresWaterSupply ? "Y" : "N")
            << " Drain:" << (utils_.requiresDrainage ? "Y" : "N")
            << " Power:" << utils_.voltage << "V/" << utils_.amperage << "A]";
    }
    return oss.str();
}

} // namespace BriansFurnishings
