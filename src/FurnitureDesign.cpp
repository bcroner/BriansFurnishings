#include "FurnitureDesign.hpp"
#include "DesignTemplates.hpp"
#include "Materials.hpp"
#include <algorithm>
#include <cmath>

namespace BriansFurnishings {

namespace {
constexpr double kDeg = 3.14159265358979323846 / 180;

const Part* byKey(const std::vector<Part>& parts, const std::string& key) {
    if (key.empty()) return nullptr;
    for (const Part& p : parts)
        if (p.key == key) return &p;
    return nullptr;
}
} // namespace

double length(Vec3 v) { return std::sqrt(dot(v, v)); }

Basis basisFromEuler(Vec3 r) {
    double cx = std::cos(r.x * kDeg), sx = std::sin(r.x * kDeg);
    double cy = std::cos(r.y * kDeg), sy = std::sin(r.y * kDeg);
    double cz = std::cos(r.z * kDeg), sz = std::sin(r.z * kDeg);
    return {{{cz * cy, sz * cy, -sy},
             {cz * sy * sx - sz * cx, sz * sy * sx + cz * cx, cy * sx},
             {cz * sy * cx + sz * sx, sz * sy * cx - cz * sx, cy * cx}}};
}

Vec3 eulerFromBasis(const Basis& b) {
    double s = std::clamp(-b.axis[0].z, -1.0, 1.0);
    Vec3 out;
    out.y = std::asin(s) / kDeg;
    if (std::abs(s) < .99999) {
        out.x = std::atan2(b.axis[1].z, b.axis[2].z) / kDeg;
        out.z = std::atan2(b.axis[0].y, b.axis[0].x) / kDeg;
    } else {
        out.x = 0;
        out.z = std::atan2(-b.axis[1].x, b.axis[1].y) / kDeg;
    }
    for (int i = 0; i < 3; ++i)
        if (std::abs(out[i]) < 1e-9) out[i] = 0;
    return out;
}

Vec3 rotate(const Basis& b, Vec3 v) { return b.axis[0] * v.x + b.axis[1] * v.y + b.axis[2] * v.z; }

FurnitureDesign FurnitureDesign::fromTemplate(const std::string& id) {
    FurnitureDesign d;
    const TemplateInfo* t = findTemplate(id);
    if (!t) return d;
    d.templateId = id;
    d.name = t->name;
    for (const auto& p : t->params) d.params[p.id] = p.initial;
    for (const auto& s : t->slots) d.slots[s.name] = s.initial;
    d.parts = buildTemplateParts(d);
    for (Part& p : d.parts) p.id = d.nextId++;
    return d;
}

double FurnitureDesign::param(const std::string& id) const {
    auto it = params.find(id);
    if (it != params.end()) return it->second;
    if (const TemplateInfo* t = findTemplate(templateId))
        for (const auto& p : t->params)
            if (p.id == id) return p.initial;
    return 0;
}

bool FurnitureDesign::setParam(const std::string& id, double value) {
    const TemplateInfo* t = findTemplate(templateId);
    if (!t || !std::isfinite(value)) return false;
    auto info = std::find_if(t->params.begin(), t->params.end(), [&](const ParamInfo& p) { return p.id == id; });
    if (info == t->params.end()) return false;
    value = std::clamp(value, info->min, info->max);
    if (info->kind != ParamKind::Length && info->kind != ParamKind::Angle) value = std::round(value);
    if (param(id) == value) return true;

    std::vector<Part> before = buildTemplateParts(*this);
    params[id] = value;
    std::vector<Part> after = buildTemplateParts(*this);

    std::vector<Part> rebuilt;
    for (Part& fresh : after) {
        const Part* was = byKey(before, fresh.key);
        const Part* now = byKey(parts, fresh.key);
        if (was && !now) continue;         // the user removed this one
        if (!was || !now) {
            fresh.id = nextId++;
            rebuilt.push_back(fresh);
            continue;
        }
        Part p = *now;                     // keep the difference between "as generated" and "as edited"
        for (int i = 0; i < 3; ++i) {
            p.position[i] = fresh.position[i] + (now->position[i] - was->position[i]);
            p.rotation[i] = fresh.rotation[i] + (now->rotation[i] - was->rotation[i]);
            p.size[i] = std::max(.2, fresh.size[i] + (now->size[i] - was->size[i]));
        }
        if (now->shape == was->shape) p.shape = fresh.shape;
        if (now->edge == was->edge) p.edge = fresh.edge;
        if (now->corner == was->corner) p.corner = fresh.corner;
        if (now->taper == was->taper) p.taper = fresh.taper;
        if (now->name == was->name) p.name = fresh.name;
        rebuilt.push_back(p);
    }
    for (const Part& p : parts)
        if (p.key.empty()) rebuilt.push_back(p);
    parts = std::move(rebuilt);
    return true;
}

void FurnitureDesign::setSlotMaterial(const std::string& slot, BF_MaterialType material) {
    slots[slot] = material;
    for (Part& p : parts)
        if (p.slot == slot) p.material = material;
}

Part* FurnitureDesign::find(int id) {
    for (Part& p : parts)
        if (p.id == id) return &p;
    return nullptr;
}
const Part* FurnitureDesign::find(int id) const { return const_cast<FurnitureDesign*>(this)->find(id); }

int FurnitureDesign::addPart(Part part) {
    part.id = nextId++;
    part.key.clear();
    parts.push_back(std::move(part));
    return parts.back().id;
}

int FurnitureDesign::addPart(PartShape shape, BF_MaterialType material) {
    Part p;
    p.shape = shape;
    p.material = material;
    switch (shape) {
        case PartShape::Block: p.name = "Board"; p.size = {60, 3, 30}; break;
        case PartShape::Round: p.name = "Round"; p.size = {5, 45, 5}; break;
        case PartShape::Cushion: p.name = "Cushion"; p.size = {50, 14, 50}; p.corner = 6; p.role = PartRole::Soft; break;
    }
    // Set it down on top of the piece, so it is visible and touching something.
    Bounds b = bounds();
    p.position = {parts.empty() ? 0 : b.center().x, (parts.empty() ? 0 : b.max.y) + p.size.y * .5, parts.empty() ? 0 : b.center().z};
    return addPart(p);
}

int FurnitureDesign::duplicatePart(int id) {
    const Part* source = find(id);
    if (!source) return 0;
    Part copy = *source;
    Bounds b = partBounds(copy);
    copy.position.x += b.size().x + 2;
    return addPart(copy);
}

int FurnitureDesign::mirrorPart(int id) {
    const Part* source = find(id);
    if (!source) return 0;
    Part copy = *source;
    Bounds all = bounds();
    double middle = templateId.empty() ? all.center().x : 0;
    copy.position.x = 2 * middle - copy.position.x;
    if (std::abs(copy.position.x - source->position.x) < .5) return 0; // its own mirror image
    copy.rotation.y = -copy.rotation.y;
    copy.rotation.z = -copy.rotation.z;
    return addPart(copy);
}

bool FurnitureDesign::removePart(int id) {
    return std::erase_if(parts, [&](const Part& p) { return p.id == id; }) > 0;
}

Bounds FurnitureDesign::partBounds(const Part& part) const {
    const bool tilted = part.rotation.x != 0 || part.rotation.y != 0 || part.rotation.z != 0;
    if (tilted && part.shape != PartShape::Round && (part.shape == PartShape::Cushion || part.edge > .5 || part.corner > .5)) {
        // Soft corners pull a tilted part well inside its box, so measure the surface itself.
        DesignMesh mesh;
        appendPartMesh(part, mesh);
        Bounds out{{1e9, 1e9, 1e9}, {-1e9, -1e9, -1e9}};
        for (const auto& v : mesh.vertices) {
            const Vec3 p{v.px * 100.0, v.py * 100.0, v.pz * 100.0};
            for (int i = 0; i < 3; ++i) { out.min[i] = std::min(out.min[i], p[i]); out.max[i] = std::max(out.max[i], p[i]); }
        }
        return out;
    }
    // The box around both end faces; a tapered part has a smaller one at the bottom.
    // Round ends reach less far than their corners when tilted.
    Basis basis = basisFromEuler(part.rotation);
    Bounds out{part.position, part.position};
    for (int end = -1; end <= 1; end += 2) {
        double scale = end < 0 ? part.taper : 1;
        for (int i = 0; i < 3; ++i) {
            double x = basis.axis[0][i] * part.size.x * .5 * scale, z = basis.axis[2][i] * part.size.z * .5 * scale;
            double middle = part.position[i] + basis.axis[1][i] * part.size.y * .5 * end;
            double reach = part.shape == PartShape::Round ? std::hypot(x, z) : std::abs(x) + std::abs(z);
            out.min[i] = std::min(out.min[i], middle - reach);
            out.max[i] = std::max(out.max[i], middle + reach);
        }
    }
    return out;
}

Bounds FurnitureDesign::bounds() const {
    Bounds out;
    bool first = true;
    for (const Part& p : parts) {
        if (p.hidden) continue;
        Bounds b = partBounds(p);
        for (int i = 0; i < 3; ++i) {
            out.min[i] = first ? b.min[i] : std::min(out.min[i], b.min[i]);
            out.max[i] = first ? b.max[i] : std::max(out.max[i], b.max[i]);
        }
        first = false;
    }
    return out;
}

void FurnitureDesign::dropToFloor() {
    double lowest = bounds().min.y;
    for (Part& p : parts) p.position.y -= lowest;
}

void FurnitureDesign::centerOnOrigin() {
    Vec3 c = bounds().center();
    for (Part& p : parts) {
        p.position.x -= c.x;
        p.position.z -= c.z;
    }
}

double FurnitureDesign::weightKg() const {
    double kg = 0;
    for (const Part& p : parts)
        if (!p.hidden) kg += partVolumeCm3(p) * 1e-6 * materialInfo(p.material).densityKgM3;
    return kg;
}

void DesignHistory::record(const FurnitureDesign& before, const std::string& mergeKey) {
    if (!mergeKey.empty() && mergeKey == mergeKey_) return;
    mergeKey_ = mergeKey;
    undo_.push_back(before);
    if (undo_.size() > 200) undo_.erase(undo_.begin());
    redo_.clear();
}
bool DesignHistory::undo(FurnitureDesign& current) {
    if (undo_.empty()) return false;
    redo_.push_back(std::move(current));
    current = std::move(undo_.back());
    undo_.pop_back();
    mergeKey_.clear();
    return true;
}
bool DesignHistory::redo(FurnitureDesign& current) {
    if (redo_.empty()) return false;
    undo_.push_back(std::move(current));
    current = std::move(redo_.back());
    redo_.pop_back();
    mergeKey_.clear();
    return true;
}
void DesignHistory::clear() {
    undo_.clear();
    redo_.clear();
    mergeKey_.clear();
}

} // namespace BriansFurnishings
