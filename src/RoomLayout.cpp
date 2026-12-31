#include "RoomLayout.hpp"
#include "Materials.hpp"
#include <map>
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
    entities_.push_back({assignedId, spec, x_cm, y_cm, z_cm, rotation_deg, required_clearance_cm, installer, nullptr});
    return assignedId;
}

int32_t RoomLayout::placeDesign(const FurnitureDesign& design, double x_cm, double y_cm, double z_cm,
                                double rotation_deg, InstallerDispatch installer, double required_clearance_cm) {
    if (design.parts.empty()) return -1;
    auto copy = std::make_shared<FurnitureDesign>(design);
    copy->centerOnOrigin();
    copy->dropToFloor();
    Vec3 size = copy->bounds().size();
    // The piece is listed under whichever material makes up most of its volume.
    std::map<BF_MaterialType, double> volume;
    for (const Part& p : copy->parts) volume[p.material] += partVolumeCm3(p);
    auto main = std::max_element(volume.begin(), volume.end(), [](auto& a, auto& b) { return a.second < b.second; });
    FurnishingSpec spec("BF-STUDIO", copy->name, AssetCategory::Furniture, {size.x, size.z, size.y}, static_cast<MaterialType>(main->first));
    int32_t id = placeInViewport(spec, x_cm, y_cm, z_cm, rotation_deg, installer, required_clearance_cm);
    entities_.back().design = std::move(copy);
    return id;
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

namespace {

// A piece's footprint as a rectangle turned about its own centre. (x, z) names
// the back left corner of the box it occupies at the nearest right angle, which
// is what earlier versions stored.
struct Footprint {
    double cx, cz, halfW, halfD, y0, y1, cosR, sinR;
};

Footprint footprintOf(const ViewportEntity& e, double padding = 0) {
    Dimensions d = e.spec.getDimensions();
    int quarter = ((static_cast<int>(std::lround(e.rotation_deg / 90)) % 4) + 4) % 4;
    double spanX = quarter % 2 ? d.depth_cm : d.width_cm, spanZ = quarter % 2 ? d.width_cm : d.depth_cm;
    double r = e.rotation_deg * 3.14159265358979323846 / 180;
    return {e.x_cm + spanX / 2, e.z_cm + spanZ / 2, d.width_cm / 2 + padding, d.depth_cm / 2 + padding,
            e.y_cm, e.y_cm + d.height_cm, std::cos(r), std::sin(r)};
}
double reachX(const Footprint& f) { return std::abs(f.cosR) * f.halfW + std::abs(f.sinR) * f.halfD; }
double reachZ(const Footprint& f) { return std::abs(f.sinR) * f.halfW + std::abs(f.cosR) * f.halfD; }

bool overlaps(const Footprint& a, const Footprint& b) {
    const double eps = 1e-4;
    if (std::min(a.y1, b.y1) - std::max(a.y0, b.y0) < eps) return false;
    double dx = b.cx - a.cx, dz = b.cz - a.cz;
    for (const Footprint* f : {&a, &b})
        for (int axis = 0; axis < 2; ++axis) {
            double ux = axis ? f->sinR : f->cosR, uz = axis ? f->cosR : -f->sinR;
            auto reach = [&](const Footprint& g) {
                return std::abs(ux * g.cosR - uz * g.sinR) * g.halfW + std::abs(ux * g.sinR + uz * g.cosR) * g.halfD;
            };
            if (reach(a) + reach(b) - std::abs(dx * ux + dz * uz) < eps) return false;
        }
    return true;
}

} // namespace

std::string RoomLayout::getInstallerString(InstallerDispatch installer) {
    switch (installer) {
        case InstallerDispatch::BriansTradesHuman: return "BriansTrades Certified Specialist";
        case InstallerDispatch::GrabABotAutonomous: return "Grab-a-Bot Autonomous Unit";
        case InstallerDispatch::HybridTeam: return "Hybrid (BriansTrades + Grab-a-Bot)";
    }
    return "Unassigned";
}

std::vector<LayoutIssue> RoomLayout::auditLayout() const {
    std::vector<LayoutIssue> issues;
    const double eps = 1e-4;
    for (size_t i = 0; i != entities_.size(); ++i) {
        const ViewportEntity& a = entities_[i];
        Footprint box = footprintOf(a);
        if (box.cx - reachX(box) < -eps || box.cx + reachX(box) > width_cm_ + eps ||
            box.cz - reachZ(box) < -eps || box.cz + reachZ(box) > length_cm_ + eps ||
            box.y0 < -eps || box.y1 > ceiling_cm_ + eps)
            issues.push_back({a.id, 0, false, a.spec.getName() + " extends outside the room."});
        for (size_t j = i + 1; j != entities_.size(); ++j) {
            const ViewportEntity& b = entities_[j];
            Footprint other = footprintOf(b);
            if (overlaps(box, other))
                issues.push_back({a.id, b.id, false, a.spec.getName() + " collides with " + b.spec.getName() + "."});
            else if (overlaps(footprintOf(a, a.required_clearance_cm), other) || overlaps(box, footprintOf(b, b.required_clearance_cm)))
                issues.push_back({a.id, b.id, true, "Not enough clearance between " + a.spec.getName() + " and " + b.spec.getName() + "."});
        }
    }
    return issues;
}

bool RoomLayout::validateSpatialLayout() const {
    std::cout << "=== Spatial Collision & Clearance Audit ===\n";
    auto issues = auditLayout();
    for (const auto& issue : issues)
        std::cout << (issue.clearanceOnly ? "  [CLEARANCE WARNING] " : "  [LAYOUT ERROR] ") << issue.message << "\n";
    if (issues.empty()) std::cout << "  [PASS] All entities fit within room bounds with zero collisions and valid clearances.\n";
    std::cout << "\n";
    return issues.empty();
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
    out << "  \"spaceName\": \"" << jsonEscape(spaceName_) << "\",\n";
    out << "  \"dimensions_cm\": { \"width\": " << width_cm_ << ", \"length\": " << length_cm_ << ", \"ceiling\": " << ceiling_cm_ << " },\n";
    out << "  \"entities\": [\n";

    for (size_t i = 0; i != entities_.size(); ++i) {
        const auto& e = entities_[i];
        Dimensions d = e.spec.getDimensions();
        UtilityRequirements u = e.spec.getUtilities();

        out << "    {\n";
        out << "      \"sku\": \"" << jsonEscape(e.spec.getSku()) << "\",\n";
        out << "      \"name\": \"" << jsonEscape(e.spec.getName()) << "\",\n";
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

bool RoomLayout::exportToGLB(const std::string& filepath) const {
    RoomLayout copy(*this);
    if (!copy.buildGpuMeshBuffers()) return false;
    DesignMesh mesh;
    mesh.vertices = std::move(copy.gpuVertices_);
    mesh.indices = std::move(copy.gpuIndices_);
    for (const BF_SubMeshRange& r : copy.gpuSubmeshes_) mesh.ranges.push_back({0, r.material, r.index_offset, r.index_count});
    return exportGlb(mesh, spaceName_, filepath);
}

bool RoomLayout::exportToOBJ(const std::string& filepath) const {
    RoomLayout copy(*this);
    BF_MeshBufferView view{};
    if (!copy.buildGpuMeshBuffers() || !copy.getGpuMeshView(&view)) return false;

    std::string stem = filepath.ends_with(".obj") ? filepath.substr(0, filepath.size() - 4) : filepath;
    std::ofstream out(filepath), mtl(stem + ".mtl");
    if (!out.is_open() || !mtl.is_open()) return false;

    out << "# BriansFurnishings Room Export: " << spaceName_ << " (Units: Meters)\n"
        << "mtllib " << stem.substr(stem.find_last_of("/\\") + 1) << ".mtl\n";
    for (uint32_t i = 0; i < view.vertex_count; ++i) out << "v " << view.vertices[i].px << ' ' << view.vertices[i].py << ' ' << view.vertices[i].pz << '\n';
    for (uint32_t i = 0; i < view.vertex_count; ++i) out << "vt " << view.vertices[i].u << ' ' << view.vertices[i].v << '\n';
    for (uint32_t i = 0; i < view.vertex_count; ++i) out << "vn " << view.vertices[i].nx << ' ' << view.vertices[i].ny << ' ' << view.vertices[i].nz << '\n';
    std::vector<bool> used(BF_MAT_COUNT);
    for (uint32_t s = 0; s < view.submesh_count; ++s) {
        const BF_SubMeshRange& r = view.submeshes[s];
        used[static_cast<size_t>(r.material)] = true;
        out << "\no " << r.name << "\nusemtl " << materialInfo(r.material).key << '\n';
        for (uint32_t i = r.index_offset; i < r.index_offset + r.index_count; i += 3) {
            out << 'f';
            for (uint32_t k = 0; k < 3; ++k) { uint32_t q = view.indices[i + k] + 1; out << ' ' << q << '/' << q << '/' << q; }
            out << '\n';
        }
    }
    mtl << "# BriansFurnishings material library (GNU AGPLv3)\n";
    for (const MaterialInfo& m : materialCatalog())
        if (used[static_cast<size_t>(m.type)])
            mtl << "newmtl " << m.key << "\nKd " << m.color[0] << ' ' << m.color[1] << ' ' << m.color[2]
                << "\nPr " << m.roughness << "\nPm " << m.metallic << "\nd " << m.opacity << "\n\n";
    return out.good() && mtl.good();
}

} // namespace BriansFurnishings

namespace {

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

    struct Extent { double minX, maxX, minY, maxY, minZ, maxZ; };
    for (const auto& e : entities_) {
        // Each piece is built facing +Z about its own centre, then turned into place.
        const Footprint at = footprintOf(e);
        const size_t firstVertex = gpuVertices_.size();
        const Extent b{-at.halfW, at.halfW, 0, at.y1 - at.y0, -at.halfD, at.halfD};
        std::string prefix = sanitize(e.spec.getSku() + "_" + e.spec.getName());
        BF_MaterialType mat = static_cast<BF_MaterialType>(e.spec.getPrimaryMaterial());
        AssetCategory cat = e.spec.getCategory();
        std::string nameLower = e.spec.getName();

        double w = b.maxX - b.minX;
        double h = b.maxY - b.minY;
        double d = b.maxZ - b.minZ;

        if (e.design) {
            DesignMesh mesh = buildDesignMesh(*e.design);
            const Vec3 made = e.design->bounds().size();       // differs from the spec once resized in the room
            const float sx = static_cast<float>(w / std::max(made.x, .1)), sy = static_cast<float>(h / std::max(made.y, .1)), sz = static_cast<float>(d / std::max(made.z, .1));
            const uint32_t base = static_cast<uint32_t>(gpuVertices_.size()), start = static_cast<uint32_t>(gpuIndices_.size());
            for (BF_GpuVertex v : mesh.vertices) {
                v.px *= sx; v.py *= sy; v.pz *= sz;
                float nx = v.nx / sx, ny = v.ny / sy, nz = v.nz / sz, l = std::sqrt(nx * nx + ny * ny + nz * nz);
                v.nx = nx / l; v.ny = ny / l; v.nz = nz / l;
                gpuVertices_.push_back(v);
            }
            for (uint32_t i : mesh.indices) gpuIndices_.push_back(base + i);
            for (const auto& r : mesh.ranges) {
                BF_SubMeshRange range{};
                std::string part = prefix + "_" + sanitize(e.design->find(r.partId)->name) + "_" + std::to_string(r.partId);
                part.copy(range.name, sizeof(range.name) - 1);
                range.material = r.material;
                range.index_offset = start + r.indexOffset;
                range.index_count = r.indexCount;
                gpuSubmeshes_.push_back(range);
            }

        } else if (cat == AssetCategory::Furniture) {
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

        for (size_t i = firstVertex; i < gpuVertices_.size(); ++i) {
            BF_GpuVertex& v = gpuVertices_[i];
            const float c = static_cast<float>(at.cosR), q = static_cast<float>(at.sinR);
            const float x = v.px, z = v.pz, nx = v.nx, nz = v.nz;
            v.px = c * x + q * z + static_cast<float>(at.cx / 100);
            v.pz = -q * x + c * z + static_cast<float>(at.cz / 100);
            v.py += static_cast<float>(at.y0 / 100);
            v.nx = c * nx + q * nz;
            v.nz = -q * nx + c * nz;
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
    // Version 3 adds the Studio design to each record. Rooms without one stay
    // readable by older builds.
    const uint32_t version = std::any_of(entities_.begin(), entities_.end(), [](const ViewportEntity& e) { return e.design != nullptr; }) ? 3 : 2;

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
        if (version == 3) writeStr(e.design ? designToJson(*e.design) : "");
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
    if (!in.good() || (version != 2 && version != 3)) return false;
    // Never trust a stored size further than the bytes that are really there.
    const auto here = in.tellg();
    in.seekg(0, std::ios::end);
    const auto left = static_cast<uint64_t>(in.tellg() - here);
    in.seekg(here);
    if (storedSize > left) return false;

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
    auto hasBytes = [&](size_t n) -> bool { return n <= payload.size() - pos; };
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

        std::string designJson;
        if (version == 3 && !readStr(designJson)) return false;
        if (catU8 > static_cast<uint8_t>(AssetCategory::Cabinetry) || matU8 >= BF_MAT_COUNT || instU8 > static_cast<uint8_t>(InstallerDispatch::HybridTeam)) return false;

        FurnishingSpec spec(
            sku, name,
            static_cast<AssetCategory>(catU8),
            {dw, dd, dh},
            static_cast<MaterialType>(matU8),
            {water != 0, drain != 0, volts, amps}
        );
        loaded.placeInViewport(spec, x, y, z, rot, static_cast<InstallerDispatch>(instU8), clr);
        if (!designJson.empty()) {
            auto design = std::make_shared<FurnitureDesign>();
            if (!designFromJson(designJson, *design)) return false;
            loaded.entities_.back().design = std::move(design);
        }
    }

    uint8_t hasMesh = 0;
    if (readU8(hasMesh) && hasMesh == 1) {
        uint32_t vCount = 0, iCount = 0, sCount = 0;
        if (!readU32(vCount) || !readU32(iCount) || !readU32(sCount)) return false;
        if (!hasBytes(vCount * sizeof(BF_GpuVertex) + iCount * sizeof(uint32_t) + sCount * sizeof(BF_SubMeshRange))) return false;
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
