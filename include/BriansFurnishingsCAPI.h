#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#if defined(__APPLE__) || defined(__GNUC__)
  #define BF_API __attribute__((visibility("default")))
#else
  #define BF_API
#endif

typedef void* BF_RoomHandle;
typedef void* BF_SpecHandle;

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
    BF_MAT_CARBON_FIBER     = 6
} BF_MaterialType;

typedef enum {
    BF_INSTALL_BRIANS_TRADES = 0,
    BF_INSTALL_GRAB_A_BOT    = 1,
    BF_INSTALL_HYBRID        = 2
} BF_InstallerDispatch;

// Furnishing Spec Lifecycle
BF_API BF_SpecHandle bf_spec_create(
    const char* sku, const char* name, BF_AssetCategory category,
    double width_cm, double depth_cm, double height_cm,
    BF_MaterialType material,
    int requires_water, int requires_drain, int voltage, double amperage);

BF_API void bf_spec_resize(BF_SpecHandle spec, double width_cm, double depth_cm, double height_cm);
BF_API double bf_spec_get_volume_m3(BF_SpecHandle spec);
BF_API void bf_spec_destroy(BF_SpecHandle spec);

// Room Layout & Viewport Lifecycle
BF_API BF_RoomHandle bf_room_create(const char* space_name, double width_cm, double length_cm, double ceiling_cm);
BF_API void bf_room_place_entity(
    BF_RoomHandle room, BF_SpecHandle spec,
    double x_cm, double y_cm, double z_cm,
    double rotation_deg, BF_InstallerDispatch installer,
    double required_clearance_cm);

BF_API int bf_room_validate_layout(BF_RoomHandle room);
BF_API void bf_room_print_manifest(BF_RoomHandle room);
BF_API int bf_room_export_json(BF_RoomHandle room, const char* filepath);
BF_API int bf_room_export_obj(BF_RoomHandle room, const char* filepath);
BF_API void bf_room_destroy(BF_RoomHandle room);

#ifdef __cplusplus
}
#endif
