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
typedef void* BF_DesignHandle;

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
    BF_MAT_CHROME_HARDWARE  = 9,
    BF_MAT_WHITE_OAK        = 10,
    BF_MAT_CHERRY           = 11,
    BF_MAT_MAPLE            = 12,
    BF_MAT_EBONIZED_ASH     = 13,
    BF_MAT_TEAK             = 14,
    BF_MAT_BIRCH_PLYWOOD    = 15,
    BF_MAT_PAINT_WHITE      = 16,
    BF_MAT_PAINT_SAGE       = 17,
    BF_MAT_PAINT_NAVY       = 18,
    BF_MAT_PAINT_CLAY       = 19,
    BF_MAT_BLACK_STEEL      = 20,
    BF_MAT_CARRARA          = 21,
    BF_MAT_NERO_MARBLE      = 22,
    BF_MAT_TRAVERTINE       = 23,
    BF_MAT_LINEN_OAT        = 24,
    BF_MAT_BOUCLE_IVORY     = 25,
    BF_MAT_WOOL_CHARCOAL    = 26,
    BF_MAT_VELVET_FOREST    = 27,
    BF_MAT_VELVET_RUST      = 28,
    BF_MAT_LEATHER_COGNAC   = 29,
    BF_MAT_LEATHER_BLACK    = 30,
    BF_MAT_SMOKED_GLASS     = 31,
    BF_MAT_COUNT            = 32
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

typedef struct {
    const char* key;              // stable id, such as "white-oak"
    const char* name;
    const char* family;
    float color[3];               // sRGB, 0..1
    float roughness, metallic, opacity;
    float tile_cm;                // real-world size of one texture repeat
} BF_MaterialInfo;

typedef struct {
    int32_t id;
    char sku[32];
    char name[96];
    BF_AssetCategory category;
    BF_MaterialType material;
    BF_InstallerDispatch installer;
    double x_cm, y_cm, z_cm, rotation_deg;
    double width_cm, depth_cm, height_cm;
    double clearance_cm;
    int requires_water, requires_drain, voltage;
    double amperage;
    int is_studio_design;
} BF_EntityInfo;

// Materials
BF_API int bf_material_get_info(BF_MaterialType material, BF_MaterialInfo* out_info);
// Fills size * size * 4 bytes with a seamless texture: sRGB colour, surface height in alpha.
BF_API int bf_material_render_texture(BF_MaterialType material, int size, uint8_t* out_rgba);

// Furniture designs: the pieces the Furniture Studio makes
BF_API int bf_design_template_count(void);
BF_API const char* bf_design_template_id(int index);
BF_API BF_DesignHandle bf_design_create(const char* template_id);
BF_API BF_DesignHandle bf_design_from_json(const char* json);
BF_API BF_DesignHandle bf_design_load(const char* filepath);
BF_API int bf_design_set_param(BF_DesignHandle design, const char* param, double value);
BF_API int bf_design_set_finish(BF_DesignHandle design, const char* finish, const char* material_key);
BF_API int bf_design_get_size(BF_DesignHandle design, double* width_cm, double* depth_cm, double* height_cm);
// Saves by extension: .bfd.json, .glb, .obj, .stl, .csv (cut list) or .html (build sheet).
BF_API int bf_design_save(BF_DesignHandle design, const char* filepath);
BF_API void bf_design_destroy(BF_DesignHandle design);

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

// (x, z) is the back left corner of the piece at the nearest right angle.
BF_API int32_t bf_room_place_design(
    BF_RoomHandle room, BF_DesignHandle design,
    double x_cm, double y_cm, double z_cm,
    double rotation_deg, BF_InstallerDispatch installer,
    double required_clearance_cm);

BF_API int bf_room_get_entity(BF_RoomHandle room, uint32_t index, BF_EntityInfo* out_info);
BF_API int bf_room_get_dimensions(BF_RoomHandle room, double* width_cm, double* length_cm, double* ceiling_cm);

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

// The layout audit without printing: how many issues, and optionally the first one as text.
BF_API int bf_room_audit_layout(BF_RoomHandle room, char* first_issue, uint32_t capacity);
BF_API int bf_room_validate_layout(BF_RoomHandle room);
BF_API void bf_room_print_manifest(BF_RoomHandle room);
BF_API int bf_room_export_json(BF_RoomHandle room, const char* filepath);
BF_API int bf_room_export_obj(BF_RoomHandle room, const char* filepath);
// The whole room as one textured model, for games.
BF_API int bf_room_export_glb(BF_RoomHandle room, const char* filepath);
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
