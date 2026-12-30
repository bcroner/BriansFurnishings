#include "RoomLayout.hpp"
#include <iostream>
#include <fstream>
#include <cmath>
#include <iomanip>
#include <algorithm>

namespace BriansFurnishings {

RoomLayout::RoomLayout(std::string spaceName, double width_cm, double length_cm, double ceiling_cm)
    : spaceName_(std::move(spaceName)), width_cm_(width_cm), length_cm_(length_cm), ceiling_cm_(ceiling_cm) {}

void RoomLayout::placeInViewport(const FurnishingSpec& spec, double x_cm, double y_cm, double z_cm,
                                 double rotation_deg, InstallerDispatch installer,
                                 double required_clearance_cm) {
    entities_.push_back({spec, x_cm, y_cm, z_cm, rotation_deg, required_clearance_cm, installer});
}

BoundingBox3D RoomLayout::computeAABB(const ViewportEntity& entity, double padding_cm) const {
    Dimensions d = entity.spec.getDimensions();
    int rot = ((static_cast<int>(std::round(entity.rotation_deg)) % 360) + 360) % 360;

    double spanX = (rot == 90 || rot == 270) ? d.depth_cm : d.width_cm;
    double spanZ = (rot == 90 || rot == 270) ? d.width_cm : d.depth_cm;

    return {
        entity.x_cm - padding_cm,
        entity.x_cm + spanX + padding_cm,
        entity.y_cm,
        entity.y_cm + d.height_cm,
        entity.z_cm - padding_cm,
        entity.z_cm + spanZ + padding_cm
    };
}

bool RoomLayout::boxesOverlap(const BoundingBox3D& a, const BoundingBox3D& b) {
    const double eps = 1e-4;
    double overlapX = std::min(a.maxX, b.maxX) - std::max(a.minX, b.minX);
    double overlapY = std::min(a.maxY, b.maxY) - std::max(a.minY, b.minY);
    double overlapZ = std::min(a.maxZ, b.maxZ) - std::max(a.minZ, b.minZ);
    return !std::signbit(overlapX - eps) && !std::signbit(overlapY - eps) && !std::signbit(overlapZ - eps);
}

std::string RoomLayout::getInstallerString(InstallerDispatch installer) {
    switch (installer) {
        case InstallerDispatch::BriansTradesHuman: return "BriansTrades Certified Specialist";
        case InstallerDispatch::GrabABotAutonomous: return "Grab-a-Bot Autonomous Unit";
        case InstallerDispatch::HybridTeam: return "Hybrid (BriansTrades + Grab-a-Bot)";
    }
    return "Unassigned";
}

bool RoomLayout::validateSpatialLayout() const {
    bool allValid = true;
    std::cout << "=== Spatial Collision & Clearance Audit ===\n";

    for (size_t i = 0; i != entities_.size(); ++i) {
        BoundingBox3D boxA = computeAABB(entities_[i], 0.0);

        bool outOfBounds = std::signbit(boxA.minX) || std::signbit(width_cm_ - boxA.maxX) ||
                           std::signbit(boxA.minY) || std::signbit(ceiling_cm_ - boxA.maxY) ||
                           std::signbit(boxA.minZ) || std::signbit(length_cm_ - boxA.maxZ);

        if (outOfBounds) {
            std::cout << "  [BOUNDARY ERROR] " << entities_[i].spec.getName()
                      << " extends outside room bounds (" << width_cm_ << "x" << ceiling_cm_ << "x" << length_cm_ << " cm).\n";
            allValid = false;
        }

        BoundingBox3D clearanceA = computeAABB(entities_[i], entities_[i].required_clearance_cm);
        for (size_t j = i + 1; j != entities_.size(); ++j) {
            BoundingBox3D boxB = computeAABB(entities_[j], 0.0);
            BoundingBox3D clearanceB = computeAABB(entities_[j], entities_[j].required_clearance_cm);

            if (boxesOverlap(boxA, boxB)) {
                std::cout << "  [COLLISION ERROR] " << entities_[i].spec.getName()
                          << " physically intersects " << entities_[j].spec.getName() << "!\n";
                allValid = false;
            } else if (boxesOverlap(clearanceA, boxB) || boxesOverlap(boxA, clearanceB)) {
                std::cout << "  [CLEARANCE WARNING] Insufficient walkway/door-swing clearance between "
                          << entities_[i].spec.getName() << " and " << entities_[j].spec.getName() << ".\n";
                allValid = false;
            }
        }
    }

    if (allValid) {
        std::cout << "  [PASS] All entities fit within room bounds with zero collisions and valid clearances.\n";
    }
    std::cout << "\n";
    return allValid;
}

void RoomLayout::generateFactoryAndDispatchOrder() const {
    std::cout << "====================================================================\n";
    std::cout << "BRIANS FURNISHINGS -> FACTORY CAD & INSTALLATION DISPATCH MANIFEST\n";
    std::cout << "Space: " << spaceName_ << " (" << width_cm_ << "x" << length_cm_ << "x" << ceiling_cm_ << " cm)\n";
    std::cout << "====================================================================\n";

    for (const auto& e : entities_) {
        std::cout << "  * " << e.spec.exportManufacturingSchematic() << "\n"
                  << "    -> 3D Viewport Transform: (" << e.x_cm << ", " << e.y_cm << ", " << e.z_cm << ") @ " << e.rotation_deg << " deg"
                  << " (Clearance: " << e.required_clearance_cm << " cm)\n"
                  << "    -> Field Installation: " << getInstallerString(e.installer) << "\n\n";
    }
}

bool RoomLayout::exportToJSON(const std::string& filepath) const {
    std::ofstream out(filepath);
    if (!out.is_open()) return false;

    out << std::fixed << std::setprecision(2);
    out << "{\n";
    out << "  \"license\": \"GNU AGPLv3\",\n";
    out << "  \"spaceName\": \"" << spaceName_ << "\",\n";
    out << "  \"dimensions_cm\": { \"width\": " << width_cm_ << ", \"length\": " << length_cm_ << ", \"ceiling\": " << ceiling_cm_ << " },\n";
    out << "  \"entities\": [\n";

    for (size_t i = 0; i != entities_.size(); ++i) {
        const auto& e = entities_[i];
        Dimensions d = e.spec.getDimensions();
        UtilityRequirements u = e.spec.getUtilities();

        out << "    {\n";
        out << "      \"sku\": \"" << e.spec.getSku() << "\",\n";
        out << "      \"name\": \"" << e.spec.getName() << "\",\n";
        out << "      \"category\": \"" << e.spec.getCategoryString() << "\",\n";
        out << "      \"material\": \"" << e.spec.getMaterialString() << "\",\n";
        out << "      \"dimensions_cm\": { \"width\": " << d.width_cm << ", \"depth\": " << d.depth_cm << ", \"height\": " << d.height_cm << " },\n";
        out << "      \"transform\": { \"x\": " << e.x_cm << ", \"y\": " << e.y_cm << ", \"z\": " << e.z_cm << ", \"rotation_deg\": " << e.rotation_deg << " },\n";
        out << "      \"required_clearance_cm\": " << e.required_clearance_cm << ",\n";
        out << "      \"utilities\": { \"water\": " << (u.requiresWaterSupply ? "true" : "false")
            << ", \"drain\": " << (u.requiresDrainage ? "true" : "false")
            << ", \"voltage\": " << u.voltage << ", \"amperage\": " << u.amperage << " },\n";
        out << "      \"installer\": \"" << getInstallerString(e.installer) << "\"\n";
        out << "    }" << (i + 1 != entities_.size() ? "," : "") << "\n";
    }

    out << "  ]\n";
    out << "}\n";
    return true;
}

bool RoomLayout::exportToOBJ(const std::string& filepath) const {
    std::ofstream out(filepath);
    if (!out.is_open()) return false;

    out << "# BriansFurnishings Wavefront OBJ Export (Units: Meters)\n";
    out << "# License: GNU AGPLv3\n";
    out << std::fixed << std::setprecision(4);

    int vertexOffset = 1;

    auto writeBox = [&](const std::string& objName, const BoundingBox3D& box) {
        out << "\no " << objName << "\n";
        double x0 = box.minX / 100.0, x1 = box.maxX / 100.0;
        double y0 = box.minY / 100.0, y1 = box.maxY / 100.0;
        double z0 = box.minZ / 100.0, z1 = box.maxZ / 100.0;

        out << "v " << x0 << " " << y0 << " " << z0 << "\n";
        out << "v " << x1 << " " << y0 << " " << z0 << "\n";
        out << "v " << x1 << " " << y0 << " " << z1 << "\n";
        out << "v " << x0 << " " << y0 << " " << z1 << "\n";
        out << "v " << x0 << " " << y1 << " " << z0 << "\n";
        out << "v " << x1 << " " << y1 << " " << z0 << "\n";
        out << "v " << x1 << " " << y1 << " " << z1 << "\n";
        out << "v " << x0 << " " << y1 << " " << z1 << "\n";

        int v = vertexOffset;
        out << "f " << v+0 << " " << v+1 << " " << v+2 << " " << v+3 << "\n";
        out << "f " << v+4 << " " << v+7 << " " << v+6 << " " << v+5 << "\n";
        out << "f " << v+0 << " " << v+4 << " " << v+5 << " " << v+1 << "\n";
        out << "f " << v+1 << " " << v+5 << " " << v+6 << " " << v+2 << "\n";
        out << "f " << v+2 << " " << v+6 << " " << v+7 << " " << v+3 << "\n";
        out << "f " << v+3 << " " << v+7 << " " << v+4 << " " << v+0 << "\n";

        vertexOffset += 8;
    };

    writeBox("Room_Floor_Slab", {0.0, width_cm_, -10.0, 0.0, 0.0, length_cm_});

    for (const auto& e : entities_) {
        std::string cleanName = e.spec.getSku() + "_" + e.spec.getName();
        for (char& c : cleanName) {
            if (c == ' ' || c == '&' || c == '-') c = '_';
        }
        writeBox(cleanName, computeAABB(e, 0.0));
    }

    return true;
}

} // namespace BriansFurnishings
