#pragma once
#include "FurnishingSpec.hpp"
#include "BriansFurnishingsCAPI.h"
#include "FurnitureDesign.hpp"
#include <memory>
#include <vector>
#include <string>
#include <cstdint>

namespace BriansFurnishings {

struct ViewportEntity {
    int32_t id;
    FurnishingSpec spec;
    double x_cm;
    double y_cm;
    double z_cm;
    double rotation_deg;
    double required_clearance_cm;
    InstallerDispatch installer;
    std::shared_ptr<const FurnitureDesign> design; // set for a piece made in the Furniture Studio
};

struct LayoutIssue {
    int32_t entityId, otherId;
    bool clearanceOnly;                            // too close, rather than colliding
    std::string message;
};

struct RoomSnapshot {
    std::string spaceName;
    double width_cm;
    double length_cm;
    double ceiling_cm;
    int32_t nextEntityId;
    std::vector<ViewportEntity> entities;
};

class RoomLayout {
public:
    RoomLayout(std::string spaceName, double width_cm, double length_cm, double ceiling_cm);

    int32_t placeInViewport(const FurnishingSpec& spec, double x_cm, double y_cm, double z_cm,
                            double rotation_deg, InstallerDispatch installer,
                            double required_clearance_cm = 0.0);

    // Places a Studio design. (x, z) is the back left corner of its footprint before rotation.
    int32_t placeDesign(const FurnitureDesign& design, double x_cm, double y_cm, double z_cm,
                        double rotation_deg, InstallerDispatch installer, double required_clearance_cm = 0.0);
    const ViewportEntity* entityAt(size_t index) const { return index < entities_.size() ? &entities_[index] : nullptr; }
    double width() const { return width_cm_; }
    double depth() const { return length_cm_; }
    double ceiling() const { return ceiling_cm_; }
    const std::string& name() const { return spaceName_; }

    bool updateEntityTransform(int32_t entityId, double x_cm, double y_cm, double z_cm, double rotation_deg);
    bool resizeEntity(int32_t entityId, double width_cm, double depth_cm, double height_cm);
    bool removeEntity(int32_t entityId);
    uint32_t getEntityCount() const { return static_cast<uint32_t>(entities_.size()); }

    RoomSnapshot captureSnapshot() const;
    bool restoreSnapshot(const RoomSnapshot& snap);

    std::vector<LayoutIssue> auditLayout() const;
    bool validateSpatialLayout() const;            // the same audit, printed
    void generateFactoryAndDispatchOrder() const;
    bool exportToJSON(const std::string& filepath) const;
    bool exportToOBJ(const std::string& filepath) const;
    bool exportToGLB(const std::string& filepath) const;
    bool exportToBDB(const std::string& filepath, bool includeGpuMesh = true) const;
    static bool importFromBDB(const std::string& filepath, RoomLayout& outRoom);

    bool buildGpuMeshBuffers();
    bool getGpuMeshView(BF_MeshBufferView* outView) const;
    void clearGpuMeshBuffers();

private:
    static std::string getInstallerString(InstallerDispatch installer);

    std::string spaceName_;
    double width_cm_;
    double length_cm_;
    double ceiling_cm_;
    int32_t nextEntityId_ = 1;
    std::vector<ViewportEntity> entities_;

    std::vector<BF_GpuVertex> gpuVertices_;
    std::vector<uint32_t> gpuIndices_;
    std::vector<BF_SubMeshRange> gpuSubmeshes_;
};

} // namespace BriansFurnishings
