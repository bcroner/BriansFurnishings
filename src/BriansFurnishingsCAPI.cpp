#include "BriansFurnishingsCAPI.h"
#include "FurnishingSpec.hpp"
#include "RoomLayout.hpp"

using namespace BriansFurnishings;

extern "C" {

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
