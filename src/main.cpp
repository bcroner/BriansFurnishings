#include "RoomLayout.hpp"
#include <iostream>

using namespace BriansFurnishings;

int main() {
    RoomLayout residence("Custom Smart Residence - Kitchen & Bath Wing", 650.0, 480.0, 305.0);

    FurnishingSpec fridge("BF-APP-901", "Bespoke Dual-Zone Smart Refrigerator", AssetCategory::Appliance,
                          {91.4, 61.0, 213.4}, MaterialType::StainlessSteel,
                          {true, false, 120, 15.0});

    FurnishingSpec sink("BF-PLM-404", "CNC-Milled Integrated Basin & Touchless Faucet", AssetCategory::PlumbingFixture,
                        {84.0, 56.0, 25.0}, MaterialType::BrushedBrass,
                        {true, true, 120, 2.0});

    FurnishingSpec toilet("BF-PLM-102", "Wall-Hung Smart Bidet Toilet", AssetCategory::PlumbingFixture,
                          {38.0, 56.0, 40.0}, MaterialType::VitreousChina,
                          {true, true, 120, 10.0});

    FurnishingSpec island("BF-FRN-710", "Parametric Cantilevered Prep Island", AssetCategory::Furniture,
                          {280.0, 110.0, 91.5}, MaterialType::SolidWalnut);

    residence.placeInViewport(fridge, 50.0, 0.0, 30.0, 0.0, InstallerDispatch::HybridTeam, 80.0);
    residence.placeInViewport(sink, 180.0, 88.0, 30.0, 0.0, InstallerDispatch::BriansTradesHuman, 60.0);
    residence.placeInViewport(toilet, 580.0, 15.0, 410.0, 270.0, InstallerDispatch::BriansTradesHuman, 60.0);
    residence.placeInViewport(island, 220.0, 0.0, 210.0, 0.0, InstallerDispatch::GrabABotAutonomous, 90.0);

    residence.validateSpatialLayout();
    residence.generateFactoryAndDispatchOrder();

    if (residence.exportToJSON("assets/residence_layout.json")) {
        std::cout << "[EXPORTED] Scene & Factory JSON -> assets/residence_layout.json\n";
    }
    if (residence.exportToOBJ("assets/residence_layout.obj")) {
        std::cout << "[EXPORTED] 3D Viewport Mesh (.obj) -> assets/residence_layout.obj\n";
    }

    return 0;
}
