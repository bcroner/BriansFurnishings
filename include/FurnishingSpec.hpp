#pragma once
#include "BriansFurnishingsCAPI.h"
#include <string>
#include <vector>

namespace BriansFurnishings {

enum class AssetCategory {
    Furniture,
    PlumbingFixture,
    Appliance,
    Cabinetry
};

// Same values as BF_MaterialType, which lists the full catalogue.
enum class MaterialType {
    SolidWalnut     = BF_MAT_SOLID_WALNUT,
    BrushedAluminum = BF_MAT_BRUSHED_ALUMINUM,
    VitreousChina   = BF_MAT_VITREOUS_CHINA,
    BrushedBrass    = BF_MAT_BRUSHED_BRASS,
    StainlessSteel  = BF_MAT_STAINLESS_STEEL,
    TemperedGlass   = BF_MAT_TEMPERED_GLASS,
    CarbonFiber     = BF_MAT_CARBON_FIBER
};

enum class InstallerDispatch {
    BriansTradesHuman,
    GrabABotAutonomous,
    HybridTeam
};

struct Dimensions {
    double width_cm;
    double depth_cm;
    double height_cm;
};

struct UtilityRequirements {
    bool requiresWaterSupply = false;
    bool requiresDrainage = false;
    int voltage = 0;
    double amperage = 0.0;
};

class FurnishingSpec {
public:
    FurnishingSpec(std::string sku, std::string name, AssetCategory category,
                   Dimensions dims, MaterialType primaryMaterial,
                   UtilityRequirements utils = {});

    void resize(double width_cm, double depth_cm, double height_cm);
    double calculateVolumeCubicMeters() const;
    std::string exportManufacturingSchematic() const;

    std::string getSku() const { return sku_; }
    std::string getName() const { return name_; }
    AssetCategory getCategory() const { return category_; }
    MaterialType getPrimaryMaterial() const { return primaryMaterial_; }
    Dimensions getDimensions() const { return dims_; }
    UtilityRequirements getUtilities() const { return utils_; }
    std::string getCategoryString() const;
    std::string getMaterialString() const;

private:
    std::string sku_;
    std::string name_;
    AssetCategory category_;
    Dimensions dims_;
    MaterialType primaryMaterial_;
    UtilityRequirements utils_;
};

} // namespace BriansFurnishings
