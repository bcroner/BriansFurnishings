#pragma once
#include <string>
#include <vector>

namespace BriansFurnishings {

enum class AssetCategory {
    Furniture,
    PlumbingFixture,
    Appliance,
    Cabinetry
};

enum class MaterialType {
    SolidWalnut,
    BrushedAluminum,
    VitreousChina,
    BrushedBrass,
    StainlessSteel,
    TemperedGlass,
    CarbonFiber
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
