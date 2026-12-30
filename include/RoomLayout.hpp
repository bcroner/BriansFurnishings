#pragma once
#include "FurnishingSpec.hpp"
#include "BriansFurnishingsCAPI.h"
#include <vector>
#include <string>
#include <cstdint>

namespace BriansFurnishings {

struct BoundingBox3D {
    double minX, maxX;
    double minY, maxY;
    double minZ, maxZ;
};

struct ViewportEntity {
    FurnishingSpec spec;
    double x_cm;
    double y_cm;
    double z_cm;
    double rotation_deg;
    double required_clearance_cm;
    InstallerDispatch installer;
};

class RoomLayout {
public:
    RoomLayout(std::string spaceName, double width_cm, double length_cm, double ceiling_cm);

    int32_t placeInViewport(const FurnishingSpec& spec, double x_cm, double y_cm, double z_cm,
                            double rotation_deg, InstallerDispatch installer,
                            double required_clearance_cm = 0.0);

    bool updateEntityTransform(int32_t entityId, double x_cm, double y_cm, double z_cm, double rotation_deg);
    bool resizeEntity(int32_t entityId, double width_cm, double depth_cm, double height_cm);

    bool validateSpatialLayout() const;
    void generateFactoryAndDispatchOrder() const;
    bool exportToJSON(const std::string& filepath) const;
    bool exportToOBJ(const std::string& filepath) const;
    bool exportToBDB(const std::string& filepath, bool includeGpuMesh = true) const;
    static bool importFromBDB(const std::string& filepath, RoomLayout& outRoom);

    bool buildGpuMeshBuffers();
    bool getGpuMeshView(BF_MeshBufferView* outView) const;
    void clearGpuMeshBuffers();

private:
    BoundingBox3D computeAABB(const ViewportEntity& entity, double padding_cm = 0.0) const;
    static bool boxesOverlap(const BoundingBox3D& a, const BoundingBox3D& b);
    static std::string getInstallerString(InstallerDispatch installer);

    std::string spaceName_;
    double width_cm_;
    double length_cm_;
    double ceiling_cm_;
    std::vector<ViewportEntity> entities_;

    std::vector<BF_GpuVertex> gpuVertices_;
    std::vector<uint32_t> gpuIndices_;
    std::vector<BF_SubMeshRange> gpuSubmeshes_;
};

} // namespace BriansFurnishings
