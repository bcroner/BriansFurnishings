#include "BriansFurnishingsCAPI.h"
#include "dlfcn.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"

typedef BF_RoomHandle (*PFN_bf_room_create)(const char*, double, double, double);
typedef BF_SpecHandle (*PFN_bf_spec_create)(const char*, const char*, BF_AssetCategory,
                                            double, double, double, BF_MaterialType,
                                            int, int, int, double);
typedef int32_t (*PFN_bf_room_place_entity)(BF_RoomHandle, BF_SpecHandle,
                                            double, double, double, double,
                                            BF_InstallerDispatch, double);
typedef int  (*PFN_bf_room_update_entity_transform)(BF_RoomHandle, int32_t, double, double, double, double);
typedef int  (*PFN_bf_room_resize_entity)(BF_RoomHandle, int32_t, double, double, double);
typedef int  (*PFN_bf_room_validate_layout)(BF_RoomHandle);
typedef int  (*PFN_bf_room_build_mesh_buffers)(BF_RoomHandle);
typedef int  (*PFN_bf_room_get_mesh_buffers)(BF_RoomHandle, BF_MeshBufferView*);
typedef void (*PFN_bf_room_free_mesh_buffers)(BF_RoomHandle);
typedef void (*PFN_bf_spec_destroy)(BF_SpecHandle);
typedef void (*PFN_bf_room_destroy)(BF_RoomHandle);

struct BriansFurnishingsAPI {
    void* dylib = nullptr;
    PFN_bf_room_create                  room_create = nullptr;
    PFN_bf_spec_create                  spec_create = nullptr;
    PFN_bf_room_place_entity            room_place_entity = nullptr;
    PFN_bf_room_update_entity_transform room_update_entity_transform = nullptr;
    PFN_bf_room_resize_entity           room_resize_entity = nullptr;
    PFN_bf_room_validate_layout         room_validate_layout = nullptr;
    PFN_bf_room_build_mesh_buffers      room_build_mesh_buffers = nullptr;
    PFN_bf_room_get_mesh_buffers        room_get_mesh_buffers = nullptr;
    PFN_bf_room_free_mesh_buffers       room_free_mesh_buffers = nullptr;
    PFN_bf_spec_destroy                 spec_destroy = nullptr;
    PFN_bf_room_destroy                 room_destroy = nullptr;

    bool load(const char* dylibPath) {
        dylib = dlopen(dylibPath, RTLD_NOW | RTLD_LOCAL);
        if (!dylib) {
            fprintf(stderr, "[BGE Editor] dlopen failed: %s\n", dlerror());
            return false;
        }
        room_create                  = (PFN_bf_room_create)dlsym(dylib, "bf_room_create");
        spec_create                  = (PFN_bf_spec_create)dlsym(dylib, "bf_spec_create");
        room_place_entity            = (PFN_bf_room_place_entity)dlsym(dylib, "bf_room_place_entity");
        room_update_entity_transform = (PFN_bf_room_update_entity_transform)dlsym(dylib, "bf_room_update_entity_transform");
        room_resize_entity           = (PFN_bf_room_resize_entity)dlsym(dylib, "bf_room_resize_entity");
        room_validate_layout         = (PFN_bf_room_validate_layout)dlsym(dylib, "bf_room_validate_layout");
        room_build_mesh_buffers      = (PFN_bf_room_build_mesh_buffers)dlsym(dylib, "bf_room_build_mesh_buffers");
        room_get_mesh_buffers        = (PFN_bf_room_get_mesh_buffers)dlsym(dylib, "bf_room_get_mesh_buffers");
        room_free_mesh_buffers       = (PFN_bf_room_free_mesh_buffers)dlsym(dylib, "bf_room_free_mesh_buffers");
        spec_destroy                 = (PFN_bf_spec_destroy)dlsym(dylib, "bf_spec_destroy");
        room_destroy                 = (PFN_bf_room_destroy)dlsym(dylib, "bf_room_destroy");

        return room_create && spec_create && room_place_entity &&
               room_update_entity_transform && room_resize_entity &&
               room_build_mesh_buffers && room_get_mesh_buffers;
    }

    void unload() {
        if (dylib) {
            dlclose(dylib);
            dylib = nullptr;
        }
    }
};

struct BGE_ViewportMesh {
    BF_GpuVertex* vbo = nullptr;
    uint32_t vertexCount = 0;
    uint32_t* ibo = nullptr;
    uint32_t indexCount = 0;
    BF_SubMeshRange* drawCalls = nullptr;
    uint32_t drawCallCount = 0;

    void uploadFromFurnishingsView(const BF_MeshBufferView& view) {
        freeBuffers();
        vertexCount = view.vertex_count;
        indexCount = view.index_count;
        drawCallCount = view.submesh_count;

        vbo = (BF_GpuVertex*)malloc(vertexCount * sizeof(BF_GpuVertex));
        memcpy(vbo, view.vertices, vertexCount * sizeof(BF_GpuVertex));

        ibo = (uint32_t*)malloc(indexCount * sizeof(uint32_t));
        memcpy(ibo, view.indices, indexCount * sizeof(uint32_t));

        drawCalls = (BF_SubMeshRange*)malloc(drawCallCount * sizeof(BF_SubMeshRange));
        memcpy(drawCalls, view.submeshes, drawCallCount * sizeof(BF_SubMeshRange));
    }

    void renderViewportPass(const char* tag) const {
        printf("[BGE Viewport | %s] Bound VBO (%zu bytes) & IBO (%zu bytes) | %u submeshes\n",
               tag, vertexCount * sizeof(BF_GpuVertex), indexCount * sizeof(uint32_t), drawCallCount);
    }

    void freeBuffers() {
        free(vbo); vbo = nullptr;
        free(ibo); ibo = nullptr;
        free(drawCalls); drawCalls = nullptr;
    }

    ~BGE_ViewportMesh() { freeBuffers(); }
};

int main() {
    BriansFurnishingsAPI bf;
#if defined(__APPLE__)
    const char* libPath = "./build/libBriansFurnishings.dylib";
#else
    const char* libPath = "./build/libBriansFurnishings.so";
#endif
    if (!bf.load(libPath)) {
        return 1;
    }

    BF_RoomHandle room = bf.room_create("BGE Editor Live Interior Scene", 650.0, 480.0, 305.0);
    BF_SpecHandle island = bf.spec_create(
        "BF-FRN-710", "Parametric Cantilevered Prep Island", BF_CAT_FURNITURE,
        280.0, 110.0, 91.5, BF_MAT_SOLID_WALNUT, 0, 0, 0, 0.0
    );
    BF_SpecHandle sink = bf.spec_create(
        "BF-PLM-404", "CNC-Milled Integrated Basin & Touchless Faucet", BF_CAT_PLUMBING,
        84.0, 56.0, 25.0, BF_MAT_BRUSHED_BRASS, 1, 1, 120, 2.0
    );

    int32_t islandId = bf.room_place_entity(room, island, 220.0, 0.0, 210.0, 0.0, BF_INSTALL_GRAB_A_BOT, 90.0);
    int32_t sinkId   = bf.room_place_entity(room, sink, 180.0, 88.0, 30.0, 0.0, BF_INSTALL_BRIANS_TRADES, 60.0);

    BGE_ViewportMesh editorMesh;
    if (bf.room_build_mesh_buffers(room)) {
        BF_MeshBufferView view{};
        if (bf.room_get_mesh_buffers(room, &view)) editorMesh.uploadFromFurnishingsView(view);
        bf.room_free_mesh_buffers(room);
    }
    editorMesh.renderViewportPass("Initial Placement");

    printf("[BGE Gizmo] Dragging & rotating Island (ID=%d) and widening Sink (ID=%d)...\n", islandId, sinkId);
    bf.room_update_entity_transform(room, islandId, 260.0, 0.0, 240.0, 90.0);
    bf.room_resize_entity(room, sinkId, 110.0, 60.0, 28.0);
    bf.room_validate_layout(room);

    if (bf.room_build_mesh_buffers(room)) {
        BF_MeshBufferView view{};
        if (bf.room_get_mesh_buffers(room, &view)) editorMesh.uploadFromFurnishingsView(view);
        bf.room_free_mesh_buffers(room);
    }
    editorMesh.renderViewportPass("Post-Gizmo Re-Stream");

    bf.spec_destroy(island);
    bf.spec_destroy(sink);
    bf.room_destroy(room);
    bf.unload();
    return 0;
}
