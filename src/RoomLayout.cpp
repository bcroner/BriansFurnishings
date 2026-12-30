#include "RoomLayout.hpp"
#include <iostream>

namespace BriansFurnishings {

RoomLayout::RoomLayout(std::string spaceName, double width_cm, double length_cm, double ceiling_cm)
    : spaceName_(std::move(spaceName)), width_cm_(width_cm), length_cm_(length_cm), ceiling_cm_(ceiling_cm) {}

void RoomLayout::placeInViewport(const FurnishingSpec& spec, double x_cm, double y_cm, double z_cm,
                                 double rotation_deg, InstallerDispatch installer) {
    entities_.push_back({spec, x_cm, y_cm, z_cm, rotation_deg, installer});
}

void RoomLayout::generateFactoryAndDispatchOrder() const {
    std::cout << "====================================================================\n";
    std::cout << "BRIANS FURNISHINGS -> FACTORY CAD & INSTALLATION DISPATCH MANIFEST\n";
    std::cout << "Space: " << spaceName_ << " (" << width_cm_ << "x" << length_cm_ << "x" << ceiling_cm_ << " cm)\n";
    std::cout << "====================================================================\n";

    for (const auto& e : entities_) {
        std::string dispatchStr;
        switch (e.installer) {
            case InstallerDispatch::BriansTradesHuman: dispatchStr = "BriansTrades Certified Specialist"; break;
            case InstallerDispatch::GrabABotAutonomous: dispatchStr = "Grab-a-Bot Autonomous Unit"; break;
            case InstallerDispatch::HybridTeam: dispatchStr = "Hybrid (BriansTrades + Grab-a-Bot)"; break;
        }

        std::cout << "  * " << e.spec.exportManufacturingSchematic() << "\n"
                  << "    -> 3D Viewport Transform: (" << e.x_cm << ", " << e.y_cm << ", " << e.z_cm << ") @ " << e.rotation_deg << " deg\n"
                  << "    -> Field Installation: " << dispatchStr << "\n\n";
    }
}

} // namespace BriansFurnishings
