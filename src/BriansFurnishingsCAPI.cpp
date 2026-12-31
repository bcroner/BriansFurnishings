#include "BriansFurnishingsCAPI.h"
#include "FurnishingSpec.hpp"
#include "RoomLayout.hpp"
#include "FurnitureDesign.hpp"
#include "Materials.hpp"
#include <algorithm>
#include <string>

using namespace BriansFurnishings;

namespace {

void copyText(char* out, size_t capacity, const std::string& text) {
    if (!out || !capacity) return;
    size_t n = std::min(text.size(), capacity - 1);
    while (n < text.size() && n && (static_cast<unsigned char>(text[n]) & 0xC0) == 0x80) --n; // keep UTF-8 whole
    std::copy_n(text.data(), n, out);
    out[n] = '\0';
}

FurnitureDesign* asDesign(BF_DesignHandle h) { return static_cast<FurnitureDesign*>(h); }

} // namespace

extern "C" {

BF_API int bf_material_get_info(BF_MaterialType material, BF_MaterialInfo* out) {
    if (!out || static_cast<unsigned>(material) >= BF_MAT_COUNT) return 0;
    const MaterialInfo& m = materialInfo(material);
    *out = {m.key, m.name, materialFamilyName(m.family), {m.color[0], m.color[1], m.color[2]}, m.roughness, m.metallic, m.opacity, m.tileCm};
    return 1;
}

BF_API int bf_material_render_texture(BF_MaterialType material, int size, uint8_t* out_rgba) {
    if (!out_rgba || size < 1 || size > 4096 || static_cast<unsigned>(material) >= BF_MAT_COUNT) return 0;
    auto pixels = renderMaterialTexture(material, size);
    std::copy(pixels.begin(), pixels.end(), out_rgba);
    return 1;
}

BF_API int bf_design_template_count(void) { return static_cast<int>(furnitureTemplates().size()); }

BF_API const char* bf_design_template_id(int index) {
    const auto& all = furnitureTemplates();
    return index >= 0 && static_cast<size_t>(index) < all.size() ? all[static_cast<size_t>(index)].id.c_str() : nullptr;
}

BF_API BF_DesignHandle bf_design_create(const char* template_id) {
    if (!template_id || !findTemplate(template_id)) return nullptr;
    return new FurnitureDesign(FurnitureDesign::fromTemplate(template_id));
}

BF_API BF_DesignHandle bf_design_from_json(const char* json) {
    FurnitureDesign d;
    return json && designFromJson(json, d) ? new FurnitureDesign(std::move(d)) : nullptr;
}

BF_API BF_DesignHandle bf_design_load(const char* filepath) {
    FurnitureDesign d;
    return filepath && loadDesign(filepath, d) ? new FurnitureDesign(std::move(d)) : nullptr;
}

BF_API int bf_design_set_param(BF_DesignHandle design, const char* param, double value) {
    return design && param && asDesign(design)->setParam(param, value) ? 1 : 0;
}

BF_API int bf_design_set_finish(BF_DesignHandle design, const char* finish, const char* material_key) {
    BF_MaterialType m;
    if (!design || !finish || !material_key || !materialFromKey(material_key, m)) return 0;
    if (!asDesign(design)->slots.count(finish)) return 0;
    asDesign(design)->setSlotMaterial(finish, m);
    return 1;
}

BF_API int bf_design_get_size(BF_DesignHandle design, double* w, double* d, double* h) {
    if (!design) return 0;
    Vec3 s = asDesign(design)->bounds().size();
    if (w) *w = s.x;
    if (d) *d = s.z;
    if (h) *h = s.y;
    return 1;
}

BF_API int bf_design_save(BF_DesignHandle design, const char* filepath) {
    if (!design || !filepath) return 0;
    const FurnitureDesign& d = *asDesign(design);
    std::string p = filepath;
    if (p.ends_with(".glb")) return exportGlb(d, p);
    if (p.ends_with(".obj")) return exportObj(d, p);
    if (p.ends_with(".stl")) return exportStl(d, p);
    if (p.ends_with(".csv")) return exportCutListCsv(d, p);
    if (p.ends_with(".html")) return exportBuildSheet(d, p, false);
    if (p.ends_with(".json")) return saveDesign(d, p);
    return 0;
}

BF_API void bf_design_destroy(BF_DesignHandle design) { delete asDesign(design); }

BF_API int32_t bf_room_place_design(BF_RoomHandle room, BF_DesignHandle design, double x_cm, double y_cm, double z_cm,
                                    double rotation_deg, BF_InstallerDispatch installer, double required_clearance_cm) {
    if (!room || !design) return -1;
    return static_cast<RoomLayout*>(room)->placeDesign(*asDesign(design), x_cm, y_cm, z_cm, rotation_deg,
                                                       static_cast<InstallerDispatch>(installer), required_clearance_cm);
}

BF_API int bf_room_get_entity(BF_RoomHandle room, uint32_t index, BF_EntityInfo* out) {
    const ViewportEntity* e = room && out ? static_cast<RoomLayout*>(room)->entityAt(index) : nullptr;
    if (!e) return 0;
    *out = {};
    Dimensions d = e->spec.getDimensions();
    UtilityRequirements u = e->spec.getUtilities();
    out->id = e->id;
    copyText(out->sku, sizeof out->sku, e->spec.getSku());
    copyText(out->name, sizeof out->name, e->spec.getName());
    out->category = static_cast<BF_AssetCategory>(e->spec.getCategory());
    out->material = static_cast<BF_MaterialType>(e->spec.getPrimaryMaterial());
    out->installer = static_cast<BF_InstallerDispatch>(e->installer);
    out->x_cm = e->x_cm;
    out->y_cm = e->y_cm;
    out->z_cm = e->z_cm;
    out->rotation_deg = e->rotation_deg;
    out->width_cm = d.width_cm;
    out->depth_cm = d.depth_cm;
    out->height_cm = d.height_cm;
    out->clearance_cm = e->required_clearance_cm;
    out->requires_water = u.requiresWaterSupply;
    out->requires_drain = u.requiresDrainage;
    out->voltage = u.voltage;
    out->amperage = u.amperage;
    out->is_studio_design = e->design != nullptr;
    return 1;
}

BF_API int bf_room_get_dimensions(BF_RoomHandle room, double* width_cm, double* length_cm, double* ceiling_cm) {
    if (!room) return 0;
    const auto* r = static_cast<RoomLayout*>(room);
    if (width_cm) *width_cm = r->width();
    if (length_cm) *length_cm = r->depth();
    if (ceiling_cm) *ceiling_cm = r->ceiling();
    return 1;
}

BF_API int bf_room_audit_layout(BF_RoomHandle room, char* first_issue, uint32_t capacity) {
    if (!room) return 0;
    auto issues = static_cast<RoomLayout*>(room)->auditLayout();
    copyText(first_issue, capacity, issues.empty() ? "" : issues.front().message);
    return static_cast<int>(issues.size());
}

BF_API BF_SpecHandle bf_spec_create(
    const char* sku, const char* name, BF_AssetCategory category,
    double width_cm, double depth_cm, double height_cm,
    BF_MaterialType material,
    int requires_water, int requires_drain, int voltage, double amperage) {

    auto cat = static_cast<AssetCategory>(category);
    auto mat = static_cast<MaterialType>(material);
    UtilityRequirements utils{requires_water != 0, requires_drain != 0, voltage, amperage};

    return new FurnishingSpec(
        sku ? sku : "",
        name ? name : "",
        cat,
        {width_cm, depth_cm, height_cm},
        mat,
        utils
    );
}

BF_API void bf_spec_resize(BF_SpecHandle spec, double width_cm, double depth_cm, double height_cm) {
    if (!spec) return;
    static_cast<FurnishingSpec*>(spec)->resize(width_cm, depth_cm, height_cm);
}

BF_API double bf_spec_get_volume_m3(BF_SpecHandle spec) {
    if (!spec) return 0.0;
    return static_cast<FurnishingSpec*>(spec)->calculateVolumeCubicMeters();
}

BF_API void bf_spec_destroy(BF_SpecHandle spec) {
    delete static_cast<FurnishingSpec*>(spec);
}

BF_API BF_RoomHandle bf_room_create(const char* space_name, double width_cm, double length_cm, double ceiling_cm) {
    return new RoomLayout(space_name ? space_name : "Unnamed Space", width_cm, length_cm, ceiling_cm);
}

BF_API int32_t bf_room_place_entity(
    BF_RoomHandle room, BF_SpecHandle spec,
    double x_cm, double y_cm, double z_cm,
    double rotation_deg, BF_InstallerDispatch installer,
    double required_clearance_cm) {

    if (!room || !spec) return -1;
    return static_cast<RoomLayout*>(room)->placeInViewport(
        *static_cast<FurnishingSpec*>(spec),
        x_cm, y_cm, z_cm,
        rotation_deg,
        static_cast<InstallerDispatch>(installer),
        required_clearance_cm
    );
}

BF_API int bf_room_update_entity_transform(
    BF_RoomHandle room, int32_t entity_id,
    double x_cm, double y_cm, double z_cm,
    double rotation_deg) {

    if (!room) return 0;
    return static_cast<RoomLayout*>(room)->updateEntityTransform(entity_id, x_cm, y_cm, z_cm, rotation_deg) ? 1 : 0;
}

BF_API int bf_room_resize_entity(
    BF_RoomHandle room, int32_t entity_id,
    double width_cm, double depth_cm, double height_cm) {

    if (!room) return 0;
    return static_cast<RoomLayout*>(room)->resizeEntity(entity_id, width_cm, depth_cm, height_cm) ? 1 : 0;
}

BF_API int bf_room_remove_entity(BF_RoomHandle room, int32_t entity_id) {
    if (!room) return 0;
    return static_cast<RoomLayout*>(room)->removeEntity(entity_id) ? 1 : 0;
}

BF_API uint32_t bf_room_get_entity_count(BF_RoomHandle room) {
    if (!room) return 0;
    return static_cast<RoomLayout*>(room)->getEntityCount();
}

BF_API BF_SnapshotHandle bf_room_capture_snapshot(BF_RoomHandle room) {
    if (!room) return nullptr;
    return new RoomSnapshot(static_cast<RoomLayout*>(room)->captureSnapshot());
}

BF_API int bf_room_restore_snapshot(BF_RoomHandle room, BF_SnapshotHandle snapshot) {
    if (!room || !snapshot) return 0;
    return static_cast<RoomLayout*>(room)->restoreSnapshot(*static_cast<RoomSnapshot*>(snapshot)) ? 1 : 0;
}

BF_API void bf_room_free_snapshot(BF_SnapshotHandle snapshot) {
    delete static_cast<RoomSnapshot*>(snapshot);
}

BF_API int bf_room_validate_layout(BF_RoomHandle room) {
    if (!room) return 0;
    return static_cast<RoomLayout*>(room)->validateSpatialLayout() ? 1 : 0;
}

BF_API void bf_room_print_manifest(BF_RoomHandle room) {
    if (!room) return;
    static_cast<RoomLayout*>(room)->generateFactoryAndDispatchOrder();
}

BF_API int bf_room_export_json(BF_RoomHandle room, const char* filepath) {
    if (!room || !filepath) return 0;
    return static_cast<RoomLayout*>(room)->exportToJSON(filepath) ? 1 : 0;
}

BF_API int bf_room_export_obj(BF_RoomHandle room, const char* filepath) {
    if (!room || !filepath) return 0;
    return static_cast<RoomLayout*>(room)->exportToOBJ(filepath) ? 1 : 0;
}

BF_API int bf_room_export_glb(BF_RoomHandle room, const char* filepath) {
    if (!room || !filepath) return 0;
    return static_cast<RoomLayout*>(room)->exportToGLB(filepath) ? 1 : 0;
}

BF_API int bf_room_export_bdb(BF_RoomHandle room, const char* filepath, int include_gpu_mesh) {
    if (!room || !filepath) return 0;
    return static_cast<RoomLayout*>(room)->exportToBDB(filepath, include_gpu_mesh != 0) ? 1 : 0;
}

BF_API BF_RoomHandle bf_room_import_bdb(const char* filepath) {
    if (!filepath) return nullptr;
    auto* room = new RoomLayout("", 0.0, 0.0, 0.0);
    if (!RoomLayout::importFromBDB(filepath, *room)) {
        delete room;
        return nullptr;
    }
    return room;
}

BF_API int bf_room_build_mesh_buffers(BF_RoomHandle room) {
    if (!room) return 0;
    return static_cast<RoomLayout*>(room)->buildGpuMeshBuffers() ? 1 : 0;
}

BF_API int bf_room_get_mesh_buffers(BF_RoomHandle room, BF_MeshBufferView* out_view) {
    if (!room || !out_view) return 0;
    return static_cast<RoomLayout*>(room)->getGpuMeshView(out_view) ? 1 : 0;
}

BF_API void bf_room_free_mesh_buffers(BF_RoomHandle room) {
    if (!room) return;
    static_cast<RoomLayout*>(room)->clearGpuMeshBuffers();
}

BF_API void bf_room_destroy(BF_RoomHandle room) {
    delete static_cast<RoomLayout*>(room);
}

} // extern "C"
