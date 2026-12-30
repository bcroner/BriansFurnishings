#pragma once
#include "FurnishingSpec.hpp"
#include <vector>
#include <string>

namespace BriansFurnishings {

struct ViewportEntity {
    FurnishingSpec spec;
    double x_cm;
    double y_cm;
    double z_cm;
    double rotation_deg;
    InstallerDispatch installer;
};

class RoomLayout {
public:
    RoomLayout(std::string spaceName, double width_cm, double length_cm, double ceiling_cm);

    void placeInViewport(const FurnishingSpec& spec, double x_cm, double y_cm, double z_cm,
                         double rotation_deg, InstallerDispatch installer);
    void generateFactoryAndDispatchOrder() const;

private:
    std::string spaceName_;
    double width_cm_;
    double length_cm_;
    double ceiling_cm_;
    std::vector<ViewportEntity> entities_;
};

} // namespace BriansFurnishings
