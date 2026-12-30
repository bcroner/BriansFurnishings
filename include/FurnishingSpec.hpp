#pragma once
#include <string>
#include <vector>

namespace BriansFurnishings {

enum class AssetCategory {
    Furniture,
    PlumbingFixture, // Toilets, sinks, faucets, tubs
    Appliance,       // Refrigerators, ranges, smart hubs
    Cabinetry        // Custom millwork & enclosures
};

enum class MaterialType {
    SolidWalnut,
    BrushedAluminum,
    VitreousChina,   // Toilets / sinks
    BrushedBrass,    // Faucets / hardware
    StainlessSteel,  // Appliances / commercial sinks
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
    int voltage = 0; // 0, 120, or 240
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
    std::string getName() const { return name_; }
    UtilityRequirements getUtilities() const { return utils_; }

private:
    std::string sku_;
    std::string name_;
    AssetCategory category_;
    Dimensions dims_;
    MaterialType primaryMaterial_;
    UtilityRequirements utils_;
};

} // namespace BriansFurnishings
