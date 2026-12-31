#pragma once
#include "BriansFurnishingsCAPI.h"
#include <map>
#include <string>
#include <vector>

namespace BriansFurnishings {

// Units are centimetres and degrees. X is right, Y is up, Z is towards the
// viewer (the front of the piece). The floor is Y = 0.
struct Vec3 {
    double x = 0, y = 0, z = 0;
    double& operator[](int i) { return i == 0 ? x : i == 1 ? y : z; }
    double operator[](int i) const { return i == 0 ? x : i == 1 ? y : z; }
};
inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline double dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
double length(Vec3 v);

// Rotation as three axes: column i is where the part's own axis i points.
struct Basis { Vec3 axis[3]; };
Basis basisFromEuler(Vec3 degrees);       // Rz * Ry * Rx, the glTF / ImGuizmo convention
Vec3 eulerFromBasis(const Basis& basis);
Vec3 rotate(const Basis& basis, Vec3 local);

enum class PartShape { Block, Round, Cushion };
enum class PartRole { General, Leg, Top, Seat, Shelf, Front, Handle, Soft };

struct Part {
    int id = 0;
    std::string key;                       // set by the template; empty for a part the user added
    std::string name;
    std::string slot;                      // finish group, such as "Top" or "Legs"
    PartShape shape = PartShape::Block;
    PartRole role = PartRole::General;
    Vec3 size{40, 4, 40};                  // width, height, depth along the part's own axes
    Vec3 position{0, 20, 0};               // centre
    Vec3 rotation{};
    double edge = 0.3;                     // roundover on the edges
    double corner = 0;                     // corner radius seen from above
    double taper = 1;                      // width at the bottom relative to the top
    BF_MaterialType material = BF_MAT_WHITE_OAK;
    bool hidden = false;
};

enum class ParamKind { Length, Angle, Count, Choice, Toggle };

struct ParamInfo {
    std::string id, label, group;
    ParamKind kind = ParamKind::Length;
    double min = 0, max = 100, initial = 0;
    std::vector<std::string> choices;
};

struct SlotInfo { std::string name; BF_MaterialType initial; };

struct TemplateInfo {
    std::string id, name, category, blurb;
    std::vector<ParamInfo> params;
    std::vector<SlotInfo> slots;
};

const std::vector<TemplateInfo>& furnitureTemplates();
const TemplateInfo* findTemplate(const std::string& id);

struct Bounds {
    Vec3 min{}, max{};
    Vec3 size() const { return max - min; }
    Vec3 center() const { return (min + max) * 0.5; }
};

class FurnitureDesign {
public:
    std::string name = "Untitled";
    std::string templateId;                // empty for a design started from nothing
    std::map<std::string, double> params;
    std::map<std::string, BF_MaterialType> slots;
    std::vector<Part> parts;
    int nextId = 1;

    static FurnitureDesign fromTemplate(const std::string& templateId);

    // Rebuilds the piece for the new value. Anything the user changed by hand
    // (moved, resized, recoloured, removed or added) is carried over.
    bool setParam(const std::string& id, double value);
    double param(const std::string& id) const;
    void setSlotMaterial(const std::string& slot, BF_MaterialType material);

    Part* find(int id);
    const Part* find(int id) const;
    int addPart(PartShape shape, BF_MaterialType material);
    int addPart(Part part);
    int duplicatePart(int id);
    int mirrorPart(int id);                // a copy reflected left to right
    bool removePart(int id);
    void dropToFloor();                    // moves the whole piece so it stands on Y = 0
    void centerOnOrigin();

    Bounds bounds() const;
    Bounds partBounds(const Part& part) const;
    double weightKg() const;
};

// Undo and redo by whole-design snapshots. Consecutive edits that share a
// merge key (one slider drag, one gizmo drag) become a single step.
class DesignHistory {
public:
    void record(const FurnitureDesign& before, const std::string& mergeKey = "");
    void endMerge() { mergeKey_.clear(); }
    bool undo(FurnitureDesign& current);
    bool redo(FurnitureDesign& current);
    bool canUndo() const { return !undo_.empty(); }
    bool canRedo() const { return !redo_.empty(); }
    void clear();

private:
    std::vector<FurnitureDesign> undo_, redo_;
    std::string mergeKey_;
};

enum class CheckLevel { Good, Tip, Problem };
struct DesignCheck {
    CheckLevel level;
    std::string title, detail;
    int partId = 0;                        // the part to look at, or 0
};
std::vector<DesignCheck> checkDesign(const FurnitureDesign& design);

// The words two names end with: "Front left leg" and "Back right leg" share "Leg".
std::string sharedName(const std::string& a, const std::string& b);

struct CutListRow {
    std::string name, material;
    int quantity = 0;
    double lengthCm = 0, widthCm = 0, thicknessCm = 0, weightKg = 0; // weight of all of them
};
std::vector<CutListRow> cutList(const FurnitureDesign& design);

// World-space triangles in metres, one submesh per part, UVs in metres.
struct DesignMesh {
    std::vector<BF_GpuVertex> vertices;
    std::vector<uint32_t> indices;
    struct Range { int partId; BF_MaterialType material; uint32_t indexOffset, indexCount; };
    std::vector<Range> ranges;
};
void appendPartMesh(const Part& part, DesignMesh& mesh);
DesignMesh buildDesignMesh(const FurnitureDesign& design);
double partVolumeCm3(const Part& part);

// Files. Every function returns false on failure and leaves the design alone.
std::string designToJson(const FurnitureDesign& design);
bool designFromJson(const std::string& json, FurnitureDesign& out, std::string* error = nullptr);
bool saveDesign(const FurnitureDesign& design, const std::string& path);
bool loadDesign(const std::string& path, FurnitureDesign& out, std::string* error = nullptr);
bool exportGlb(const FurnitureDesign& design, const std::string& path);
bool exportGlb(const DesignMesh& mesh, const std::string& name, const std::string& path);
bool exportObj(const FurnitureDesign& design, const std::string& path);   // plus an .mtl beside it
bool exportStl(const FurnitureDesign& design, const std::string& path);   // millimetres
bool exportCutListCsv(const FurnitureDesign& design, const std::string& path);
bool exportBuildSheet(const FurnitureDesign& design, const std::string& path, bool inches); // printable HTML

std::string formatLength(double cm, bool inches);
std::string jsonEscape(const std::string& text);

} // namespace BriansFurnishings
