#include "BriansFurnishingsCAPI.h"
#include "stdio.h"

int main() {
    BF_RoomHandle residence = bf_room_create(
        "Custom Smart Residence - Kitchen & Bath Wing", 650.0, 480.0, 305.0
    );

    BF_SpecHandle fridge = bf_spec_create(
        "BF-APP-901", "Bespoke Dual-Zone Smart Refrigerator", BF_CAT_APPLIANCE,
        91.4, 61.0, 213.4, BF_MAT_STAINLESS_STEEL,
        1, 0, 120, 15.0
    );

    BF_SpecHandle sink = bf_spec_create(
        "BF-PLM-404", "CNC-Milled Integrated Basin & Touchless Faucet", BF_CAT_PLUMBING,
        84.0, 56.0, 25.0, BF_MAT_BRUSHED_BRASS,
        1, 1, 120, 2.0
    );

    BF_SpecHandle toilet = bf_spec_create(
        "BF-PLM-102", "Wall-Hung Smart Bidet Toilet", BF_CAT_PLUMBING,
        38.0, 56.0, 40.0, BF_MAT_VITREOUS_CHINA,
        1, 1, 120, 10.0
    );

    BF_SpecHandle island = bf_spec_create(
        "BF-FRN-710", "Parametric Cantilevered Prep Island", BF_CAT_FURNITURE,
        280.0, 110.0, 91.5, BF_MAT_SOLID_WALNUT,
        0, 0, 0, 0.0
    );

    bf_room_place_entity(residence, fridge, 50.0, 0.0, 30.0, 0.0, BF_INSTALL_HYBRID, 80.0);
    bf_room_place_entity(residence, sink, 180.0, 88.0, 30.0, 0.0, BF_INSTALL_BRIANS_TRADES, 60.0);
    int32_t toiletId = bf_room_place_entity(residence, toilet, 580.0, 15.0, 410.0, 270.0, BF_INSTALL_BRIANS_TRADES, 60.0);
    bf_room_place_entity(residence, island, 220.0, 0.0, 210.0, 0.0, BF_INSTALL_GRAB_A_BOT, 90.0);

    // Test entity removal & undo/redo state snapshot restoration
    BF_SnapshotHandle snapBeforeDelete = bf_room_capture_snapshot(residence);
    bf_room_remove_entity(residence, toiletId);
    printf("[UNDO TEST] Entities after delete: %u\n", bf_room_get_entity_count(residence));
    bf_room_restore_snapshot(residence, snapBeforeDelete);
    printf("[UNDO TEST] Entities after snapshot restore: %u\n", bf_room_get_entity_count(residence));
    bf_room_free_snapshot(snapBeforeDelete);

    bf_room_validate_layout(residence);
    bf_room_print_manifest(residence);

    if (bf_room_export_bdb(residence, "assets/residence_layout.bdb", 1)) {
        printf("[EXPORTED] BriansDB IGDC Binary Asset (.bdb) -> assets/residence_layout.bdb\n");
        BF_RoomHandle reloaded = bf_room_import_bdb("assets/residence_layout.bdb");
        if (reloaded) {
            BF_MeshBufferView importedView{};
            if (bf_room_get_mesh_buffers(reloaded, &importedView)) {
                printf("[IMPORTED] Reloaded .bdb into live room: %u vertices, %u sub-meshes intact.\n",
                       importedView.vertex_count, importedView.submesh_count);
            }
            bf_room_destroy(reloaded);
        }
    }

    if (bf_room_build_mesh_buffers(residence)) {
        BF_MeshBufferView view{};
        if (bf_room_get_mesh_buffers(residence, &view)) {
            printf("[GPU STREAM] Ready for Metal/OpenGL Upload: %u vertices (%zu bytes), %u indices (%u triangles), %u sub-meshes.\n",
                   view.vertex_count, view.vertex_count * sizeof(BF_GpuVertex),
                   view.index_count, view.index_count / 3, view.submesh_count);
        }
        bf_room_free_mesh_buffers(residence);
    }

    bf_spec_destroy(fridge);
    bf_spec_destroy(sink);
    bf_spec_destroy(toilet);
    bf_spec_destroy(island);
    bf_room_destroy(residence);

    return 0;
}
