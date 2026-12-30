#include "RoomLayout.hpp"
#include <cstring>
#ifdef BF_HAS_IGDC
#include "igdc.hpp"
#endif
#include <iostream>
#include <fstream>
#include <cmath>
#include <iomanip>
#include <algorithm>

namespace BriansFurnishings {

RoomLayout::RoomLayout(std::string spaceName, double width_cm, double length_cm, double ceiling_cm)
    : spaceName_(std::move(spaceName)), width_cm_(width_cm), length_cm_(length_cm), ceiling_cm_(ceiling_cm) {}

int32_t RoomLayout::placeInViewport(const FurnishingSpec& spec, double x_cm, double y_cm, double z_cm,
                                    double rotation_deg, InstallerDispatch installer,
                                    double required_clearance_cm) {
    int32_t assignedId = nextEntityId_++;
    entities_.push_back({assignedId, spec, x_cm, y_cm, z_cm, rotation_deg, required_clearance_cm, installer});
    return assignedId;
}

bool RoomLayout::updateEntityTransform(int32_t entityId, double x_cm, double y_cm, double z_cm, double rotation_deg) {
    for (auto& e : entities_) {
        if (e.id == entityId) {
            e.x_cm = x_cm;
            e.y_cm = y_cm;
            e.z_cm = z_cm;
            e.rotation_deg = rotation_deg;
            return true;
        }
    }
    return false;
}

bool RoomLayout::resizeEntity(int32_t entityId, double width_cm, double depth_cm, double height_cm) {
    for (auto& e : entities_) {
        if (e.id == entityId) {
            e.spec.resize(width_cm, depth_cm, height_cm);
            return true;
        }
    }
    return false;
}

bool RoomLayout::removeEntity(int32_t entityId) {
    for (size_t i = 0; i != entities_.size(); ++i) {
        if (entities_[i].id == entityId) {
            entities_.erase(entities_.begin() + static_cast<ptrdiff_t>(i));
            return true;
        }
    }
    return false;
}

RoomSnapshot RoomLayout::captureSnapshot() const {
    return {spaceName_, width_cm_, length_cm_, ceiling_cm_, nextEntityId_, entities_};
}

bool RoomLayout::restoreSnapshot(const RoomSnapshot& snap) {
    spaceName_ = snap.spaceName;
    width_cm_ = snap.width_cm;
    length_cm_ = snap.length_cm;
    ceiling_cm_ = snap.ceiling_cm;
    nextEntityId_ = snap.nextEntityId;
    entities_ = snap.entities;
    clearGpuMeshBuffers();
    return true;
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

    std::string mtlPath = filepath;
    size_t dotPos = mtlPath.find_last_of('.');
    if (dotPos != std::string::npos) {
        mtlPath = mtlPath.substr(0, dotPos) + ".mtl";
    } else {
        mtlPath += ".mtl";
    }

    std::string mtlFilename = mtlPath;
    size_t slashPos = mtlFilename.find_last_of("/\\");
    if (slashPos != std::string::npos) {
        mtlFilename = mtlFilename.substr(slashPos + 1);
    }

    std::ofstream mtl(mtlPath);
    if (mtl.is_open()) {
        mtl << "# BriansFurnishings PBR-Ready Material Library (GNU AGPLv3)\n"
            << "newmtl Mat_Floor\nKd 0.78 0.76 0.72\nKs 0.10 0.10 0.10\nNs 32.0\n\n"
            << "newmtl Mat_Wall\nKd 0.92 0.92 0.90\nKs 0.05 0.05 0.05\nNs 16.0\n\n"
            << "newmtl Mat_Solid_Walnut\nKd 0.36 0.20 0.10\nKs 0.25 0.20 0.15\nNs 64.0\n\n"
            << "newmtl Mat_316_Stainless_Steel\nKd 0.75 0.77 0.80\nKs 0.85 0.85 0.88\nNs 220.0\n\n"
            << "newmtl Mat_Brushed_Brass\nKd 0.82 0.65 0.28\nKs 0.80 0.70 0.40\nNs 180.0\n\n"
            << "newmtl Mat_Vitreous_China\nKd 0.97 0.97 0.98\nKs 0.65 0.65 0.68\nNs 160.0\n\n"
            << "newmtl Mat_Brushed_Aluminum\nKd 0.70 0.72 0.75\nKs 0.70 0.70 0.72\nNs 150.0\n\n"
            << "newmtl Mat_Tempered_Glass\nKd 0.60 0.80 0.85\nKs 0.90 0.95 1.00\nNs 300.0\nd 0.45\n\n"
            << "newmtl Mat_Carbon_Fiber\nKd 0.14 0.15 0.17\nKs 0.45 0.45 0.48\nNs 120.0\n\n"
            << "newmtl Mat_Chrome_Hardware\nKd 0.88 0.89 0.91\nKs 0.95 0.95 0.98\nNs 260.0\n";
    }

    out << "# BriansFurnishings Parametric Sub-Mesh OBJ Export (Units: Meters)\n";
    out << "# Target Engine: BriansGameEngineEditor | License: GNU AGPLv3\n";
    out << "mtllib " << mtlFilename << "\n";
    out << std::fixed << std::setprecision(4);

    int vertexOffset = 1;

    auto sanitize = [](std::string s) {
        for (char& c : s) {
            if (c == ' ' || c == '&' || c == '-' || c == '/') c = '_';
        }
        return s;
    };

    auto mapMaterial = [&](const std::string& matStr) -> std::string {
        return "Mat_" + sanitize(matStr);
    };

    auto emitBox = [&](const std::string& partName, const std::string& matName,
                       double minX, double maxX, double minY, double maxY, double minZ, double maxZ) {
        out << "\no " << partName << "\n";
        out << "usemtl " << matName << "\n";
        double x0 = minX / 100.0, x1 = maxX / 100.0;
        double y0 = minY / 100.0, y1 = maxY / 100.0;
        double z0 = minZ / 100.0, z1 = maxZ / 100.0;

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

    emitBox("Room_Floor_Slab", "Mat_Floor", 0.0, width_cm_, -10.0, 0.0, 0.0, length_cm_);
    emitBox("Room_Wall_North", "Mat_Wall", -15.0, width_cm_, 0.0, ceiling_cm_, -15.0, 0.0);
    emitBox("Room_Wall_West", "Mat_Wall", -15.0, 0.0, 0.0, ceiling_cm_, 0.0, length_cm_);

    for (const auto& e : entities_) {
        BoundingBox3D b = computeAABB(e, 0.0);
        std::string prefix = sanitize(e.spec.getSku() + "_" + e.spec.getName());
        std::string mat = mapMaterial(e.spec.getMaterialString());
        AssetCategory cat = e.spec.getCategory();
        std::string nameLower = e.spec.getName();

        double w = b.maxX - b.minX;
        double h = b.maxY - b.minY;
        double d = b.maxZ - b.minZ;

        if (cat == AssetCategory::Furniture) {
            double topThick = std::min(6.0, h * 0.10);
            double apronH = std::min(8.0, h * 0.12);
            double legW = std::min(8.0, std::min(w, d) * 0.12);
            double inset = legW * 0.6;
            double legTopY = b.maxY - topThick;

            emitBox(prefix + "_Tabletop", mat, b.minX, b.maxX, legTopY, b.maxY, b.minZ, b.maxZ);
            emitBox(prefix + "_Apron_Frame", mat, b.minX + inset, b.maxX - inset, legTopY - apronH, legTopY, b.minZ + inset, b.maxZ - inset);
            emitBox(prefix + "_Leg_NW", mat, b.minX + inset, b.minX + inset + legW, b.minY, legTopY, b.minZ + inset, b.minZ + inset + legW);
            emitBox(prefix + "_Leg_NE", mat, b.maxX - inset - legW, b.maxX - inset, b.minY, legTopY, b.minZ + inset, b.minZ + inset + legW);
            emitBox(prefix + "_Leg_SW", mat, b.minX + inset, b.minX + inset + legW, b.minY, legTopY, b.maxZ - inset - legW, b.maxZ - inset);
            emitBox(prefix + "_Leg_SE", mat, b.maxX - inset - legW, b.maxX - inset, b.minY, legTopY, b.maxZ - inset - legW, b.maxZ - inset);

        } else if (cat == AssetCategory::PlumbingFixture && nameLower.find("Toilet") != std::string::npos) {
            double baseH = h * 0.45;
            double bowlH = h * 0.40;
            double tankD = d * 0.30;
            emitBox(prefix + "_Pedestal_Base", mat, b.minX + w * 0.22, b.maxX - w * 0.22, b.minY, b.minY + baseH, b.minZ + d * 0.15, b.maxZ - d * 0.15);
            emitBox(prefix + "_Bowl_Body", mat, b.minX + w * 0.08, b.maxX - w * 0.08, b.minY + baseH, b.minY + baseH + bowlH, b.minZ + tankD, b.maxZ);
            emitBox(prefix + "_Seat_Ring", "Mat_Chrome_Hardware", b.minX + w * 0.10, b.maxX - w * 0.10, b.minY + baseH + bowlH, b.minY + baseH + bowlH + 2.5, b.minZ + tankD + 2.0, b.maxZ - 1.5);
            emitBox(prefix + "_Cistern_Tank", mat, b.minX + w * 0.05, b.maxX - w * 0.05, b.minY + baseH, b.maxY, b.minZ, b.minZ + tankD);

        } else if (cat == AssetCategory::PlumbingFixture) {
            double rim = 5.0;
            double floorThick = 3.0;
            double deckRear = 10.0;
            double midX = (b.minX + b.maxX) * 0.5;
            double fz = b.minZ + deckRear * 0.5;

            emitBox(prefix + "_Basin_Bottom", mat, b.minX, b.maxX, b.minY, b.minY + floorThick, b.minZ, b.maxZ);
            emitBox(prefix + "_Basin_Wall_Rear", mat, b.minX, b.maxX, b.minY + floorThick, b.maxY, b.minZ, b.minZ + deckRear);
            emitBox(prefix + "_Basin_Wall_Front", mat, b.minX, b.maxX, b.minY + floorThick, b.maxY, b.maxZ - rim, b.maxZ);
            emitBox(prefix + "_Basin_Wall_Left", mat, b.minX, b.minX + rim, b.minY + floorThick, b.maxY, b.minZ + deckRear, b.maxZ - rim);
            emitBox(prefix + "_Basin_Wall_Right", mat, b.maxX - rim, b.maxX, b.minY + floorThick, b.maxY, b.minZ + deckRear, b.maxZ - rim);

            emitBox(prefix + "_Faucet_Stem", "Mat_Chrome_Hardware", midX - 2.0, midX + 2.0, b.maxY, b.maxY + 26.0, fz - 2.0, fz + 2.0);
            emitBox(prefix + "_Faucet_Spout", "Mat_Chrome_Hardware", midX - 1.5, midX + 1.5, b.maxY + 23.0, b.maxY + 26.0, fz + 2.0, fz + 18.0);
            emitBox(prefix + "_Faucet_Aerator", "Mat_Chrome_Hardware", midX - 1.5, midX + 1.5, b.maxY + 19.0, b.maxY + 23.0, fz + 15.0, fz + 18.0);
            emitBox(prefix + "_Faucet_Handle", "Mat_Chrome_Hardware", midX + 5.0, midX + 8.0, b.maxY, b.maxY + 9.0, fz - 1.5, fz + 1.5);

        } else if (cat == AssetCategory::Appliance) {
            double doorThick = 5.0;
            double bodyMaxZ = b.maxZ - doorThick;
            double splitY = b.minY + h * 0.30;
            double midX = (b.minX + b.maxX) * 0.5;

            emitBox(prefix + "_Chassis", mat, b.minX, b.maxX, b.minY, b.maxY, b.minZ, bodyMaxZ);
            emitBox(prefix + "_Freezer_Drawer", mat, b.minX + 0.5, b.maxX - 0.5, b.minY + 1.0, splitY - 1.0, bodyMaxZ, b.maxZ);
            emitBox(prefix + "_Door_Left", mat, b.minX + 0.5, midX - 0.4, splitY + 1.0, b.maxY - 0.5, bodyMaxZ, b.maxZ);
            emitBox(prefix + "_Door_Right", mat, midX + 0.4, b.maxX - 0.5, splitY + 1.0, b.maxY - 0.5, bodyMaxZ, b.maxZ);
            emitBox(prefix + "_Handle_Left", "Mat_Chrome_Hardware", midX - 5.0, midX - 3.0, splitY + 18.0, b.maxY - 25.0, b.maxZ, b.maxZ + 3.5);
            emitBox(prefix + "_Handle_Right", "Mat_Chrome_Hardware", midX + 3.0, midX + 5.0, splitY + 18.0, b.maxY - 25.0, b.maxZ, b.maxZ + 3.5);
            emitBox(prefix + "_Handle_Freezer", "Mat_Chrome_Hardware", b.minX + 15.0, b.maxX - 15.0, splitY - 6.0, splitY - 4.0, b.maxZ, b.maxZ + 3.5);

        } else {
            double toeH = 10.0;
            double doorThick = 2.2;
            double midX = (b.minX + b.maxX) * 0.5;
            emitBox(prefix + "_Toe_Kick", mat, b.minX, b.maxX, b.minY, b.minY + toeH, b.minZ, b.maxZ - 6.0);
            emitBox(prefix + "_Carcass", mat, b.minX, b.maxX, b.minY + toeH, b.maxY, b.minZ, b.maxZ - doorThick);
            emitBox(prefix + "_Cabinet_Door_L", mat, b.minX + 0.3, midX - 0.3, b.minY + toeH + 0.3, b.maxY - 0.3, b.maxZ - doorThick, b.maxZ);
            emitBox(prefix + "_Cabinet_Door_R", mat, midX + 0.3, b.maxX - 0.3, b.minY + toeH + 0.3, b.maxY - 0.3, b.maxZ - doorThick, b.maxZ);
            emitBox(prefix + "_Pull_L", "Mat_Chrome_Hardware", midX - 4.5, midX - 3.0, b.maxY - 18.0, b.maxY - 6.0, b.maxZ, b.maxZ + 2.5);
            emitBox(prefix + "_Pull_R", "Mat_Chrome_Hardware", midX + 3.0, midX + 4.5, b.maxY - 18.0, b.maxY - 6.0, b.maxZ, b.maxZ + 2.5);
        }
    }

    return true;
}

} // namespace BriansFurnishings

namespace {

BF_MaterialType parseMaterialEnum(const std::string& matStr) {
    if (matStr == "Solid Walnut") return BF_MAT_SOLID_WALNUT;
    if (matStr == "Brushed Aluminum") return BF_MAT_BRUSHED_ALUMINUM;
    if (matStr == "Vitreous China") return BF_MAT_VITREOUS_CHINA;
    if (matStr == "Brushed Brass") return BF_MAT_BRUSHED_BRASS;
    if (matStr == "316 Stainless Steel") return BF_MAT_STAINLESS_STEEL;
    if (matStr == "Tempered Glass") return BF_MAT_TEMPERED_GLASS;
    if (matStr == "Carbon Fiber") return BF_MAT_CARBON_FIBER;
    return BF_MAT_SOLID_WALNUT;
}

void appendTriangulatedBox(
    std::vector<BF_GpuVertex>& verts,
    std::vector<uint32_t>& indices,
    std::vector<BF_SubMeshRange>& submeshes,
    const std::string& partName,
    BF_MaterialType mat,
    double minX, double maxX, double minY, double maxY, double minZ, double maxZ) {

    float x0 = static_cast<float>(minX / 100.0);
    float x1 = static_cast<float>(maxX / 100.0);
    float y0 = static_cast<float>(minY / 100.0);
    float y1 = static_cast<float>(maxY / 100.0);
    float z0 = static_cast<float>(minZ / 100.0);
    float z1 = static_cast<float>(maxZ / 100.0);

    float dx = x1 - x0;
    float dy = y1 - y0;
    float dz = z1 - z0;

    uint32_t indexStart = static_cast<uint32_t>(indices.size());

    auto pushQuad = [&](
        float p0x, float p0y, float p0z,
        float p1x, float p1y, float p1z,
        float p2x, float p2y, float p2z,
        float p3x, float p3y, float p3z,
        float nx, float ny, float nz,
        float uMax, float vMax) {

        uint32_t base = static_cast<uint32_t>(verts.size());
        verts.push_back({p0x, p0y, p0z, nx, ny, nz, 0.0f, 0.0f});
        verts.push_back({p1x, p1y, p1z, nx, ny, nz, uMax, 0.0f});
        verts.push_back({p2x, p2y, p2z, nx, ny, nz, uMax, vMax});
        verts.push_back({p3x, p3y, p3z, nx, ny, nz, 0.0f, vMax});

        indices.push_back(base + 0);
        indices.push_back(base + 1);
        indices.push_back(base + 2);
        indices.push_back(base + 0);
        indices.push_back(base + 2);
        indices.push_back(base + 3);
    };

    pushQuad(x0, y0, z1,  x1, y0, z1,  x1, y1, z1,  x0, y1, z1,   0.0f,  0.0f,  1.0f, dx, dy);
    pushQuad(x1, y0, z0,  x0, y0, z0,  x0, y1, z0,  x1, y1, z0,   0.0f,  0.0f, -1.0f, dx, dy);
    pushQuad(x1, y0, z1,  x1, y0, z0,  x1, y1, z0,  x1, y1, z1,   1.0f,  0.0f,  0.0f, dz, dy);
    pushQuad(x0, y0, z0,  x0, y0, z1,  x0, y1, z1,  x0, y1, z0,  -1.0f,  0.0f,  0.0f, dz, dy);
    pushQuad(x0, y1, z1,  x1, y1, z1,  x1, y1, z0,  x0, y1, z0,   0.0f,  1.0f,  0.0f, dx, dz);
    pushQuad(x0, y0, z0,  x1, y0, z0,  x1, y0, z1,  x0, y0, z1,   0.0f, -1.0f,  0.0f, dx, dz);

    BF_SubMeshRange range{};
    size_t copyLen = std::min(partName.size(), sizeof(range.name) - 1);
    for (size_t k = 0; k != copyLen; ++k) {
        range.name[k] = partName[k];
    }
    range.name[copyLen] = '\0';
    range.material = mat;
    range.index_offset = indexStart;
    range.index_count = static_cast<uint32_t>(indices.size()) - indexStart;
    submeshes.push_back(range);
}

} // namespace

namespace BriansFurnishings {

bool RoomLayout::buildGpuMeshBuffers() {
    clearGpuMeshBuffers();

    auto sanitize = [](std::string s) {
        for (char& c : s) {
            if (c == ' ' || c == '&' || c == '-' || c == '/') c = '_';
        }
        return s;
    };

    auto emitBox = [&](const std::string& partName, BF_MaterialType mat,
                       double minX, double maxX, double minY, double maxY, double minZ, double maxZ) {
        appendTriangulatedBox(gpuVertices_, gpuIndices_, gpuSubmeshes_, partName, mat,
                              minX, maxX, minY, maxY, minZ, maxZ);
    };

    emitBox("Room_Floor_Slab", BF_MAT_FLOOR, 0.0, width_cm_, -10.0, 0.0, 0.0, length_cm_);
    emitBox("Room_Wall_North", BF_MAT_WALL, -15.0, width_cm_, 0.0, ceiling_cm_, -15.0, 0.0);
    emitBox("Room_Wall_West", BF_MAT_WALL, -15.0, 0.0, 0.0, ceiling_cm_, 0.0, length_cm_);

    for (const auto& e : entities_) {
        BoundingBox3D b = computeAABB(e, 0.0);
        std::string prefix = sanitize(e.spec.getSku() + "_" + e.spec.getName());
        BF_MaterialType mat = parseMaterialEnum(e.spec.getMaterialString());
        AssetCategory cat = e.spec.getCategory();
        std::string nameLower = e.spec.getName();

        double w = b.maxX - b.minX;
        double h = b.maxY - b.minY;
        double d = b.maxZ - b.minZ;

        if (cat == AssetCategory::Furniture) {
            double topThick = std::min(6.0, h * 0.10);
            double apronH = std::min(8.0, h * 0.12);
            double legW = std::min(8.0, std::min(w, d) * 0.12);
            double inset = legW * 0.6;
            double legTopY = b.maxY - topThick;

            emitBox(prefix + "_Tabletop", mat, b.minX, b.maxX, legTopY, b.maxY, b.minZ, b.maxZ);
            emitBox(prefix + "_Apron_Frame", mat, b.minX + inset, b.maxX - inset, legTopY - apronH, legTopY, b.minZ + inset, b.maxZ - inset);
            emitBox(prefix + "_Leg_NW", mat, b.minX + inset, b.minX + inset + legW, b.minY, legTopY, b.minZ + inset, b.minZ + inset + legW);
            emitBox(prefix + "_Leg_NE", mat, b.maxX - inset - legW, b.maxX - inset, b.minY, legTopY, b.minZ + inset, b.minZ + inset + legW);
            emitBox(prefix + "_Leg_SW", mat, b.minX + inset, b.minX + inset + legW, b.minY, legTopY, b.maxZ - inset - legW, b.maxZ - inset);
            emitBox(prefix + "_Leg_SE", mat, b.maxX - inset - legW, b.maxX - inset, b.minY, legTopY, b.maxZ - inset - legW, b.maxZ - inset);

        } else if (cat == AssetCategory::PlumbingFixture && nameLower.find("Toilet") != std::string::npos) {
            double baseH = h * 0.45;
            double bowlH = h * 0.40;
            double tankD = d * 0.30;
            emitBox(prefix + "_Pedestal_Base", mat, b.minX + w * 0.22, b.maxX - w * 0.22, b.minY, b.minY + baseH, b.minZ + d * 0.15, b.maxZ - d * 0.15);
            emitBox(prefix + "_Bowl_Body", mat, b.minX + w * 0.08, b.maxX - w * 0.08, b.minY + baseH, b.minY + baseH + bowlH, b.minZ + tankD, b.maxZ);
            emitBox(prefix + "_Seat_Ring", BF_MAT_CHROME_HARDWARE, b.minX + w * 0.10, b.maxX - w * 0.10, b.minY + baseH + bowlH, b.minY + baseH + bowlH + 2.5, b.minZ + tankD + 2.0, b.maxZ - 1.5);
            emitBox(prefix + "_Cistern_Tank", mat, b.minX + w * 0.05, b.maxX - w * 0.05, b.minY + baseH, b.maxY, b.minZ, b.minZ + tankD);

        } else if (cat == AssetCategory::PlumbingFixture) {
            double rim = 5.0;
            double floorThick = 3.0;
            double deckRear = 10.0;
            double midX = (b.minX + b.maxX) * 0.5;
            double fz = b.minZ + deckRear * 0.5;

            emitBox(prefix + "_Basin_Bottom", mat, b.minX, b.maxX, b.minY, b.minY + floorThick, b.minZ, b.maxZ);
            emitBox(prefix + "_Basin_Wall_Rear", mat, b.minX, b.maxX, b.minY + floorThick, b.maxY, b.minZ, b.minZ + deckRear);
            emitBox(prefix + "_Basin_Wall_Front", mat, b.minX, b.maxX, b.minY + floorThick, b.maxY, b.maxZ - rim, b.maxZ);
            emitBox(prefix + "_Basin_Wall_Left", mat, b.minX, b.minX + rim, b.minY + floorThick, b.maxY, b.minZ + deckRear, b.maxZ - rim);
            emitBox(prefix + "_Basin_Wall_Right", mat, b.maxX - rim, b.maxX, b.minY + floorThick, b.maxY, b.minZ + deckRear, b.maxZ - rim);

            emitBox(prefix + "_Faucet_Stem", BF_MAT_CHROME_HARDWARE, midX - 2.0, midX + 2.0, b.maxY, b.maxY + 26.0, fz - 2.0, fz + 2.0);
            emitBox(prefix + "_Faucet_Spout", BF_MAT_CHROME_HARDWARE, midX - 1.5, midX + 1.5, b.maxY + 23.0, b.maxY + 26.0, fz + 2.0, fz + 18.0);
            emitBox(prefix + "_Faucet_Aerator", BF_MAT_CHROME_HARDWARE, midX - 1.5, midX + 1.5, b.maxY + 19.0, b.maxY + 23.0, fz + 15.0, fz + 18.0);
            emitBox(prefix + "_Faucet_Handle", BF_MAT_CHROME_HARDWARE, midX + 5.0, midX + 8.0, b.maxY, b.maxY + 9.0, fz - 1.5, fz + 1.5);

        } else if (cat == AssetCategory::Appliance) {
            double doorThick = 5.0;
            double bodyMaxZ = b.maxZ - doorThick;
            double splitY = b.minY + h * 0.30;
            double midX = (b.minX + b.maxX) * 0.5;

            emitBox(prefix + "_Chassis", mat, b.minX, b.maxX, b.minY, b.maxY, b.minZ, bodyMaxZ);
            emitBox(prefix + "_Freezer_Drawer", mat, b.minX + 0.5, b.maxX - 0.5, b.minY + 1.0, splitY - 1.0, bodyMaxZ, b.maxZ);
            emitBox(prefix + "_Door_Left", mat, b.minX + 0.5, midX - 0.4, splitY + 1.0, b.maxY - 0.5, bodyMaxZ, b.maxZ);
            emitBox(prefix + "_Door_Right", mat, midX + 0.4, b.maxX - 0.5, splitY + 1.0, b.maxY - 0.5, bodyMaxZ, b.maxZ);
            emitBox(prefix + "_Handle_Left", BF_MAT_CHROME_HARDWARE, midX - 5.0, midX - 3.0, splitY + 18.0, b.maxY - 25.0, b.maxZ, b.maxZ + 3.5);
            emitBox(prefix + "_Handle_Right", BF_MAT_CHROME_HARDWARE, midX + 3.0, midX + 5.0, splitY + 18.0, b.maxY - 25.0, b.maxZ, b.maxZ + 3.5);
            emitBox(prefix + "_Handle_Freezer", BF_MAT_CHROME_HARDWARE, b.minX + 15.0, b.maxX - 15.0, splitY - 6.0, splitY - 4.0, b.maxZ, b.maxZ + 3.5);

        } else {
            double toeH = 10.0;
            double doorThick = 2.2;
            double midX = (b.minX + b.maxX) * 0.5;
            emitBox(prefix + "_Toe_Kick", mat, b.minX, b.maxX, b.minY, b.minY + toeH, b.minZ, b.maxZ - 6.0);
            emitBox(prefix + "_Carcass", mat, b.minX, b.maxX, b.minY + toeH, b.maxY, b.minZ, b.maxZ - doorThick);
            emitBox(prefix + "_Cabinet_Door_L", mat, b.minX + 0.3, midX - 0.3, b.minY + toeH + 0.3, b.maxY - 0.3, b.maxZ - doorThick, b.maxZ);
            emitBox(prefix + "_Cabinet_Door_R", mat, midX + 0.3, b.maxX - 0.3, b.minY + toeH + 0.3, b.maxY - 0.3, b.maxZ - doorThick, b.maxZ);
            emitBox(prefix + "_Pull_L", BF_MAT_CHROME_HARDWARE, midX - 4.5, midX - 3.0, b.maxY - 18.0, b.maxY - 6.0, b.maxZ, b.maxZ + 2.5);
            emitBox(prefix + "_Pull_R", BF_MAT_CHROME_HARDWARE, midX + 3.0, midX + 4.5, b.maxY - 18.0, b.maxY - 6.0, b.maxZ, b.maxZ + 2.5);
        }
    }

    return !gpuVertices_.empty();
}

bool RoomLayout::getGpuMeshView(BF_MeshBufferView* outView) const {
    if (!outView || gpuVertices_.empty()) return false;
    outView->vertices = gpuVertices_.data();
    outView->vertex_count = static_cast<uint32_t>(gpuVertices_.size());
    outView->indices = gpuIndices_.data();
    outView->index_count = static_cast<uint32_t>(gpuIndices_.size());
    outView->submeshes = gpuSubmeshes_.data();
    outView->submesh_count = static_cast<uint32_t>(gpuSubmeshes_.size());
    return true;
}

void RoomLayout::clearGpuMeshBuffers() {
    gpuVertices_.clear();
    gpuIndices_.clear();
    gpuSubmeshes_.clear();
}

bool RoomLayout::exportToBDB(const std::string& filepath, bool includeGpuMesh) const {
    std::vector<uint8_t> payload;
    payload.reserve(4096);

    auto pushBytes = [&](const void* ptr, size_t n) {
        const auto* b = reinterpret_cast<const uint8_t*>(ptr);
        payload.insert(payload.end(), b, b + n);
    };
    auto writeU8  = [&](uint8_t v)  { pushBytes(&v, sizeof(v)); };
    auto writeI32 = [&](int32_t v)  { pushBytes(&v, sizeof(v)); };
    auto writeU32 = [&](uint32_t v) { pushBytes(&v, sizeof(v)); };
    auto writeF64 = [&](double v)   { pushBytes(&v, sizeof(v)); };
    auto writeStr = [&](const std::string& s) {
        uint32_t len = static_cast<uint32_t>(s.size());
        writeU32(len);
        if (len != 0) pushBytes(s.data(), len);
    };

    // Serialize Room Header + Entity Records into raw buffer
    writeStr(spaceName_);
    writeF64(width_cm_);
    writeF64(length_cm_);
    writeF64(ceiling_cm_);
    writeU32(static_cast<uint32_t>(entities_.size()));

    for (const auto& e : entities_) {
        Dimensions d = e.spec.getDimensions();
        UtilityRequirements u = e.spec.getUtilities();

        writeStr(e.spec.getSku());
        writeStr(e.spec.getName());
        writeU8(static_cast<uint8_t>(e.spec.getCategory()));
        writeU8(static_cast<uint8_t>(e.spec.getPrimaryMaterial()));
        writeU8(static_cast<uint8_t>(e.installer));

        writeF64(d.width_cm);
        writeF64(d.depth_cm);
        writeF64(d.height_cm);

        writeF64(e.x_cm);
        writeF64(e.y_cm);
        writeF64(e.z_cm);
        writeF64(e.rotation_deg);
        writeF64(e.required_clearance_cm);

        writeU8(u.requiresWaterSupply ? 1 : 0);
        writeU8(u.requiresDrainage ? 1 : 0);
        writeI32(static_cast<int32_t>(u.voltage));
        writeF64(u.amperage);
    }

    if (includeGpuMesh) {
        RoomLayout tempCopy(*this);
        tempCopy.buildGpuMeshBuffers();
        BF_MeshBufferView view{};
        if (tempCopy.getGpuMeshView(&view)) {
            writeU8(1);
            writeU32(view.vertex_count);
            writeU32(view.index_count);
            writeU32(view.submesh_count);
            pushBytes(view.vertices, view.vertex_count * sizeof(BF_GpuVertex));
            pushBytes(view.indices, view.index_count * sizeof(uint32_t));
            pushBytes(view.submeshes, view.submesh_count * sizeof(BF_SubMeshRange));
        } else {
            writeU8(0);
        }
    } else {
        writeU8(0);
    }

    std::ofstream out(filepath, std::ios::binary);
    if (!out.is_open()) return false;

    const char magic[4] = { 'B', 'D', 'B', '2' };
    out.write(magic, 4);
    uint32_t version = 2;
    out.write(reinterpret_cast<const char*>(&version), sizeof(version));

#ifdef BF_HAS_IGDC
    uint8_t codecFlag = 1; // 1 = Compressed with BriansDB igdc::compress(StreamType::Database)
    std::vector<uint8_t> stored = igdc::compress(std::span<const uint8_t>(payload), igdc::StreamType::Database);
#else
    uint8_t codecFlag = 0; // 0 = Raw uncompressed payload
    const std::vector<uint8_t>& stored = payload;
#endif

    uint64_t rawSize = payload.size();
    uint64_t storedSize = stored.size();
    out.write(reinterpret_cast<const char*>(&codecFlag), sizeof(codecFlag));
    out.write(reinterpret_cast<const char*>(&rawSize), sizeof(rawSize));
    out.write(reinterpret_cast<const char*>(&storedSize), sizeof(storedSize));
    if (storedSize != 0) {
        out.write(reinterpret_cast<const char*>(stored.data()), storedSize);
    }

    std::cout << "[BDB2] Serialized " << rawSize << " B -> " << storedSize << " B ("
              << (codecFlag == 1 ? "BriansDB IGDC Database Codec" : "Raw") << ")" << std::endl;
    return out.good();
}

bool RoomLayout::importFromBDB(const std::string& filepath, RoomLayout& outRoom) {
    std::ifstream in(filepath, std::ios::binary);
    if (!in.is_open()) return false;

    char magic[4]{};
    if (!in.read(magic, 4) || std::memcmp(magic, "BDB2", 4) != 0) return false;

    uint32_t version = 0;
    uint8_t codecFlag = 0;
    uint64_t rawSize = 0;
    uint64_t storedSize = 0;
    in.read(reinterpret_cast<char*>(&version), sizeof(version));
    in.read(reinterpret_cast<char*>(&codecFlag), sizeof(codecFlag));
    in.read(reinterpret_cast<char*>(&rawSize), sizeof(rawSize));
    in.read(reinterpret_cast<char*>(&storedSize), sizeof(storedSize));
    if (!in.good() || version != 2) return false;

    std::vector<uint8_t> stored(storedSize);
    if (storedSize != 0 && !in.read(reinterpret_cast<char*>(stored.data()), storedSize)) return false;

    std::vector<uint8_t> payload;
    if (codecFlag == 1) {
#ifdef BF_HAS_IGDC
        payload = igdc::decompress(std::span<const uint8_t>(stored));
#else
        return false;
#endif
    } else {
        payload = std::move(stored);
    }

    size_t pos = 0;
    auto hasBytes = [&](size_t n) -> bool {
        return !std::signbit(static_cast<double>(payload.size()) - static_cast<double>(pos + n));
    };
    auto readBytes = [&](void* dst, size_t n) -> bool {
        if (!hasBytes(n)) return false;
        std::memcpy(dst, payload.data() + pos, n);
        pos += n;
        return true;
    };
    auto readU8  = [&](uint8_t& v)  { return readBytes(&v, sizeof(v)); };
    auto readI32 = [&](int32_t& v)  { return readBytes(&v, sizeof(v)); };
    auto readU32 = [&](uint32_t& v) { return readBytes(&v, sizeof(v)); };
    auto readF64 = [&](double& v)   { return readBytes(&v, sizeof(v)); };
    auto readStr = [&](std::string& s) -> bool {
        uint32_t len = 0;
        if (!readU32(len) || !hasBytes(len)) return false;
        s.assign(reinterpret_cast<const char*>(payload.data() + pos), len);
        pos += len;
        return true;
    };

    std::string spaceName;
    double w = 0.0, l = 0.0, c = 0.0;
    uint32_t count = 0;
    if (!readStr(spaceName) || !readF64(w) || !readF64(l) || !readF64(c) || !readU32(count)) return false;

    RoomLayout loaded(spaceName, w, l, c);
    for (uint32_t i = 0; i != count; ++i) {
        std::string sku, name;
        uint8_t catU8 = 0, matU8 = 0, instU8 = 0, water = 0, drain = 0;
        double dw = 0.0, dd = 0.0, dh = 0.0, x = 0.0, y = 0.0, z = 0.0, rot = 0.0, clr = 0.0, amps = 0.0;
        int32_t volts = 0;

        if (!readStr(sku) || !readStr(name) ||
            !readU8(catU8) || !readU8(matU8) || !readU8(instU8) ||
            !readF64(dw) || !readF64(dd) || !readF64(dh) ||
            !readF64(x) || !readF64(y) || !readF64(z) || !readF64(rot) || !readF64(clr) ||
            !readU8(water) || !readU8(drain) || !readI32(volts) || !readF64(amps)) {
            return false;
        }

        FurnishingSpec spec(
            sku, name,
            static_cast<AssetCategory>(catU8),
            {dw, dd, dh},
            static_cast<MaterialType>(matU8),
            {water != 0, drain != 0, volts, amps}
        );
        loaded.placeInViewport(spec, x, y, z, rot, static_cast<InstallerDispatch>(instU8), clr);
    }

    uint8_t hasMesh = 0;
    if (readU8(hasMesh) && hasMesh == 1) {
        uint32_t vCount = 0, iCount = 0, sCount = 0;
        if (!readU32(vCount) || !readU32(iCount) || !readU32(sCount)) return false;
        loaded.gpuVertices_.resize(vCount);
        loaded.gpuIndices_.resize(iCount);
        loaded.gpuSubmeshes_.resize(sCount);
        if (!readBytes(loaded.gpuVertices_.data(), vCount * sizeof(BF_GpuVertex)) ||
            !readBytes(loaded.gpuIndices_.data(), iCount * sizeof(uint32_t)) ||
            !readBytes(loaded.gpuSubmeshes_.data(), sCount * sizeof(BF_SubMeshRange))) {
            return false;
        }
    }

    outRoom = std::move(loaded);
    return true;
}

} // namespace BriansFurnishings
