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

std::string FurnishingSpec::exportManufacturingSchematic() const {
    std::string catStr;
    switch (category_) {
        case AssetCategory::Furniture: catStr = "FURNITURE"; break;
        case AssetCategory::PlumbingFixture: catStr = "PLUMBING"; break;
        case AssetCategory::Appliance: catStr = "APPLIANCE"; break;
        case AssetCategory::Cabinetry: catStr = "CABINETRY"; break;
    }

    std::string matStr;
    switch (primaryMaterial_) {
        case MaterialType::SolidWalnut: matStr = "Solid Walnut"; break;
        case MaterialType::BrushedAluminum: matStr = "Brushed Aluminum"; break;
        case MaterialType::VitreousChina: matStr = "Vitreous China"; break;
        case MaterialType::BrushedBrass: matStr = "Brushed Brass"; break;
        case MaterialType::StainlessSteel: matStr = "316 Stainless Steel"; break;
        case MaterialType::TemperedGlass: matStr = "Tempered Glass"; break;
        case MaterialType::CarbonFiber: matStr = "Carbon Fiber"; break;
    }

    std::ostringstream oss;
    oss << "[" << catStr << " | " << sku_ << "] " << name_
        << " | CAD Dims: " << dims_.width_cm << "x" << dims_.depth_cm << "x" << dims_.height_cm << " cm"
        << " | Mat: " << matStr
        << " | Vol: " << std::fixed << std::setprecision(3) << calculateVolumeCubicMeters() << " m^3";

    if (utils_.requiresWaterSupply || utils_.requiresDrainage || utils_.voltage > 0) {
        oss << " | Rough-In: [Water:" << (utils_.requiresWaterSupply ? "Y" : "N")
            << " Drain:" << (utils_.requiresDrainage ? "Y" : "N")
            << " Power:" << utils_.voltage << "V/" << utils_.amperage << "A]";
    }
    return oss.str();
}

} // namespace BriansFurnishings
