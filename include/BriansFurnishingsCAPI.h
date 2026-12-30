#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32) || defined(__CYGWIN__)
  #ifdef BF_BUILDING_DLL
    #define BF_API __declspec(dllexport)
  #else
    #define BF_API __declspec(dllimport)
  #endif
#elif defined(__APPLE__) || defined(__GNUC__)
  #define BF_API __attribute__((visibility("default")))
#else
  #define BF_API
#endif

typedef void* BF_RoomHandle;
typedef void* BF_SpecHandle;
typedef void* BF_SnapshotHandle;

typedef enum {
    BF_CAT_FURNITURE = 0,
    BF_CAT_PLUMBING  = 1,
    BF_CAT_APPLIANCE = 2,
    BF_CAT_CABINETRY = 3
} BF_AssetCategory;

typedef enum {
    BF_MAT_SOLID_WALNUT     = 0,
    BF_MAT_BRUSHED_ALUMINUM = 1,
    BF_MAT_VITREOUS_CHINA   = 2,
    BF_MAT_BRUSHED_BRASS    = 3,
    BF_MAT_STAINLESS_STEEL  = 4,
    BF_MAT_TEMPERED_GLASS   = 5,
    BF_MAT_CARBON_FIBER     = 6,
    BF_MAT_FLOOR            = 7,
    BF_MAT_WALL             = 8,
    BF_MAT_CHROME_HARDWARE  = 9
} BF_MaterialType;

typedef enum {
    BF_INSTALL_BRIANS_TRADES = 0,
    BF_INSTALL_GRAB_A_BOT    = 1,
    BF_INSTALL_HYBRID        = 2
} BF_InstallerDispatch;

typedef struct {
    float px, py, pz;
    float nx, ny, nz;
    float u, v;
} BF_GpuVertex;

typedef struct {
    char name[96];
    BF_MaterialType material;
    uint32_t index_offset;
    uint32_t index_count;
} BF_SubMeshRange;

typedef struct {
    const BF_GpuVertex* vertices;
    uint32_t vertex_count;
    const uint32_t* indices;
    uint32_t index_count;
    const BF_SubMeshRange* submeshes;
    uint32_t submesh_count;
} BF_MeshBufferView;

// Furnishing Spec Lifecycle
BF_API BF_SpecHandle bf_spec_create(
    const char* sku, const char* name, BF_AssetCategory category,
    double width_cm, double depth_cm, double height_cm,
    BF_MaterialType material,
    int requires_water, int requires_drain, int voltage, double amperage);

BF_API void bf_spec_resize(BF_SpecHandle spec, double width_cm, double depth_cm, double height_cm);
BF_API double bf_spec_get_volume_m3(BF_SpecHandle spec);
BF_API void bf_spec_destroy(BF_SpecHandle spec);

// Room Layout & Live Viewport Gizmo Editing
BF_API BF_RoomHandle bf_room_create(const char* space_name, double width_cm, double length_cm, double ceiling_cm);
BF_API int32_t bf_room_place_entity(
    BF_RoomHandle room, BF_SpecHandle spec,
    double x_cm, double y_cm, double z_cm,
    double rotation_deg, BF_InstallerDispatch installer,
    double required_clearance_cm);

BF_API int bf_room_update_entity_transform(
    BF_RoomHandle room, int32_t entity_id,
    double x_cm, double y_cm, double z_cm,
    double rotation_deg);

BF_API int bf_room_resize_entity(
    BF_RoomHandle room, int32_t entity_id,
    double width_cm, double depth_cm, double height_cm);

BF_API int bf_room_remove_entity(BF_RoomHandle room, int32_t entity_id);
BF_API uint32_t bf_room_get_entity_count(BF_RoomHandle room);

// Undo / Redo State Snapshots
BF_API BF_SnapshotHandle bf_room_capture_snapshot(BF_RoomHandle room);
BF_API int bf_room_restore_snapshot(BF_RoomHandle room, BF_SnapshotHandle snapshot);
BF_API void bf_room_free_snapshot(BF_SnapshotHandle snapshot);

BF_API int bf_room_validate_layout(BF_RoomHandle room);
BF_API void bf_room_print_manifest(BF_RoomHandle room);
BF_API int bf_room_export_json(BF_RoomHandle room, const char* filepath);
BF_API int bf_room_export_obj(BF_RoomHandle room, const char* filepath);
BF_API int bf_room_export_bdb(BF_RoomHandle room, const char* filepath, int include_gpu_mesh);
BF_API BF_RoomHandle bf_room_import_bdb(const char* filepath);

// In-Memory GPU Mesh Buffer Streaming (Zero Disk I/O)
BF_API int bf_room_build_mesh_buffers(BF_RoomHandle room);
BF_API int bf_room_get_mesh_buffers(BF_RoomHandle room, BF_MeshBufferView* out_view);
BF_API void bf_room_free_mesh_buffers(BF_RoomHandle room);

BF_API void bf_room_destroy(BF_RoomHandle room);

#ifdef __cplusplus
}
#endif
