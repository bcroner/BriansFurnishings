#include "BriansFurnishingsCAPI.h"
#include "FurnitureDesign.hpp"
#include "Materials.hpp"
#include "RoomLayout.hpp"
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

using namespace BriansFurnishings;
namespace fs = std::filesystem;

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf("FAIL line %d: %s  ", __LINE__, #cond); std::printf(" " __VA_ARGS__); std::printf("\n"); } } while (0)
static bool near(double a, double b, double e = 1e-3) { return std::abs(a - b) <= e; }

// A closed surface has every edge used once in each direction.
static bool watertight(const DesignMesh& m) {
    auto key = [&](uint32_t i) {
        const auto& v = m.vertices[i];
        return std::make_tuple(std::lround(v.px * 1e5), std::lround(v.py * 1e5), std::lround(v.pz * 1e5));
    };
    std::map<std::pair<decltype(key(0)), decltype(key(0))>, int> edges;
    for (size_t i = 0; i < m.indices.size(); i += 3)
        for (size_t k = 0; k < 3; ++k) {
            auto a = key(m.indices[i + k]), b = key(m.indices[i + (k + 1) % 3]);
            if (a == b) continue;
            if (a < b) ++edges[{a, b}]; else --edges[{b, a}];
        }
    for (auto& e : edges) if (e.second) return false;
    return true;
}

static void geometry() {
    Part p;
    p.size = {40, 10, 20};
    p.edge = 0;
    CHECK(near(partVolumeCm3(p), 8000, 1), "%f", partVolumeCm3(p));
    p.shape = PartShape::Round;
    p.size = {10, 30, 10};
    CHECK(near(partVolumeCm3(p) / (M_PI * 25 * 30), 1, .01), "%f", partVolumeCm3(p));
    p.shape = PartShape::Cushion;
    p.size = {50, 14, 50};
    DesignMesh m;
    appendPartMesh(p, m);
    float top = -1;
    for (auto& v : m.vertices) top = std::max(top, v.py);
    CHECK(near(top, .27, 1e-3), "a cushion is as tall as it says: %f", top);
    CHECK(watertight(m));

    for (Vec3 e : {Vec3{10, 20, 30}, Vec3{-75, 40, 170}, Vec3{0, 90, 25}, Vec3{33, -90, 0}}) {
        Basis a = basisFromEuler(e), b = basisFromEuler(eulerFromBasis(a));
        for (int i = 0; i < 3; ++i) CHECK(length(a.axis[i] - b.axis[i]) < 1e-6, "%f %f %f", e.x, e.y, e.z);
    }
}

static void templates() {
    CHECK(furnitureTemplates().size() >= 15);
    for (const auto& t : furnitureTemplates()) {
        auto verify = [&](const FurnitureDesign& d, const std::string& at) {
            std::set<std::string> keys;
            std::set<int> ids;
            for (const Part& p : d.parts) {
                CHECK(keys.insert(p.key).second, "%s repeats key %s", at.c_str(), p.key.c_str());
                CHECK(ids.insert(p.id).second, "%s", at.c_str());
                CHECK(d.slots.count(p.slot), "%s: %s has unknown finish %s", at.c_str(), p.name.c_str(), p.slot.c_str());
                for (int i = 0; i < 3; ++i) CHECK(std::isfinite(p.position[i]) && p.size[i] > 0 && p.size[i] < 500, "%s: %s", at.c_str(), p.name.c_str());
            }
            for (const auto& c : checkDesign(d))
                if (c.title.find("not attached") != std::string::npos || c.title.find("floor") != std::string::npos)
                    CHECK(false, "%s: %s", at.c_str(), c.title.c_str());
        };
        FurnitureDesign d = FurnitureDesign::fromTemplate(t.id);
        CHECK(d.parts.size() >= 3, "%s", t.id.c_str());
        verify(d, t.id);
        for (const auto& c : checkDesign(d)) CHECK(c.level != CheckLevel::Problem, "%s ships with a problem: %s (%s)", t.id.c_str(), c.title.c_str(), c.detail.c_str());
        CHECK(watertight(buildDesignMesh(d)), "%s", t.id.c_str());
        for (const auto& p : t.params) {
            CHECK(p.initial >= p.min && p.initial <= p.max, "%s.%s", t.id.c_str(), p.id.c_str());
            for (double v : {p.min, p.max}) {
                FurnitureDesign e = FurnitureDesign::fromTemplate(t.id);
                CHECK(e.setParam(p.id, v));
                verify(e, t.id + "." + p.id + "=" + std::to_string(v));
            }
        }
        CHECK(near(d.bounds().min.y, 0, .06), "%s stands at %.2f", t.id.c_str(), d.bounds().min.y);
        // The size sliders mean what they say
        if (d.params.count("height")) CHECK(near(d.bounds().max.y, d.param("height"), 1), "%s is %.1f high, asked for %.1f", t.id.c_str(), d.bounds().max.y, d.param("height"));
    }
}

static void editing() {
    FurnitureDesign d = FurnitureDesign::fromTemplate("bookcase");
    size_t n = d.parts.size();
    int side = 0, shelf = 0;
    for (auto& p : d.parts) { if (p.key == "side.l") side = p.id; if (p.key == "shelf.0.2") shelf = p.id; }
    d.find(shelf)->position.y += 6;
    d.find(shelf)->material = BF_MAT_CHERRY;
    double was = d.find(shelf)->position.y;
    int extra = d.addPart(PartShape::Block, BF_MAT_CARRARA);
    d.removePart(side);
    CHECK(d.setParam("width", 140));
    CHECK(d.find(shelf) && near(d.find(shelf)->position.y, was) && d.find(shelf)->material == BF_MAT_CHERRY, "hand edits survive a slider");
    CHECK(near(d.find(shelf)->size.x, 140 - 2 * d.param("panel")));
    CHECK(!d.find(side), "a removed part stays removed");
    CHECK(d.find(extra), "an added part stays");
    CHECK(d.parts.size() == n);
    CHECK(d.setParam("width", 1e9) && d.param("width") == 260);
    CHECK(!d.setParam("nonsense", 1) && !d.setParam("width", NAN));

    DesignHistory h;
    FurnitureDesign e = FurnitureDesign::fromTemplate("sofa");
    for (double w : {60.0, 62.0, 64.0}) { h.record(e, "seatWidth"); e.setParam("seatWidth", w); }
    h.endMerge();
    h.record(e);
    e.removePart(e.parts[0].id);
    CHECK(h.undo(e) && e.param("seatWidth") == 64);
    CHECK(h.undo(e) && e.param("seatWidth") == 66, "one drag is one step");
    CHECK(!h.undo(e));
    CHECK(h.redo(e) && e.param("seatWidth") == 64);

    FurnitureDesign m;
    int a = m.addPart(PartShape::Block, BF_MAT_MAPLE);
    m.find(a)->position = {30, 20, 0};
    m.find(a)->rotation = {10, 20, 30};
    int b = m.addPart(PartShape::Block, BF_MAT_MAPLE);
    m.find(b)->position = {-30, 20, 0};
    int c = m.mirrorPart(a);
    CHECK(m.addPart(PartShape::Block, BF_MAT_MAPLE) && !m.mirrorPart(m.parts.back().id), "a centred part has no twin");
    CHECK(c && near(m.find(c)->rotation.z, -30) && near(m.find(c)->rotation.x, 10));
}

static void checks() {
    auto has = [](const FurnitureDesign& d, const char* title) {
        for (auto& c : checkDesign(d)) if (c.level == CheckLevel::Problem && c.title.find(title) != std::string::npos) return true;
        return false;
    };
    FurnitureDesign d = FurnitureDesign::fromTemplate("dining-chair");
    for (auto& p : d.parts) if (p.key == "seat") { p.position.x += 200; }
    CHECK(has(d, "not attached"));
    d = FurnitureDesign::fromTemplate("bookcase");
    d.setParam("width", 200);
    d.setParam("panel", 1.5);
    CHECK(has(d, "sag"));
    d.setParam("columns", 4);
    CHECK(!has(d, "sag"), "a column fixes it");
    FurnitureDesign lamp;
    Part post; post.name = "Post"; post.size = {4, 150, 4}; post.position = {0, 75, 0};
    lamp.addPart(post);
    CHECK(has(lamp, "tip"));
    post.size = {80, 4, 80}; post.position = {60, 152, 0};
    lamp.addPart(post);
    CHECK(has(lamp, "fall over"));
    for (auto& p : lamp.parts) p.position.y += 10;
    CHECK(has(lamp, "Floating"));
    lamp.dropToFloor();
    CHECK(near(lamp.bounds().min.y, 0));

    auto rows = cutList(FurnitureDesign::fromTemplate("dining-table"));
    int legs = 0;
    for (auto& r : rows) if (r.name == "Leg") legs = r.quantity;
    CHECK(legs == 4, "legs grouped: %d", legs);
    double kg = 0;
    for (auto& r : rows) kg += r.weightKg;
    CHECK(near(kg, FurnitureDesign::fromTemplate("dining-table").weightKg(), .01) && kg > 30 && kg < 90, "%f kg", kg);
}

static void files() {
    fs::path dir = fs::temp_directory_path() / "bf_design_test";
    fs::create_directories(dir);
    for (const auto& t : furnitureTemplates()) {
        FurnitureDesign d = FurnitureDesign::fromTemplate(t.id), e;
        d.name = "Tom\xC3\xA1s \"the\" <chair> \\ \n1";
        std::string error;
        CHECK(designFromJson(designToJson(d), e, &error), "%s", error.c_str());
        CHECK(designToJson(d) == designToJson(e) && e.name == d.name, "%s survives a round trip", t.id.c_str());
    }
    FurnitureDesign d = FurnitureDesign::fromTemplate("armchair"), untouched = d;
    const std::string good = designToJson(d);
    for (std::string bad : {std::string(), std::string("{"), std::string("[1,2]"), std::string("{\"format\":\"brians-furnishings-design\"}"), good.substr(0, good.size() / 2), std::string(100000, '[')}) {
        std::string error;
        CHECK(!designFromJson(bad, untouched, &error) && !error.empty());
    }
    CHECK(designToJson(untouched) == good, "a bad file leaves the design alone");

    auto at = [&](const char* n) { return (dir / n).string(); };
    CHECK(saveDesign(d, at("a.bfd.json")) && loadDesign(at("a.bfd.json"), untouched));
    CHECK(exportGlb(d, at("a.glb")) && exportObj(d, at("a.obj")) && exportStl(d, at("a.stl")) && exportCutListCsv(d, at("a.csv")) && exportBuildSheet(d, at("a.html"), true));
    CHECK(fs::file_size(at("a.stl")) == 84 + 50 * (buildDesignMesh(d).indices.size() / 3));
    CHECK(!saveDesign(d, at("missing/folder/a.bfd.json")));
    CHECK(formatLength(75, false) == "75 cm" && formatLength(74.93, true) == "29 1/2\"" && formatLength(1.27, true) == "1/2\"", "%s %s", formatLength(74.93, true).c_str(), formatLength(1.27, true).c_str());

    // Rooms
    RoomLayout room("Living \"room\"", 500, 400, 270);
    int id = room.placeDesign(d, 20, 0, 30, 0, InstallerDispatch::HybridTeam, 40);
    CHECK(room.auditLayout().empty());
    room.placeDesign(FurnitureDesign::fromTemplate("coffee-table"), 60, 0, 60, 0, InstallerDispatch::HybridTeam);
    CHECK(room.auditLayout().size() == 1 && !room.auditLayout()[0].clearanceOnly);
    room.updateEntityTransform(id, 300, 0, 200, 37);
    CHECK(room.auditLayout().empty());
    CHECK(room.exportToBDB(at("r.bdb"), true) && room.exportToOBJ(at("r.obj")) && room.exportToGLB(at("r.glb")) && room.exportToJSON(at("r.json")));
    RoomLayout back("", 0, 0, 0);
    CHECK(RoomLayout::importFromBDB(at("r.bdb"), back) && back.getEntityCount() == 2 && back.entityAt(0)->design && back.entityAt(0)->rotation_deg == 37);
    back.buildGpuMeshBuffers();
    BF_MeshBufferView view{};
    CHECK(back.getGpuMeshView(&view));
    // The drawn piece fills the footprint that is audited: centred on (x + w/2, z + d/2).
    double w = d.bounds().size().x, dep = d.bounds().size().z, cx = 0, cz = 0, n = 0;
    float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
    for (uint32_t s = 0; s < view.submesh_count; ++s)
        if (std::string(view.submeshes[s].name).find("Tom") == std::string::npos && std::string(view.submeshes[s].name).find("Armchair") != std::string::npos)
            for (uint32_t i = 0; i < view.submeshes[s].index_count; ++i) {
                auto& v = view.vertices[view.indices[view.submeshes[s].index_offset + i]];
                lo[0] = std::min(lo[0], v.px); hi[0] = std::max(hi[0], v.px); lo[1] = std::min(lo[1], v.pz); hi[1] = std::max(hi[1], v.pz); ++n;
            }
    cx = (lo[0] + hi[0]) * 50; cz = (lo[1] + hi[1]) * 50;
    CHECK(n > 0 && near(cx, 300 + w / 2, 4) && near(cz, 200 + dep / 2, 4), "%f %f", cx, cz);
    // A damaged file is refused, not read past its end.
    std::ifstream in(at("r.bdb"), std::ios::binary);
    std::stringstream all; all << in.rdbuf();
    in.close(); // Windows will not delete an open file
    for (size_t cut : {size_t(3), size_t(12), size_t(40), all.str().size() / 3, all.str().size() - 5}) {
        std::ofstream(at("cut.bdb"), std::ios::binary) << all.str().substr(0, cut);
        CHECK(!RoomLayout::importFromBDB(at("cut.bdb"), back), "%zu", cut);
    }
    fs::remove_all(dir);
}

static void materials() {
    CHECK(materialCatalog().size() == BF_MAT_COUNT);
    for (int i = 0; i < BF_MAT_COUNT; ++i) {
        auto t = static_cast<BF_MaterialType>(i);
        BF_MaterialType back;
        CHECK(materialInfo(t).type == t && materialFromKey(materialInfo(t).key, back) && back == t, "%d", i);
        // Seamless: the step across the seam is no bigger than steps inside.
        if (materialInfo(t).pattern == SurfacePattern::Twill) continue; // hard edges everywhere
        const int n = 128;
        auto px = renderMaterialTexture(t, n);
        double seam = 0, inside = 0;
        for (int y = 0; y < n; ++y) {
            auto g = [&](int x) { return double(px[static_cast<size_t>((y * n + x) * 4 + 1)]); };
            seam += std::abs(g(0) - g(n - 1));
            for (int x = 1; x < n; ++x) inside += std::abs(g(x) - g(x - 1)) / (n - 1);
        }
        CHECK(seam <= inside * 1.9 + n, "%s: %f against %f", materialInfo(t).name, seam / n, inside / n);
    }
}

static void cApi() {
    BF_DesignHandle d = bf_design_create("sofa");
    CHECK(d && !bf_design_create("spaceship") && bf_design_set_param(d, "seats", 2) && bf_design_set_finish(d, "Upholstery", "wool-charcoal"));
    CHECK(!bf_design_set_finish(d, "Upholstery", "cheese") && !bf_design_set_finish(d, "Nope", "walnut"));
    double w = 0;
    CHECK(bf_design_get_size(d, &w, nullptr, nullptr) && near(w, 2 * 66 + 32, 2), "%f", w);
    BF_RoomHandle r = bf_room_create("Den", 500, 400, 270);
    int id = bf_room_place_design(r, d, 10, 0, 10, 0, BF_INSTALL_HYBRID, 0);
    BF_EntityInfo info;
    CHECK(id > 0 && bf_room_get_entity(r, 0, &info) && info.is_studio_design && !bf_room_get_entity(r, 1, &info));
    char text[64];
    CHECK(bf_room_audit_layout(r, text, sizeof text) == 0 && !text[0]);
    bf_room_update_entity_transform(r, id, 450, 0, 10, 0);
    CHECK(bf_room_audit_layout(r, text, sizeof text) == 1 && text[0]);
    bf_room_destroy(r);
    bf_design_destroy(d);
}

int main() {
    geometry(); templates(); editing(); checks(); files(); materials(); cApi();
    std::printf(failures ? "%d checks failed\n" : "All design checks passed\n", failures);
    return failures != 0;
}
