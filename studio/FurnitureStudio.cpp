#include "FurnitureStudio.hpp"
#include "Materials.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <set>

#ifdef __APPLE__
#define COMMAND "Cmd"
#else
#define COMMAND "Ctrl"
#endif

namespace BriansFurnishings::Studio {
namespace fs = std::filesystem;

namespace {

constexpr ImU32 kAxisColor[3] = {IM_COL32(209, 64, 56, 255), IM_COL32(30, 145, 82, 255), IM_COL32(41, 92, 230, 255)};
const glm::vec3 kCanvas(.905f, .91f, .918f);
constexpr float kTop = 60, kLeft = 236, kRight = 316;

float distanceToSegment(ImVec2 p, ImVec2 a, ImVec2 b) {
    float dx = b.x - a.x, dy = b.y - a.y, l = dx * dx + dy * dy;
    float t = l > 0 ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / l, 0.f, 1.f) : 0;
    return std::hypot(p.x - a.x - t * dx, p.y - a.y - t * dy);
}

// Where along the line (origin + t * axis) the ray passes closest.
double alongAxis(Vec3 origin, Vec3 axis, Vec3 eye, Vec3 dir) {
    Vec3 w = origin - eye;
    double b = dot(axis, dir), d = dot(axis, w), e = dot(dir, w), den = 1 - b * b;
    return den < 1e-6 ? 0 : (b * e - d) / den;
}
bool onPlane(Vec3 point, Vec3 normal, Vec3 eye, Vec3 dir, Vec3& hit) {
    double d = dot(normal, dir);
    if (std::abs(d) < 1e-5) return false;
    double t = dot(normal, point - eye) / d;
    if (t <= 0) return false;
    hit = eye + dir * t;
    return true;
}

ImTextureRef image(uint32_t t) { return ImTextureRef(static_cast<ImTextureID>(t)); }

std::string slug(const std::string& name) {
    std::string out;
    for (unsigned char c : name) {
        if (std::isalnum(c) || c >= 0x80) out += static_cast<char>(std::tolower(c));
        else if (!out.empty() && out.back() != '-') out += '-';
    }
    while (!out.empty() && out.back() == '-') out.pop_back();
    return out.empty() ? "design" : out.substr(0, 60);
}

// "slat.3" and "slat.7" belong to one group.
std::string groupOf(const Part& p) {
    auto dot = p.key.find('.');
    return p.key.empty() ? "" : p.key.substr(0, dot) + (p.key.ends_with(".pull") ? ".pull" : "");
}

int typeText(ImGuiInputTextCallbackData* data) {
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        auto* s = static_cast<std::string*>(data->UserData);
        s->resize(static_cast<size_t>(data->BufTextLen));
        data->Buf = s->data();
    }
    return 0;
}
bool textField(const char* id, std::string& value) {
    return ImGui::InputText(id, value.data(), value.capacity() + 1, ImGuiInputTextFlags_CallbackResize, typeText, &value);
}

} // namespace

void FurnitureStudio::init(fs::path folder) {
    std::error_code ec;
    folder_ = folder.empty() ? fs::current_path(ec) / "Furniture" : std::move(folder);
    loadFonts();
    camera_.yaw = goal_.yaw = 34;
    camera_.pitch = goal_.pitch = 16;
}

// ---- The design in hand --------------------------------------------------

void FurnitureStudio::touched() {
    meshDirty_ = true;
    unsaved_ = true;
    lastEdit_ = ImGui::GetTime();
    if (selected_ && !design_.find(selected_)) selected_ = 0;
}

void FurnitureStudio::setDesign(FurnitureDesign design, fs::path path, bool unsaved) {
    design_ = std::move(design);
    path_ = std::move(path);
    history_.clear();
    selected_ = hovered_ = 0;
    drag_ = {};
    meshDirty_ = true;
    unsaved_ = unsaved;
    lastEdit_ = -1;
    screen_ = Screen::Work;
    frameView();
    camera_ = goal_;
    camera_.distance *= 1.15f;
}

void FurnitureStudio::newDesign(const std::string& id) {
    FurnitureDesign d = FurnitureDesign::fromTemplate(id);
    if (d.templateId.empty()) d.name = "My furniture";
    setDesign(std::move(d), {}, false);
}

bool FurnitureStudio::openDesign(const fs::path& file) {
    FurnitureDesign d;
    std::string error;
    if (!loadDesign(file.string(), d, &error)) {
        toastMessage(error, true);
        return false;
    }
    bool recovered = file.filename() == ".unsaved.bfd.json";
    setDesign(std::move(d), recovered ? fs::path() : file, recovered);
    return true;
}

bool FurnitureStudio::save() {
    std::error_code ec;
    fs::create_directories(folder_, ec);
    if (path_.empty()) {
        std::string base = slug(design_.name);
        path_ = folder_ / (base + ".bfd.json");
        for (int i = 2; fs::exists(path_, ec); ++i) path_ = folder_ / (base + "-" + std::to_string(i) + ".bfd.json");
    }
    if (!saveDesign(design_, path_.string())) {
        toastMessage("Could not save to " + path_.string(), true);
        path_.clear();
        return false;
    }
    fs::remove(folder_ / ".unsaved.bfd.json", ec);
    unsaved_ = false;
    lastEdit_ = -1;
    scanned_ = false;
    toastMessage("Saved to " + path_.string());
    return true;
}

fs::path FurnitureStudio::exportPath(const char* extension) {
    std::error_code ec;
    fs::create_directories(folder_ / "Exports", ec);
    std::string base = path_.empty() ? slug(design_.name) : path_.filename().string();
    if (base.ends_with(".bfd.json")) base.resize(base.size() - 9);
    return folder_ / "Exports" / (base + extension);
}

void FurnitureStudio::sendToScene(const Host& host, bool another) {
    // The scene refers to the design by its saved name, so give it one first.
    if ((path_.empty() || unsaved_) && !save()) return;
    std::string glb = exportPath(".glb").string();
    if (!exportGlb(design_, glb)) return toastMessage("Could not write " + glb, true);
    int copies = host.updateInScene ? host.updateInScene(glb) : 0;
    if (copies && !another) return toastMessage(copies == 1 ? "Updated in the scene" : "Updated " + std::to_string(copies) + " copies in the scene");
    std::string said = host.addToScene(glb, design_.name);
    toastMessage(said.empty() ? "The scene could not load this model" : said, said.empty());
}

void FurnitureStudio::scanFolder() {
    scanned_ = true;
    for (auto& s : saved_) StudioRenderer::deleteTexture(s.thumb);
    saved_.clear();
    std::error_code ec;
    std::vector<std::pair<fs::file_time_type, fs::path>> files;
    for (auto it = fs::directory_iterator(folder_, ec); !ec && it != fs::directory_iterator(); it.increment(ec))
        if (std::string n = it->path().filename().string(); n.ends_with(".bfd.json") && n[0] != '.') files.emplace_back(it->last_write_time(ec), it->path());
    std::sort(files.rbegin(), files.rend());
    for (auto& [time, path] : files) {
        SavedFile f{path, "", {}, 0};
        if (!loadDesign(path.string(), f.design)) continue;
        f.name = f.design.name;
        saved_.push_back(std::move(f));
        if (saved_.size() == 40) break;
    }
}

void FurnitureStudio::leave(std::function<void()> then) {
    if (!unsaved_) return then();
    afterLeave_ = std::move(then);
    askLeave_ = true;
}

void FurnitureStudio::toastMessage(const std::string& message, bool problem) {
    toast_ = message;
    toastProblem_ = problem;
    toastUntil_ = ImGui::GetTime() + (problem ? 7 : 3.5);
}

// ---- Camera and picking --------------------------------------------------

void FurnitureStudio::frameView() {
    Bounds b = design_.bounds();
    if (design_.parts.empty()) b = {{-60, 0, -60}, {60, 80, 60}};
    goal_.fov = camera_.fov;
    goal_.frame(b, viewSize_.x / std::max(1.f, viewSize_.y), 1.34f);
}

void FurnitureStudio::lookFrom(float yaw, float pitch) {
    // Take the short way round
    while (camera_.yaw - yaw > 180) camera_.yaw -= 360;
    while (camera_.yaw - yaw < -180) camera_.yaw += 360;
    goal_.yaw = yaw;
    goal_.pitch = pitch;
    frameView();
}

bool FurnitureStudio::project(Vec3 cm, ImVec2& out) const {
    glm::vec4 p = camera_.projection(viewSize_.x / viewSize_.y) * camera_.view() * glm::vec4(cm.x * .01, cm.y * .01, cm.z * .01, 1);
    if (p.w <= .001f) return false;
    out = {viewAt_.x + (p.x / p.w * .5f + .5f) * viewSize_.x, viewAt_.y + (.5f - p.y / p.w * .5f) * viewSize_.y};
    return true;
}

void FurnitureStudio::ray(ImVec2 m, Vec3& origin, Vec3& direction) const {
    glm::mat4 inverse = glm::inverse(camera_.projection(viewSize_.x / viewSize_.y) * camera_.view());
    glm::vec4 far = inverse * glm::vec4((m.x - viewAt_.x) / viewSize_.x * 2 - 1, 1 - (m.y - viewAt_.y) / viewSize_.y * 2, 1, 1);
    glm::vec3 eye = camera_.eye(), d = glm::normalize(glm::vec3(far) / far.w - eye);
    origin = {eye.x * 100.0, eye.y * 100.0, eye.z * 100.0};
    direction = {d.x, d.y, d.z};
}

int FurnitureStudio::pick(ImVec2 mouse) const {
    Vec3 o, d;
    ray(mouse, o, d);
    o = o * .01;
    const DesignMesh& m = renderer_.mesh();
    double best = 1e9;
    int part = 0;
    auto at = [&](uint32_t i) { const auto& v = m.vertices[m.indices[i]]; return Vec3{v.px, v.py, v.pz}; };
    auto cross = [](Vec3 a, Vec3 b) { return Vec3{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; };
    for (const auto& r : m.ranges)
        for (uint32_t i = r.indexOffset; i < r.indexOffset + r.indexCount; i += 3) {
            Vec3 a = at(i), e = at(i + 1) - a, f = at(i + 2) - a, p = cross(d, f);
            double det = dot(e, p);
            if (std::abs(det) < 1e-14) continue;
            Vec3 s = o - a;
            double u = dot(s, p) / det;
            if (u < 0 || u > 1) continue;
            Vec3 q = cross(s, e);
            double v = dot(d, q) / det, t = dot(f, q) / det;
            if (v < 0 || u + v > 1 || t < 1e-4 || t >= best) continue;
            best = t;
            part = r.partId;
        }
    return part;
}

// Lines the part up with its neighbours' edges and centres, or else the grid.
double FurnitureStudio::snapMove(const Part& part, int axis, double value) {
    if (!snap_ || ImGui::GetIO().KeyAlt) return value;
    Part moved = part;
    moved.position[axis] = value;
    Bounds b = design_.partBounds(moved);
    double reach = camera_.distance * 100 * .008, best = reach, shift = 0, at = 0;
    auto consider = [&](double mine, double theirs) {
        if (std::abs(theirs - mine) < best) { best = std::abs(theirs - mine); shift = theirs - mine; at = theirs; }
    };
    if (axis == 1) consider(b.min.y, 0);
    for (const Part& other : design_.parts) {
        if (other.id == part.id || other.hidden) continue;
        Bounds o = design_.partBounds(other);
        for (double mine : {b.min[axis], b.max[axis]}) { consider(mine, o.min[axis]); consider(mine, o.max[axis]); }
        consider(b.center()[axis], o.center()[axis]);
    }
    if (best < reach) {
        guides_.emplace_back(axis, at);
        return value + shift;
    }
    double grid = inches_ ? 2.54 / 4 : .5;
    return std::round(value / grid) * grid;
}

// ---- Handles in the view -------------------------------------------------

void FurnitureStudio::handles(const Part& part) {
    ImDrawList* d = ImGui::GetWindowDrawList();
    ImVec2 mouse = ImGui::GetIO().MousePos, c;
    bool busy = drag_.kind != DragKind::None, over = ImGui::IsItemHovered() && !busy;
    if (!busy) hotKind_ = DragKind::None;
    if (!project(part.position, c)) return;
    float nearest = 13;
    double reach = camera_.distance * 100 * .115;
    auto offer = [&](DragKind kind, int axis, int sign, float distance) {
        if (over && distance < nearest) { nearest = distance; hotKind_ = kind; hotAxis_ = axis; hotSign_ = sign; }
    };
    auto isHot = [&](DragKind kind, int axis, int sign) { return hotKind_ == kind && hotAxis_ == axis && hotSign_ == sign; };
    auto shade = [&](int axis, bool hot) { return busy && !hot ? (kAxisColor[axis] & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, 70) : kAxisColor[axis]; };

    if (tool_ == Tool::Move) {
        ImVec2 tips[3];
        bool ok[3];
        for (int i = 0; i < 3; ++i) {
            Vec3 e{};
            e[i] = reach;
            ok[i] = project(part.position + e, tips[i]) && std::hypot(tips[i].x - c.x, tips[i].y - c.y) > 14;
            if (ok[i]) offer(DragKind::Axis, i, 1, distanceToSegment(mouse, c, tips[i]));
        }
        for (int i = 0; i < 3; ++i) {
            if (!ok[i]) continue;
            bool hot = isHot(DragKind::Axis, i, 1);
            float l = std::hypot(tips[i].x - c.x, tips[i].y - c.y), ux = (tips[i].x - c.x) / l, uy = (tips[i].y - c.y) / l;
            d->AddLine({c.x + ux * 8, c.y + uy * 8}, tips[i], IM_COL32(255, 255, 255, 200), hot ? 7.f : 6.f);
            d->AddLine({c.x + ux * 8, c.y + uy * 8}, tips[i], shade(i, hot), hot ? 4.f : 3.f);
            d->AddTriangleFilled({tips[i].x + ux * 13, tips[i].y + uy * 13}, {tips[i].x - uy * 7, tips[i].y + ux * 7}, {tips[i].x + uy * 7, tips[i].y - ux * 7}, shade(i, hot));
        }
        d->AddCircleFilled(c, 5, IM_COL32_WHITE);
        d->AddCircle(c, 5, Ink::text, 0, 1.5f);
    } else if (tool_ == Tool::Rotate) {
        for (int i = 0; i < 3; ++i) {
            std::vector<ImVec2> ring;
            float distance = 1e9f;
            for (int k = 0; k <= 64; ++k) {
                double a = k * 6.283185307 / 64;
                Vec3 p{};
                p[(i + 1) % 3] = std::cos(a) * reach;
                p[(i + 2) % 3] = std::sin(a) * reach;
                ImVec2 q;
                if (!project(part.position + p, q)) { ring.clear(); break; }
                if (!ring.empty()) distance = std::min(distance, distanceToSegment(mouse, ring.back(), q));
                ring.push_back(q);
            }
            if (ring.empty()) continue;
            offer(DragKind::Ring, i, 1, distance);
            bool hot = isHot(DragKind::Ring, i, 1);
            d->AddPolyline(ring.data(), static_cast<int>(ring.size()), IM_COL32(255, 255, 255, 170), 0, hot ? 7.f : 5.f);
            d->AddPolyline(ring.data(), static_cast<int>(ring.size()), shade(i, hot), 0, hot ? 4.f : 2.5f);
        }
    } else {
        Basis b = basisFromEuler(part.rotation);
        for (int i = 0; i < 3; ++i)
            for (int s = -1; s <= 1; s += 2) {
                Vec3 face = part.position + b.axis[i] * (s * part.size[i] * .5);
                ImVec2 p, q;
                if (!project(face, p) || !project(face + b.axis[i] * (s * reach * .16), q)) continue;
                offer(DragKind::Face, i, s, std::hypot(mouse.x - q.x, mouse.y - q.y));
                bool hot = isHot(DragKind::Face, i, s);
                d->AddLine(p, q, shade(i, hot), 2);
                d->AddCircleFilled(q, hot ? 9.f : 7.5f, IM_COL32_WHITE);
                d->AddCircleFilled(q, hot ? 7.f : 5.5f, shade(i, hot));
            }
    }
}

void FurnitureStudio::startDrag() {
    ImGuiIO& io = ImGui::GetIO();
    drag_ = {};
    if (io.MouseClicked[1] || io.MouseClicked[2]) {
        drag_.kind = io.MouseClicked[2] || io.KeyShift ? DragKind::Pan : DragKind::Orbit;
        return;
    }
    const Part* part = design_.find(selected_);
    Vec3 eye, dir;
    ray(io.MousePos, eye, dir);
    if (part && hotKind_ != DragKind::None) {
        drag_.kind = hotKind_;
        drag_.axis = hotAxis_;
        drag_.sign = hotSign_;
        drag_.before = *part;
        drag_.origin = part->position;
        if (hotKind_ == DragKind::Axis) {
            Vec3 a{};
            a[hotAxis_] = 1;
            drag_.start = alongAxis(part->position, a, eye, dir);
        } else if (hotKind_ == DragKind::Face) {
            drag_.start = alongAxis(part->position, basisFromEuler(part->rotation).axis[hotAxis_], eye, dir);
        } else {
            Vec3 n{}, hit;
            n[hotAxis_] = 1;
            if (!onPlane(part->position, n, eye, dir, hit)) { drag_ = {}; return; }
            Vec3 r = hit - part->position;
            drag_.start = std::atan2(r[(hotAxis_ + 2) % 3], r[(hotAxis_ + 1) % 3]);
        }
        return;
    }
    if (io.KeyShift) { drag_.kind = DragKind::Pan; return; }
    if (part && hovered_ == selected_) {
        // Slide the part itself: along the floor, or up and down when seen from the side.
        drag_.kind = DragKind::Plane;
        drag_.before = *part;
        drag_.axis = std::abs(dir.y) > .2 ? 1 : std::abs(dir.x) > std::abs(dir.z) ? 0 : 2;
        Vec3 n{};
        n[drag_.axis] = 1;
        if (onPlane(part->position, n, eye, dir, drag_.origin)) return;
        drag_ = {};
    }
    drag_.kind = DragKind::Orbit;
}

void FurnitureStudio::continueDrag() {
    ImGuiIO& io = ImGui::GetIO();
    guides_.clear();
    if (drag_.kind == DragKind::None) return;
    if (!io.MouseDown[0] && !io.MouseDown[1] && !io.MouseDown[2]) {
        if (!drag_.moved && io.MouseReleased[0]) selected_ = hovered_;
        drag_ = {};
        history_.endMerge();
        return;
    }
    if (!drag_.moved && !ImGui::IsMouseDragging(0, 4) && !ImGui::IsMouseDragging(1, 2) && !ImGui::IsMouseDragging(2, 2)) return;
    drag_.moved = true;

    if (drag_.kind == DragKind::Orbit) {
        goal_.yaw = camera_.yaw -= io.MouseDelta.x * .35f;
        goal_.pitch = camera_.pitch = std::clamp(camera_.pitch + io.MouseDelta.y * .3f, 1.f, 89.9f);
        return;
    }
    if (drag_.kind == DragKind::Pan) {
        glm::mat4 v = camera_.view();
        float s = 2 * camera_.distance * std::tan(glm::radians(camera_.fov * .5f)) / viewSize_.y;
        glm::vec3 move = (glm::vec3(v[0][0], v[1][0], v[2][0]) * -io.MouseDelta.x + glm::vec3(v[0][1], v[1][1], v[2][1]) * io.MouseDelta.y) * s;
        goal_.target = camera_.target += move;
        return;
    }
    Part* part = design_.find(selected_);
    if (!part) { drag_ = {}; return; }
    Part next = drag_.before;
    Vec3 eye, dir;
    ray(io.MousePos, eye, dir);
    if (drag_.kind == DragKind::Axis) {
        Vec3 a{};
        a[drag_.axis] = 1;
        double t = alongAxis(drag_.origin, a, eye, dir) - drag_.start;
        next.position[drag_.axis] = snapMove(next, drag_.axis, drag_.before.position[drag_.axis] + t);
    } else if (drag_.kind == DragKind::Plane) {
        Vec3 n{}, hit;
        n[drag_.axis] = 1;
        if (!onPlane(drag_.origin, n, eye, dir, hit)) return;
        for (int i = 0; i < 3; ++i)
            if (i != drag_.axis) next.position[i] = snapMove(next, i, drag_.before.position[i] + hit[i] - drag_.origin[i]);
    } else if (drag_.kind == DragKind::Ring) {
        Vec3 n{}, hit;
        n[drag_.axis] = 1;
        if (!onPlane(drag_.origin, n, eye, dir, hit)) return;
        Vec3 r = hit - drag_.origin;
        double turn = (std::atan2(r[(drag_.axis + 2) % 3], r[(drag_.axis + 1) % 3]) - drag_.start) * 57.29577951;
        while (turn > 180) turn -= 360;
        while (turn < -180) turn += 360;
        if (snap_ && !io.KeyAlt) turn = std::round(turn / 5) * 5;
        Vec3 e{};
        e[drag_.axis] = turn;
        Basis spin = basisFromEuler(e), b = basisFromEuler(drag_.before.rotation);
        for (Vec3& axis : b.axis) axis = rotate(spin, axis);
        next.rotation = eulerFromBasis(b);
    } else {
        Vec3 axis = basisFromEuler(drag_.before.rotation).axis[drag_.axis];
        double grow = (alongAxis(drag_.origin, axis, eye, dir) - drag_.start) * drag_.sign;
        double size = drag_.before.size[drag_.axis] + grow;
        if (snap_ && !io.KeyAlt) { double g = inches_ ? 2.54 / 8 : .5; size = std::round(size / g) * g; }
        size = std::clamp(size, .3, 1000.0);
        next.size[drag_.axis] = size;
        next.position = drag_.before.position + axis * (drag_.sign * (size - drag_.before.size[drag_.axis]) * .5);
        // A round part stays round unless it was already oval.
        int across = 2 - drag_.axis;
        if (next.shape == PartShape::Round && drag_.axis != 1 && std::abs(drag_.before.size.x - drag_.before.size.z) < .01) next.size[across] = size;
    }
    bool same = true;
    for (int i = 0; i < 3; ++i) same &= next.position[i] == part->position[i] && next.size[i] == part->size[i] && next.rotation[i] == part->rotation[i];
    if (same) return;
    edit("drag");
    part->position = next.position;
    part->size = next.size;
    part->rotation = next.rotation;
    touched();
}

void FurnitureStudio::drawDimensions() {
    if (design_.parts.empty()) return;
    // While a part is selected its own size matters more than the whole piece's.
    const Part* part = design_.find(selected_);
    Bounds b = part ? design_.partBounds(*part) : design_.bounds();
    Vec3 size = b.size();
    glm::vec3 eye = camera_.eye() * 100.f;
    double gap = camera_.distance * 100 * .022;
    double fx = eye.x > b.center().x ? b.max.x + gap : b.min.x - gap, fz = eye.z > b.center().z ? b.max.z + gap : b.min.z - gap;
    double bx = eye.x > b.center().x ? b.min.x - gap : b.max.x + gap, y = part ? b.min.y : 0;
    ImDrawList* d = ImGui::GetWindowDrawList();
    ImGui::PushFont(fonts().semibold, 13);
    auto measure = [&](Vec3 a, Vec3 c, double cm) {
        ImVec2 p, q;
        if (!project(a, p) || !project(c, q)) return;
        float dx = q.x - p.x, dy = q.y - p.y, l = std::hypot(dx, dy);
        std::string s = formatLength(cm, inches_);
        ImVec2 t = ImGui::CalcTextSize(s.c_str());
        if (l < t.x * .55f) return;
        float nx = -dy / l * 5, ny = dx / l * 5;
        const ImU32 ink = IM_COL32(70, 76, 90, 255);
        d->AddLine(p, q, ink, 1.3f);
        d->AddLine({p.x - nx, p.y - ny}, {p.x + nx, p.y + ny}, ink, 1.3f);
        d->AddLine({q.x - nx, q.y - ny}, {q.x + nx, q.y + ny}, ink, 1.3f);
        ImVec2 m((p.x + q.x) / 2, (p.y + q.y) / 2);
        d->AddRectFilled({m.x - t.x / 2 - 7, m.y - t.y / 2 - 3}, {m.x + t.x / 2 + 7, m.y + t.y / 2 + 3}, IM_COL32_WHITE, 9);
        d->AddText({m.x - t.x / 2, m.y - t.y / 2}, Ink::text, s.c_str());
    };
    measure({b.min.x, y, fz}, {b.max.x, y, fz}, size.x);
    if (camera_.pitch < 80) measure({bx, b.min.y, fz}, {bx, b.max.y, fz}, size.y);
    measure({fx, y, b.min.z}, {fx, y, b.max.z}, size.z);
    ImGui::PopFont();
}

void FurnitureStudio::viewport(ImVec2 at, ImVec2 size) {
    ImGuiIO& io = ImGui::GetIO();
    viewAt_ = at;
    viewSize_ = {std::max(8.f, size.x), std::max(8.f, size.y)};

    // Glide towards wherever the camera is meant to be
    float k = 1 - std::exp(-io.DeltaTime * 11);
    auto ease = [&](float& v, float goal, float close) { v = std::abs(goal - v) < close ? goal : v + (goal - v) * k; };
    ease(camera_.yaw, goal_.yaw, .02f);
    ease(camera_.pitch, goal_.pitch, .02f);
    ease(camera_.distance, goal_.distance, .0005f);
    for (int i = 0; i < 3; ++i) ease(camera_.target[i], goal_.target[i], .0002f);

    if (meshDirty_) {
        meshDirty_ = false;
        renderer_.setMesh(buildDesignMesh(design_));
        checks_ = checkDesign(design_);
        weight_ = design_.weightKg();
    }
    RenderOptions options;
    options.backdrop = kCanvas;
    options.selected = selected_;
    options.hovered = drag_.kind == DragKind::None && hotKind_ == DragKind::None ? hovered_ : 0;
    options.outlinePixels = 2 * io.DisplayFramebufferScale.x;
    uint32_t picture = renderer_.render(static_cast<int>(viewSize_.x * io.DisplayFramebufferScale.x), static_cast<int>(viewSize_.y * io.DisplayFramebufferScale.y), camera_, options);
    renderOk_ = picture != 0;

    ImGui::SetCursorScreenPos(at);
    ImGui::PushClipRect(at, {at.x + size.x, at.y + size.y}, true);
    if (picture) ImGui::GetWindowDrawList()->AddImage(image(picture), at, {at.x + size.x, at.y + size.y}, {0, 1}, {1, 0});
    else ImGui::GetWindowDrawList()->AddText({at.x + 30, at.y + 90}, Ink::warn, "The 3D view needs OpenGL 3.3 or newer.");
    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton("view", viewSize_, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    bool hover = ImGui::IsItemHovered();

    if (dimensions_ && drag_.kind != DragKind::Ring) drawDimensions();
    const Part* part = design_.find(selected_);
    if (part && !part->hidden) handles(*part);
    else if (drag_.kind == DragKind::None) hotKind_ = DragKind::None;
    if (drag_.kind == DragKind::None) hovered_ = hover && hotKind_ == DragKind::None ? pick(io.MousePos) : (hotKind_ != DragKind::None ? hovered_ : 0);

    // What the part has lined up with
    for (auto [axis, value] : guides_) {
        if (!part) break;
        Bounds b = design_.bounds();
        int other = axis == 0 ? 2 : 0;
        Vec3 p = part->position, q = p;
        p[axis] = q[axis] = value;
        p[other] = b.min[other] - 12;
        q[other] = b.max[other] + 12;
        ImVec2 s, t;
        if (project(p, s) && project(q, t)) ImGui::GetWindowDrawList()->AddLine(s, t, IM_COL32(222, 40, 130, 230), 1.6f);
    }

    if (hover && drag_.kind == DragKind::None && (io.MouseClicked[0] || io.MouseClicked[1] || io.MouseClicked[2])) startDrag();
    continueDrag();
    if (hover && io.MouseWheel != 0) goal_.distance = std::clamp(goal_.distance * std::pow(.88f, io.MouseWheel), .15f, 30.f);
    if (hover && io.MouseDoubleClicked[0] && hovered_)
        if (const Part* p = design_.find(hovered_)) goal_.target = glm::vec3(p->position.x, p->position.y, p->position.z) * .01f;
    if (hotKind_ != DragKind::None || drag_.kind == DragKind::Plane) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);

    // Overall size and weight
    if (!design_.parts.empty()) {
        Vec3 s = design_.bounds().size();
        std::string line = formatLength(s.x, inches_) + " wide   " + formatLength(s.z, inches_) + " deep   " + formatLength(s.y, inches_) + " high   ";
        char kg[48];
        if (inches_) std::snprintf(kg, sizeof kg, "about %.0f lb", weight_ * 2.20462);
        else std::snprintf(kg, sizeof kg, weight_ < 10 ? "about %.1f kg" : "about %.0f kg", weight_);
        ImGui::SetCursorScreenPos({at.x + 20, at.y + 16});
        text((line + kg).c_str(), Ink::muted, 14);
    } else {
        const char* hint = "Add a board, a round or a cushion on the left to begin.";
        ImVec2 t = ImGui::CalcTextSize(hint);
        ImGui::SetCursorScreenPos({at.x + (size.x - t.x) / 2, at.y + size.y * .42f});
        text(hint, Ink::muted, 15);
    }
    viewToolbar(at, size);
    ImGui::PopClipRect();
}

void FurnitureStudio::viewToolbar(ImVec2 at, ImVec2 size) {
    const float h = 46, w = 34 * 6 + 4 * 5 + 8 * 2 + 17 * 2 + 4 * 52 + 12 + 6;
    ImVec2 p(std::floor(at.x + (size.x - w) / 2), at.y + size.y - h - 18);
    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddRectFilled({p.x, p.y + 2}, {p.x + w, p.y + h + 3}, IM_COL32(30, 36, 50, 22), 13);
    d->AddRectFilled(p, {p.x + w, p.y + h}, IM_COL32_WHITE, 12);
    ImGui::SetCursorScreenPos({p.x + 6, p.y + 6});
    ImGui::BeginChild("toolbar", {w - 12, 34}, 0, ImGuiWindowFlags_NoScrollbar);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4, 0));
    bool any = design_.find(selected_) != nullptr;
    auto tool = [&](Tool t, const char* id, Icon icon, const char* tip) {
        if (iconButton(id, icon, tip, tool_ == t && any, any)) tool_ = t;
        ImGui::SameLine();
    };
    auto divide = [&] {
        ImVec2 q = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddLine({q.x + 6, q.y + 7}, {q.x + 6, q.y + 27}, Ink::line);
        ImGui::Dummy({13, 34});
        ImGui::SameLine();
    };
    tool(Tool::Move, "move", Icon::Move, any ? "Move (W)" : "Select a part to move it");
    tool(Tool::Rotate, "rotate", Icon::Rotate, any ? "Rotate (E)" : "Select a part to rotate it");
    tool(Tool::Resize, "resize", Icon::Resize, any ? "Resize (R)" : "Select a part to resize it");
    divide();
    if (iconButton("snap", Icon::Magnet, snap_ ? "Snapping is on. Hold Alt to move freely" : "Snapping is off", snap_)) snap_ = !snap_;
    ImGui::SameLine();
    if (iconButton("dims", Icon::Ruler, "Show sizes", dimensions_)) dimensions_ = !dimensions_;
    ImGui::SameLine();
    if (iconButton("fit", Icon::Frame, "Fit to view (F)")) frameView();
    ImGui::SameLine();
    divide();
    struct { const char* name; float yaw, pitch; } views[] = {{"Angle", 34, 16}, {"Front", 0, 2}, {"Side", 90, 2}, {"Top", 0, 89.9f}};
    for (auto& v : views) {
        bool on = std::abs(goal_.yaw - v.yaw) < .5f && std::abs(goal_.pitch - v.pitch) < .5f;
        ImGui::PushStyleColor(ImGuiCol_Button, on ? Ink::accentPale : IM_COL32(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_Text, on ? Ink::accentDark : Ink::text);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0, 8));
        ImGui::PushFont(fonts().regular, 14);
        if (ImGui::Button(v.name, {52, 34})) lookFrom(v.yaw, v.pitch);
        ImGui::PopFont();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(2);
        ImGui::SameLine();
    }
    ImGui::PopStyleVar();
    ImGui::EndChild();
}

// ---- Panels --------------------------------------------------------------

void FurnitureStudio::partsPanel() {
    ImGui::Dummy({0, 6});
    text("Add", Ink::text, 16, true);
    float w = (ImGui::GetContentRegionAvail().x - 12) / 3;
    struct { const char* name; PartShape shape; BF_MaterialType material; const char* tip; } adds[] = {
        {"Board", PartShape::Block, BF_MAT_WHITE_OAK, "A board, panel or block"},
        {"Round", PartShape::Round, BF_MAT_WHITE_OAK, "A leg, rail, disc or knob"},
        {"Cushion", PartShape::Cushion, BF_MAT_LINEN_OAT, "A seat, pad or pillow"}};
    for (int i = 0; i < 3; ++i) {
        if (i) ImGui::SameLine(0, 6);
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::PushID(i);
        if (ImGui::Button("##add", {w, 66})) {
            edit();
            selected_ = design_.addPart(adds[i].shape, adds[i].material);
            tool_ = Tool::Move;
            touched();
        }
        ImGui::PopID();
        tooltip(adds[i].tip);
        ImDrawList* d = ImGui::GetWindowDrawList();
        ImVec2 c(p.x + w / 2, p.y + 25);
        if (i == 0) {
            ImVec2 q[4] = {{c.x - 15, c.y - 1}, {c.x - 2, c.y - 9}, {c.x + 15, c.y - 1}, {c.x + 2, c.y + 7}};
            d->AddConvexPolyFilled(q, 4, IM_COL32(205, 170, 126, 255));
            ImVec2 l[4] = {q[0], q[3], {q[3].x, q[3].y + 5}, {q[0].x, q[0].y + 5}}, r[4] = {q[3], q[2], {q[2].x, q[2].y + 5}, {q[3].x, q[3].y + 5}};
            d->AddConvexPolyFilled(l, 4, IM_COL32(170, 132, 90, 255));
            d->AddConvexPolyFilled(r, 4, IM_COL32(188, 150, 106, 255));
        } else if (i == 1) {
            d->AddRectFilled({c.x - 7, c.y - 9}, {c.x + 7, c.y + 9}, IM_COL32(188, 150, 106, 255));
            d->AddEllipseFilled({c.x, c.y + 9}, {7, 3.5f}, IM_COL32(188, 150, 106, 255));
            d->AddEllipseFilled({c.x, c.y - 9}, {7, 3.5f}, IM_COL32(216, 184, 142, 255));
        } else {
            d->AddRectFilled({c.x - 15, c.y - 7}, {c.x + 15, c.y + 9}, IM_COL32(196, 182, 158, 255), 7);
            d->AddRectFilled({c.x - 15, c.y - 9}, {c.x + 15, c.y + 4}, IM_COL32(222, 210, 188, 255), 6);
        }
        ImGui::PushFont(fonts().regular, 13);
        ImVec2 t = ImGui::CalcTextSize(adds[i].name);
        d->AddText({c.x - t.x / 2, p.y + 45}, Ink::text, adds[i].name);
        ImGui::PopFont();
    }

    ImGui::Dummy({0, 6});
    text("Parts", Ink::text, 16, true);
    ImGui::BeginChild("list", {0, 0});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4, 2));
    std::map<std::string, int> counts;
    for (const Part& p : design_.parts) ++counts[groupOf(p)];
    auto row = [&](Part& p, float indent) {
        ImGui::PushID(p.id);
        ImVec2 q = ImGui::GetCursorScreenPos();
        float width = ImGui::GetContentRegionAvail().x;
        bool on = p.id == selected_;
        ImGui::SetNextItemAllowOverlap();
        if (ImGui::InvisibleButton("row", {width, 30})) selected_ = on ? 0 : p.id;
        bool hover = ImGui::IsItemHovered() || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible);
        if (hover) hovered_ = p.id;
        ImDrawList* d = ImGui::GetWindowDrawList();
        if (on || hover) d->AddRectFilled(q, {q.x + width, q.y + 30}, on ? Ink::accentPale : IM_COL32(243, 244, 247, 255), 7);
        d->AddImageRounded(image(renderer_.swatchTexture(p.material)), {q.x + 8 + indent, q.y + 8}, {q.x + 22 + indent, q.y + 22}, {0, 0}, {.3f, .3f}, p.hidden ? IM_COL32(255, 255, 255, 90) : IM_COL32_WHITE, 4);
        ImGui::PushFont(on ? fonts().semibold : fonts().regular, 14);
        d->PushClipRect({q.x, q.y}, {q.x + width - (hover || p.hidden ? 30 : 6), q.y + 30}, true);
        d->AddText({q.x + 31 + indent, q.y + 7}, p.hidden ? Ink::faint : on ? Ink::accentDark : Ink::text, p.name.c_str());
        d->PopClipRect();
        ImGui::PopFont();
        if (hover || p.hidden || on) {
            ImGui::SameLine();
            ImGui::SetCursorScreenPos({q.x + width - 29, q.y + 1});
            if (iconButton("eye", p.hidden ? Icon::EyeOff : Icon::Eye, p.hidden ? "Show" : "Hide", false, true, 28)) { edit(); p.hidden = !p.hidden; touched(); }
        }
        ImGui::SetCursorScreenPos({q.x, q.y + 30});
        ImGui::Dummy({0, 0});
        ImGui::PopID();
    };
    std::set<std::string> done;
    for (size_t i = 0; i < design_.parts.size(); ++i) {
        std::string g = groupOf(design_.parts[i]);
        if (g.empty() || counts[g] < 3) { row(design_.parts[i], 0); continue; }
        if (!done.insert(g).second) continue;
        bool holds = false;
        for (const Part& p : design_.parts) holds |= p.id == selected_ && groupOf(p) == g;
        ImGui::PushID(g.c_str());
        ImGuiStorage* store = ImGui::GetStateStorage();
        ImGuiID key = ImGui::GetID("open");
        bool openNow = store->GetBool(key, false) || holds;
        ImVec2 q = ImGui::GetCursorScreenPos();
        float width = ImGui::GetContentRegionAvail().x;
        if (ImGui::InvisibleButton("group", {width, 30})) store->SetBool(key, !openNow);
        ImDrawList* d = ImGui::GetWindowDrawList();
        if (ImGui::IsItemHovered()) d->AddRectFilled(q, {q.x + width, q.y + 30}, IM_COL32(243, 244, 247, 255), 7);
        std::string name = design_.parts[i].name;
        for (const Part& p : design_.parts)
            if (groupOf(p) == g)
                if (std::string shared = sharedName(name, p.name); !shared.empty()) name = shared;
        if (name.ends_with("lf")) name.replace(name.size() - 1, 1, "ves");    // shelf, shelves
        else if (name.ends_with("ch")) name += "es";
        else if (!name.ends_with("s")) name += "s";
        d->AddImageRounded(image(renderer_.swatchTexture(design_.parts[i].material)), {q.x + 8, q.y + 8}, {q.x + 22, q.y + 22}, {0, 0}, {.3f, .3f}, IM_COL32_WHITE, 4);
        ImGui::PushFont(fonts().regular, 14);
        d->AddText({q.x + 31, q.y + 7}, Ink::text, name.c_str());
        std::string n = std::to_string(counts[g]);
        d->AddText({q.x + width - 30 - ImGui::CalcTextSize(n.c_str()).x, q.y + 7}, Ink::muted, n.c_str());
        ImGui::PopFont();
        drawIcon(d, Icon::Chevron, {q.x + width - 15, q.y + 15}, 13, Ink::muted);
        ImGui::PopID();
        if (openNow)
            for (Part& p : design_.parts)
                if (groupOf(p) == g) row(p, 14);
    }
    ImGui::PopStyleVar();
    ImGui::Dummy({0, 12});
    ImGui::EndChild();
}

bool FurnitureStudio::finishRow(const char* id, const std::string& label, BF_MaterialType& material) {
    ImGui::PushID(id);
    float w = ImGui::GetContentRegionAvail().x;
    ImVec2 q = ImGui::GetCursorScreenPos();
    if (ImGui::Button("##finish", {w, 50})) ImGui::OpenPopup("finishes");
    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddImageRounded(image(renderer_.swatchTexture(material)), {q.x + 8, q.y + 8}, {q.x + 42, q.y + 42}, {0, 0}, {.5f, .5f}, IM_COL32_WHITE, 7);
    d->AddRect({q.x + 8, q.y + 8}, {q.x + 42, q.y + 42}, IM_COL32(0, 0, 0, 28), 7);
    ImGui::PushFont(fonts().regular, 13);
    d->AddText({q.x + 54, q.y + 8}, Ink::muted, label.c_str());
    ImGui::PopFont();
    ImGui::PushFont(fonts().regular, 15);
    d->AddText({q.x + 54, q.y + 23}, Ink::text, materialInfo(material).name);
    ImGui::PopFont();
    drawIcon(d, Icon::Chevron, {q.x + w - 18, q.y + 25}, 14, Ink::muted);

    bool changed = false;
    // Beside the panel, and always wholly on screen
    const ImGuiViewport* screen = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos({q.x - 14, std::max(screen->Pos.y + 12, std::min(q.y - 60, screen->Pos.y + screen->Size.y - 480))}, ImGuiCond_Appearing, {1, 0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 12));
    if (ImGui::BeginPopup("finishes")) {
        const MaterialFamily order[] = {MaterialFamily::Wood, MaterialFamily::Paint, MaterialFamily::Fabric, MaterialFamily::Leather, MaterialFamily::Stone, MaterialFamily::Metal, MaterialFamily::Glass, MaterialFamily::Ceramic};
        const float swatch = 52;
        ImGui::BeginChild("swatches", {6 * swatch + 5 * 8 + 12, 440});
        for (MaterialFamily family : order) {
            text(materialFamilyName(family), Ink::muted, 13.5f);
            int n = 0;
            for (const MaterialInfo& m : materialCatalog()) {
                if (m.family != family) continue;
                if (n++ % 6) ImGui::SameLine(0, 8);
                ImVec2 p = ImGui::GetCursorScreenPos();
                ImGui::PushID(m.key);
                if (ImGui::InvisibleButton("swatch", {swatch, swatch})) { material = m.type; changed = true; ImGui::CloseCurrentPopup(); }
                ImDrawList* l = ImGui::GetWindowDrawList();
                l->AddImageRounded(image(renderer_.swatchTexture(m.type)), p, {p.x + swatch, p.y + swatch}, {0, 0}, {.55f, .55f}, IM_COL32_WHITE, 9);
                bool on = m.type == material, hover = ImGui::IsItemHovered() || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible);
                if (on || hover) {
                    l->AddRect({p.x + 1, p.y + 1}, {p.x + swatch - 1, p.y + swatch - 1}, on ? Ink::accent : Ink::text, 9, on ? 3.f : 2.f);
                    if (on) l->AddRect({p.x + 3.5f, p.y + 3.5f}, {p.x + swatch - 3.5f, p.y + swatch - 3.5f}, IM_COL32_WHITE, 7, 1.5f);
                } else l->AddRect(p, {p.x + swatch, p.y + swatch}, IM_COL32(0, 0, 0, 28), 9);
                ImGui::PopID();
                tooltip(m.name);
            }
            ImGui::Dummy({0, 2});
        }
        ImGui::EndChild();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
    ImGui::PopID();
    return changed;
}

void FurnitureStudio::checksPanel() {
    int problems = 0, tips = 0;
    for (const auto& c : checks_) { problems += c.level == CheckLevel::Problem; tips += c.level == CheckLevel::Tip; }
    ImVec2 q = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x;
    std::string title = problems ? std::to_string(problems) + (problems == 1 ? " thing to fix" : " things to fix") : design_.parts.empty() ? "Nothing to check yet" : "Sound to build";
    if (!problems && tips && !design_.parts.empty()) title += tips == 1 ? ", with a tip" : ", with tips";
    ImU32 tone = problems ? Ink::warn : Ink::good;
    ImDrawList* d = ImGui::GetWindowDrawList();
    if (ImGui::InvisibleButton("checks", {w, 40})) showGoodChecks_ = !showGoodChecks_;
    d->AddRectFilled(q, {q.x + w, q.y + 40}, problems ? IM_COL32(255, 244, 230, 255) : IM_COL32(232, 246, 239, 255), 9);
    if (ImGui::IsItemHovered()) d->AddRect(q, {q.x + w, q.y + 40}, tone, 9);
    drawIcon(d, problems ? Icon::Alert : Icon::Check, {q.x + 20, q.y + 20}, 16, tone);
    ImGui::PushFont(fonts().semibold, 14.5f);
    d->AddText({q.x + 38, q.y + 11}, tone, title.c_str());
    ImGui::PopFont();
    drawIcon(d, Icon::Chevron, {q.x + w - 18, q.y + 20}, 13, tone);
    int i = 0;
    for (const auto& c : checks_) {
        if (c.level != CheckLevel::Problem && !showGoodChecks_) continue;
        ImGui::PushID(++i);
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::BeginGroup();
        ImGui::Dummy({26, 1});
        ImGui::SameLine(0, 0);
        ImGui::BeginGroup();
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 1));
        wrapped(c.title.c_str(), Ink::text, 14.5f);
        wrapped(c.detail.c_str(), Ink::muted, 13.5f);
        ImGui::PopStyleVar();
        ImGui::EndGroup();
        ImGui::EndGroup();
        drawIcon(ImGui::GetWindowDrawList(), c.level == CheckLevel::Good ? Icon::Check : c.level == CheckLevel::Tip ? Icon::Info : Icon::Alert, {p.x + 12, p.y + 10}, 14,
                 c.level == CheckLevel::Good ? Ink::good : c.level == CheckLevel::Tip ? Ink::tip : Ink::warn);
        if (c.partId && ImGui::IsItemHovered()) {
            hovered_ = c.partId;
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (ImGui::IsMouseClicked(0)) selected_ = c.partId;
        }
        ImGui::PopID();
    }
}

void FurnitureStudio::designPanel() {
    checksPanel();
    const TemplateInfo* t = findTemplate(design_.templateId);
    if (!t) {
        sectionTitle("Built from parts");
        wrapped("Click a part to change its size, shape and finish. Drag it to move it.", Ink::muted, 14.5f);
        if (!design_.parts.empty()) {
            ImGui::Dummy({0, 4});
            if (button("Stand it on the floor", false, {-1, 36})) { edit(); design_.dropToFloor(); touched(); }
        }
        return;
    }
    for (const char* group : {"Size", "Layout", "Style"}) {
        bool any = false;
        for (const auto& p : t->params) any |= p.group == group;
        if (!any) continue;
        sectionTitle(group);
        for (const auto& p : t->params) {
            if (p.group != group) continue;
            // Hide what has no effect right now
            auto off = [&](const char* id) { return design_.params.count(id) && design_.param(id) < .5; };
            if ((p.id == "apronHeight" && off("apron")) || (p.id == "mattressHeight" && off("mattress")) || (p.id == "pad" && off("cushion"))) continue;
            double v = design_.param(p.id);
            FieldResult r;
            switch (p.kind) {
                case ParamKind::Length: r = lengthSlider(p.label.c_str(), v, p.min, p.max, inches_); break;
                case ParamKind::Angle: r = angleSlider(p.label.c_str(), v, p.min, p.max); break;
                case ParamKind::Count: r = countStepper(p.label.c_str(), v, p.min, p.max); break;
                case ParamKind::Toggle: {
                    bool on = v > .5;
                    if (toggle(p.label.c_str(), on)) { v = on; r = {true, true}; }
                    break;
                }
                case ParamKind::Choice: {
                    int i = static_cast<int>(v);
                    text(p.label.c_str());
                    if (segmented(p.id.c_str(), p.choices, i)) { v = i; r = {true, true}; }
                    ImGui::Dummy({0, 2});
                    break;
                }
            }
            if (r.changed) { edit("param:" + p.id); design_.setParam(p.id, v); touched(); }
            if (r.finished) history_.endMerge();
        }
    }
    sectionTitle("Finish");
    for (const auto& s : t->slots) {
        BF_MaterialType m = design_.slots.count(s.name) ? design_.slots[s.name] : s.initial;
        if (finishRow(s.name.c_str(), s.name, m)) { edit(); design_.setSlotMaterial(s.name, m); touched(); }
    }
}

void FurnitureStudio::partPanel(Part& part) {
    const int id = part.id;
    ImGui::Dummy({0, 0});
    std::string name = part.name;
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 72);
    ImGui::PushFont(fonts().semibold, 16);
    if (textField("##name", name)) { edit("name"); part.name = name; touched(); }
    if (ImGui::IsItemDeactivated()) { history_.endMerge(); if (part.name.empty()) part.name = "Part"; }
    ImGui::PopFont();
    ImGui::SameLine();
    if (button("Done", false, {64, 0})) { selected_ = 0; return; }

    int made = 0;
    if (iconButton("copy", Icon::Copy, "Duplicate (" COMMAND "+D)")) { edit(); made = design_.duplicatePart(id); }
    ImGui::SameLine(0, 4);
    if (iconButton("mirror", Icon::Mirror, "Mirror to the other side (M)")) { mirrorSelected(); return; }
    ImGui::SameLine(0, 4);
    if (iconButton("hide", part.hidden ? Icon::EyeOff : Icon::Eye, part.hidden ? "Show" : "Hide")) { edit(); part.hidden = !part.hidden; touched(); }
    ImGui::SameLine(0, 4);
    if (iconButton("remove", Icon::Trash, "Remove (Delete)")) { edit(); design_.removePart(id); selected_ = 0; touched(); return; }
    if (made) { selected_ = made; touched(); return; }   // `part` may have moved in memory

    float third = (ImGui::GetContentRegionAvail().x - 12) / 3;
    auto apply = [&](FieldResult r, const char* key, auto change) {
        if (r.changed) { edit(key); change(); touched(); }
        if (r.finished) history_.endMerge();
    };
    auto triple = [&](const char* title, const char* const (&letters)[3], Vec3& v, bool angle, double least) {
        sectionTitle(title);
        for (int i = 0; i < 3; ++i) {
            if (i) ImGui::SameLine(0, 6);
            ImGui::PushID(title);
            ImGui::PushID(i);
            double x = v[i];
            FieldResult r = angle ? angleField("##v", letters[i], x, third) : lengthField("##v", letters[i], x, inches_, third);
            apply(r, title, [&] { v[i] = std::clamp(x, least, 1000.0); });
            ImGui::PopID();
            ImGui::PopID();
        }
    };
    triple("Size", {"W", "H", "D"}, part.size, false, .2);
    triple("Position", {"X", "Y", "Z"}, part.position, false, -1000);
    triple("Rotation", {"X", "Y", "Z"}, part.rotation, true, -1000);
    if (button("Set on the floor", false, {-1, 34})) {
        edit();
        part.position.y -= design_.partBounds(part).min.y;
        touched();
    }

    sectionTitle("Shape");
    int shape = static_cast<int>(part.shape);
    if (segmented("shape", {"Block", "Round", "Cushion"}, shape)) { edit(); part.shape = static_cast<PartShape>(shape); touched(); }
    ImGui::Dummy({0, 2});
    double thin = std::min({part.size.x, part.size.y, part.size.z}) / 2;
    if (part.shape != PartShape::Cushion) {
        double v = std::min(part.edge, thin);
        apply(lengthSlider("Edge rounding", v, 0, std::max(.2, std::min(thin, 10.0)), inches_), "edge", [&] { part.edge = v; });
    }
    if (part.shape != PartShape::Round) {
        double top = std::min(part.size.x, part.size.z) / 2, v = std::min(part.corner, top);
        apply(lengthSlider("Corner radius", v, 0, std::max(.2, top), inches_), "corner", [&] { part.corner = v; });
    }
    if (part.shape != PartShape::Cushion) {
        double v = part.size.x * part.taper;
        apply(lengthSlider("Width at the bottom", v, part.size.x * .2, part.size.x * 2, inches_), "taper", [&] { part.taper = std::clamp(v / part.size.x, .1, 3.0); });
    }

    sectionTitle("Finish");
    BF_MaterialType m = part.material;
    if (finishRow("part", "This part", m)) { edit(); part.material = m; touched(); }
    if (!part.slot.empty() && design_.slots.count(part.slot)) {
        std::string label = "Use on all of \"" + part.slot + "\"";
        bool differs = false;
        for (const Part& p : design_.parts) differs |= p.slot == part.slot && p.material != part.material;
        if (differs && button(label.c_str(), false, {-1, 34})) { edit(); design_.setSlotMaterial(part.slot, part.material); touched(); }
    }
}

void FurnitureStudio::topBar(const Host& host, float width) {
    ImGui::SetCursorPos({12, 13});
    if (iconButton("editor", Icon::Back, "Back to the editor")) open_ = false;
    ImGui::SameLine(0, 4);
    if (button("Designs", false, {0, 34})) leave([this] { screen_ = Screen::Start; scanned_ = false; });
    ImGui::SameLine(0, 14);
    ImGui::SetNextItemWidth(std::clamp(width * .2f, 150.f, 280.f));
    ImGui::PushFont(fonts().semibold, 16);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(255, 255, 255, 0));
    std::string name = design_.name;
    if (textField("##design", name)) { edit("title"); design_.name = name; unsaved_ = true; lastEdit_ = ImGui::GetTime(); }
    if (ImGui::IsItemDeactivated()) { history_.endMerge(); if (design_.name.empty()) design_.name = "Untitled"; }
    tooltip("Rename");
    ImGui::PopStyleColor();
    ImGui::PopFont();
    ImGui::SameLine(0, 10);
    if (iconButton("undo", Icon::Undo, "Undo (" COMMAND "+Z)", false, history_.canUndo())) { history_.undo(design_); touched(); }
    ImGui::SameLine(0, 2);
    if (iconButton("redo", Icon::Redo, "Redo (" COMMAND "+Shift+Z)", false, history_.canRedo())) { history_.redo(design_); touched(); }

    bool canPlace = host.addToScene || host.placeInRoom;
    float right = 92 + 8 + 74 + 8 + 86 + (canPlace ? 8 + 124 : 0) + 14;
    ImGui::SameLine();
    ImGui::SetCursorPos({std::max(ImGui::GetCursorPosX(), width - right), 13});
    int unit = inches_;
    ImGui::BeginChild("units", {92, 34});
    if (segmented("unit", {"cm", "inch"}, unit)) inches_ = unit != 0;
    ImGui::EndChild();
    ImGui::SameLine(0, 8);
    ImGui::BeginDisabled(design_.parts.empty());
    if (button(unsaved_ || path_.empty() ? "Save" : "Saved", false, {74, 34})) save();
    tooltip(path_.empty() ? "Save (" COMMAND "+S)" : path_.string().c_str());
    ImGui::SameLine(0, 8);
    if (button("Export", false, {86, 34})) ImGui::OpenPopup("export");
    const ImVec2 underExport(ImGui::GetItemRectMax().x, ImGui::GetItemRectMax().y + 6);
    ImVec2 underPlace = underExport;
    if (canPlace) {
        ImGui::SameLine(0, 8);
        if (button("Use in game", true, {124, 34})) ImGui::OpenPopup("place");
        underPlace = {ImGui::GetItemRectMax().x, ImGui::GetItemRectMax().y + 6};
    }
    ImGui::EndDisabled();

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8, 8));
    auto item = [&](const char* title, const char* detail) {
        ImGui::PushID(title);
        ImVec2 p = ImGui::GetCursorScreenPos();
        bool hit = ImGui::InvisibleButton("item", {270, 48});
        ImDrawList* d = ImGui::GetWindowDrawList();
        if (ImGui::IsItemHovered() || ImGui::IsItemFocused()) d->AddRectFilled(p, {p.x + 270, p.y + 48}, IM_COL32(243, 244, 247, 255), 7);
        d->AddText(fonts().semibold, 14.5f, {p.x + 12, p.y + 7}, Ink::text, title);
        d->AddText(fonts().regular, 13, {p.x + 12, p.y + 26}, Ink::muted, detail);
        if (hit) ImGui::CloseCurrentPopup();
        ImGui::PopID();
        return hit;
    };
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 2));
    ImGui::SetNextWindowPos(underExport, ImGuiCond_Always, {1, 0});
    if (ImGui::BeginPopup("export")) {
        auto write = [&](const char* ext, auto fn) {
            fs::path p = exportPath(ext);
            bool ok = fn(p.string());
            toastMessage(ok ? "Exported to " + p.string() : "Could not write " + p.string(), !ok);
        };
        if (item("Build sheet", "Drawings and cut list to print")) write("-build-sheet.html", [&](const std::string& p) { return exportBuildSheet(design_, p, inches_); });
        if (item("Cut list", "Spreadsheet of every part (.csv)")) write("-cut-list.csv", [&](const std::string& p) { return exportCutListCsv(design_, p); });
        if (item("3D model", "With finishes, for games and web (.glb)")) write(".glb", [&](const std::string& p) { return exportGlb(design_, p); });
        if (item("3D print", "Solid shape in millimetres (.stl)")) write(".stl", [&](const std::string& p) { return exportStl(design_, p); });
        if (item("OBJ model", "For other 3D programs (.obj)")) write(".obj", [&](const std::string& p) { return exportObj(design_, p); });
        ImGui::EndPopup();
    }
    ImGui::SetNextWindowPos(underPlace, ImGuiCond_Always, {1, 0});
    if (ImGui::BeginPopup("place")) {
        if (host.addToScene) {
            if (item("Put in the scene", "Adds it, or updates it if it is there")) sendToScene(host, false);
            if (item("Add another copy", "One more in the same scene")) sendToScene(host, true);
        }
        if (host.placeInRoom && item("Put in the room plan", "Checks walkways and collisions")) {
            std::string said = host.placeInRoom(designToJson(design_));
            toastMessage(said.empty() ? "The room plan could not take this design" : said, said.empty());
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar(2);
}

void FurnitureStudio::keyboard() {
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel)) return;
    bool command = io.KeyCtrl;     // ImGui already maps Cmd to this on a Mac
    auto key = [](ImGuiKey k) { return ImGui::IsKeyPressed(k, false); };
    if (command) {
        if (key(ImGuiKey_Z)) { if (io.KeyShift ? history_.redo(design_) : history_.undo(design_)) touched(); }
        if (key(ImGuiKey_Y) && history_.redo(design_)) touched();
        if (key(ImGuiKey_S) && !design_.parts.empty()) save();
        if (key(ImGuiKey_D) && selected_) { edit(); selected_ = design_.duplicatePart(selected_); touched(); }
        return;
    }
    if (key(ImGuiKey_F)) frameView();
    if (key(ImGuiKey_Escape)) selected_ = 0;
    Part* part = design_.find(selected_);
    if (!part || drag_.kind != DragKind::None) return;
    if (key(ImGuiKey_W)) tool_ = Tool::Move;
    if (key(ImGuiKey_E)) tool_ = Tool::Rotate;
    if (key(ImGuiKey_R)) tool_ = Tool::Resize;
    if (key(ImGuiKey_M)) { mirrorSelected(); return; }
    if (key(ImGuiKey_Delete) || key(ImGuiKey_Backspace)) { edit(); design_.removePart(selected_); touched(); }
}

void FurnitureStudio::mirrorSelected() {
    FurnitureDesign before = design_;
    int made = design_.mirrorPart(selected_);
    if (!made) return toastMessage("This part sits in the middle, so it is its own mirror image");
    history_.record(before);
    selected_ = made;
    touched();
}

// ---- Screens -------------------------------------------------------------

void FurnitureStudio::startScreen() {
    if (!scanned_) scanFolder();
    bool drew = false;                       // one thumbnail a frame keeps the window responsive
    ImVec2 all = ImGui::GetContentRegionAvail();
    ImGui::SetCursorPos({12, 13});
    if (iconButton("editor", Icon::Back, "Back to the editor")) open_ = false;
    ImGui::SetCursorPos({0, 56});
    ImGui::BeginChild("start", {all.x, all.y - 56});
    float w = std::min(1180.f, all.x - 80), x = std::floor((all.x - w) / 2);
    int columns = std::max(2, static_cast<int>(w / 218));
    const float gap = 18;
    float card = std::floor((w - gap * static_cast<float>(columns - 1)) / static_cast<float>(columns)), pictureH = std::floor(card * .74f);

    ImGui::SetCursorPos({x, 6});
    ImGui::BeginGroup();
    text("What are you making?", Ink::text, 34, true);
    text("Pick a starting point. Every size, part and finish can change.", Ink::muted, 16);
    ImGui::EndGroup();
    ImGui::SetCursorPos({x + w - 168, 18});
    if (button("Start from nothing", true, {168, 40})) newDesign("");

    std::error_code ec;
    static bool recoverable = false;
    if (ImGui::GetFrameCount() % 60 == 1 || ImGui::IsWindowAppearing()) recoverable = fs::exists(folder_ / ".unsaved.bfd.json", ec);
    float y = 104;
    if (recoverable) {
        ImGui::SetCursorPos({x, y});
        ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddRectFilled(p, {p.x + w, p.y + 54}, Ink::accentPale, 10);
        ImGui::SetCursorPos({x + 18, y + 18});
        text("You have unsaved work from last time.");
        ImGui::SetCursorPos({x + w - 216, y + 10});
        if (button("Discard", false, {90, 34})) { fs::remove(folder_ / ".unsaved.bfd.json", ec); recoverable = false; }
        ImGui::SameLine();
        if (button("Continue", true, {104, 34})) { recoverable = false; openDesign(folder_ / ".unsaved.bfd.json"); }
        y += 76;
    }

    int column = 0;
    auto cardAt = [&](const std::string& id, uint32_t thumb, const std::string& name, const std::string& detail) {
        ImGui::PushID(id.c_str());
        ImGui::SetCursorPos({x + static_cast<float>(column) * (card + gap), y});
        ImVec2 p = ImGui::GetCursorScreenPos();
        float h = pictureH + 52;
        bool hit = ImGui::InvisibleButton("card", {card, h});
        bool hover = ImGui::IsItemHovered() || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible);
        ImDrawList* d = ImGui::GetWindowDrawList();
        ImVec2 q(p.x + card, p.y + pictureH);
        d->AddRectFilled(p, q, ImGui::ColorConvertFloat4ToU32({kCanvas.r, kCanvas.g, kCanvas.b, 1}), 14);
        if (thumb) d->AddImageRounded(image(thumb), p, q, {0, 1}, {1, 0}, IM_COL32_WHITE, 14);
        if (hover) d->AddRect({p.x - 1, p.y - 1}, {q.x + 1, q.y + 1}, Ink::accent, 15, 2.5f);
        d->PushClipRect(p, {p.x + card, p.y + h}, true);
        d->AddText(fonts().semibold, 15.5f, {p.x + 3, q.y + 9}, hover ? Ink::accentDark : Ink::text, name.c_str());
        d->AddText(fonts().regular, 13.5f, {p.x + 3, q.y + 29}, Ink::muted, detail.c_str(), nullptr, 0);
        d->PopClipRect();
        ImGui::PopID();
        if (++column == columns) { column = 0; y += h + 14; }
        return hit;
    };
    auto heading = [&](const char* s) {
        if (column) { column = 0; y += pictureH + 52 + 14; }
        ImGui::SetCursorPos({x, y + 6});
        text(s, Ink::text, 18, true);
        y += 40;
    };
    auto thumbnail = [&](uint32_t& t, const FurnitureDesign& d) {
        if (t || drew || !renderOk_) return;
        float s = ImGui::GetIO().DisplayFramebufferScale.x;
        t = renderer_.thumbnail(d, static_cast<int>(card * s), static_cast<int>(pictureH * s), kCanvas);
        renderOk_ = t != 0;
        drew = true;
    };

    fs::path chosen;
    if (!saved_.empty()) {
        heading("Your designs");
        for (auto& s : saved_) {
            thumbnail(s.thumb, s.design);
            Vec3 z = s.design.bounds().size();
            char dims[80];
            if (inches_) std::snprintf(dims, sizeof dims, "%.0f x %.0f x %.0f in", z.x / 2.54, z.z / 2.54, z.y / 2.54);
            else std::snprintf(dims, sizeof dims, "%.0f x %.0f x %.0f cm", z.x, z.z, z.y);
            if (cardAt(s.path.string(), s.thumb, s.name, dims)) chosen = s.path;
        }
    }
    std::string picked;
    for (const char* category : {"Seating", "Tables", "Bedroom", "Storage"}) {
        heading(category);
        for (const auto& t : furnitureTemplates()) {
            if (t.category != category) continue;
            uint32_t& thumb = thumbs_[t.id];
            if (!thumb && !drew) thumbnail(thumb, FurnitureDesign::fromTemplate(t.id));
            if (cardAt(t.id, thumb, t.name, t.blurb)) picked = t.id;
        }
    }
    if (column) y += pictureH + 52 + 14;
    ImGui::SetCursorPos({x, y + 20});
    ImGui::Dummy({w, 10});
    ImGui::EndChild();
    if (!chosen.empty()) openDesign(chosen);
    else if (!picked.empty()) newDesign(picked);
}

void FurnitureStudio::workspace(const Host& host) {
    ImVec2 at = ImGui::GetWindowPos(), all = ImGui::GetWindowSize();
    keyboard();
    float left = all.x < 1000 ? 200 : kLeft, right = all.x < 1000 ? 280 : kRight;
    ImDrawList* d = ImGui::GetWindowDrawList();
    viewport({at.x + left, at.y + kTop}, {all.x - left - right, all.y - kTop});
    d->AddRectFilled(at, {at.x + all.x, at.y + kTop}, Ink::panel);
    d->AddRectFilled({at.x, at.y + kTop}, {at.x + left, at.y + all.y}, Ink::panel);
    d->AddRectFilled({at.x + all.x - right, at.y + kTop}, {at.x + all.x, at.y + all.y}, Ink::panel);
    d->AddLine({at.x, at.y + kTop}, {at.x + all.x, at.y + kTop}, Ink::line);
    d->AddLine({at.x + left, at.y + kTop}, {at.x + left, at.y + all.y}, Ink::line);
    d->AddLine({at.x + all.x - right, at.y + kTop}, {at.x + all.x - right, at.y + all.y}, Ink::line);

    ImGui::SetCursorPos({0, 0});
    ImGui::BeginChild("top", {all.x, kTop - 1}, 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    topBar(host, all.x);
    ImGui::EndChild();
    ImGui::SetCursorPos({16, kTop + 10});
    ImGui::BeginChild("parts", {left - 26, all.y - kTop - 10});
    partsPanel();
    ImGui::EndChild();
    ImGui::SetCursorPos({all.x - right + 18, kTop + 16});
    ImGui::BeginChild("side", {right - 26, all.y - kTop - 16});
    ImGui::BeginChild("inner", {ImGui::GetContentRegionAvail().x - 10, 0}, ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_NoScrollWithMouse);
    if (Part* p = design_.find(selected_)) {
        ImGui::PushID(p->id);
        partPanel(*p);
        ImGui::PopID();
    } else designPanel();
    ImGui::Dummy({0, 20});
    ImGui::EndChild();
    ImGui::EndChild();

    // A spare copy a moment after the last edit, in case the editor closes
    if (lastEdit_ > 0 && ImGui::GetTime() - lastEdit_ > 1.5 && drag_.kind == DragKind::None) {
        lastEdit_ = -1;
        std::error_code ec;
        fs::create_directories(folder_, ec);
        saveDesign(design_, (folder_ / ".unsaved.bfd.json").string());
    }
}

void FurnitureStudio::leaveDialog() {
    if (askLeave_) { ImGui::OpenPopup("Save changes"); askLeave_ = false; }
    ImVec2 c = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(c, ImGuiCond_Always, {.5f, .5f});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(24, 20));
    if (ImGui::BeginPopupModal("Save changes", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove)) {
        text(("Save your changes to " + design_.name + "?").c_str(), Ink::text, 18, true);
        text("They will be lost if you don't.", Ink::muted, 15);
        ImGui::Dummy({0, 8});
        auto finish = [&] {
            std::error_code ec;
            fs::remove(folder_ / ".unsaved.bfd.json", ec);
            unsaved_ = false;
            lastEdit_ = -1;
            ImGui::CloseCurrentPopup();
            if (afterLeave_) afterLeave_();
        };
        if (button("Save", true, {90, 36}) && save()) finish();
        ImGui::SameLine();
        if (button("Don't save", false, {110, 36})) finish();
        ImGui::SameLine();
        if (button("Cancel", false, {90, 36}) || ImGui::IsKeyPressed(ImGuiKey_Escape)) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
}

void FurnitureStudio::drawToast() {
    if (ImGui::GetTime() > toastUntil_) return;
    ImVec2 c = ImGui::GetMainViewport()->GetCenter(), s = ImGui::GetMainViewport()->Size;
    ImDrawList* d = ImGui::GetForegroundDrawList();
    float limit = std::min(620.f, s.x - 80);
    ImVec2 t = fonts().regular->CalcTextSizeA(14.5f, FLT_MAX, limit, toast_.c_str());
    ImVec2 p(c.x - t.x / 2, ImGui::GetMainViewport()->Pos.y + kTop + 18);
    d->AddRectFilled({p.x - 18, p.y - 10}, {p.x + t.x + 18, p.y + t.y + 10}, toastProblem_ ? IM_COL32(150, 60, 10, 255) : Ink::text, 10);
    d->AddText(fonts().regular, 14.5f, p, IM_COL32_WHITE, toast_.c_str(), nullptr, limit);
}

void FurnitureStudio::draw(const Host& host) {
    if (!open_) return;
    pushTheme();
    const ImGuiViewport* v = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(v->Pos);
    ImGui::SetNextWindowSize(v->Size);
    ImGui::SetNextWindowViewport(v->ID);
    ImGui::Begin("Furniture Studio", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
    if (screen_ == Screen::Start) startScreen();
    else workspace(host);
    leaveDialog();
    ImGui::End();
    drawToast();
    popTheme();
}

} // namespace BriansFurnishings::Studio
