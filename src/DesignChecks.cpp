#include "FurnitureDesign.hpp"
#include "Materials.hpp"
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <tuple>

namespace BriansFurnishings {
namespace {

struct P2 { double x, z; };

std::vector<P2> convexHull(std::vector<P2> pts) {
    std::sort(pts.begin(), pts.end(), [](P2 a, P2 b) { return std::tie(a.x, a.z) < std::tie(b.x, b.z); });
    if (pts.size() < 3) return pts;
    auto cross = [](P2 o, P2 a, P2 b) { return (a.x - o.x) * (b.z - o.z) - (a.z - o.z) * (b.x - o.x); };
    std::vector<P2> hull(pts.size() * 2);
    size_t k = 0;
    for (size_t i = 0; i < pts.size(); ++i) {
        while (k >= 2 && cross(hull[k - 2], hull[k - 1], pts[i]) <= 0) --k;
        hull[k++] = pts[i];
    }
    for (size_t i = pts.size() - 1, t = k + 1; i-- > 0;) {
        while (k >= t && cross(hull[k - 2], hull[k - 1], pts[i]) <= 0) --k;
        hull[k++] = pts[i];
    }
    hull.resize(k - 1);
    return hull;
}

// Whether two boxes touch or overlap, allowing a gap of `slack`.
bool touching(const Part& a, const Part& b, double slack) {
    Basis A = basisFromEuler(a.rotation), B = basisFromEuler(b.rotation);
    Vec3 gap = b.position - a.position;
    auto separated = [&](Vec3 axis) {
        double l = length(axis);
        if (l < 1e-6) return false;
        axis = axis * (1 / l);
        double reach = slack;
        for (int i = 0; i < 3; ++i) reach += std::abs(dot(A.axis[i], axis)) * a.size[i] * .5 + std::abs(dot(B.axis[i], axis)) * b.size[i] * .5;
        return std::abs(dot(gap, axis)) > reach;
    };
    for (int i = 0; i < 3; ++i)
        if (separated(A.axis[i]) || separated(B.axis[i])) return false;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            Vec3 u = A.axis[i], v = B.axis[j];
            if (separated({u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x})) return false;
        }
    return true;
}

std::string text(const char* format, double a, double b = 0) {
    char buf[320];
    std::snprintf(buf, sizeof buf, format, a, b);
    return buf;
}

} // namespace

std::vector<DesignCheck> checkDesign(const FurnitureDesign& design) {
    std::vector<DesignCheck> out;
    std::vector<const Part*> parts;
    for (const Part& p : design.parts)
        if (!p.hidden) parts.push_back(&p);
    if (parts.empty()) return {{CheckLevel::Tip, "Nothing here yet", "Add a part, or start from a template.", 0}};

    // Standing on the floor
    double lowest = design.bounds().min.y;
    bool grounded = std::abs(lowest) < .6;
    if (lowest <= -.6) out.push_back({CheckLevel::Problem, "Goes through the floor", text("The lowest point is %.1f cm below the floor.", -lowest), 0});
    else if (!grounded) out.push_back({CheckLevel::Problem, "Floating above the floor", text("The lowest point is %.1f cm off the floor.", lowest), 0});

    // Everything joined together
    std::vector<int> group(parts.size(), -1);
    int groups = 0;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (group[i] >= 0) continue;
        std::vector<size_t> open{i};
        group[i] = groups;
        while (!open.empty()) {
            size_t at = open.back();
            open.pop_back();
            for (size_t j = 0; j < parts.size(); ++j)
                if (group[j] < 0 && touching(*parts[at], *parts[j], .5)) {
                    group[j] = groups;
                    open.push_back(j);
                }
        }
        ++groups;
    }
    if (groups > 1) {
        std::vector<int> tally(static_cast<size_t>(groups));
        for (int g : group) ++tally[static_cast<size_t>(g)];
        int main = static_cast<int>(std::max_element(tally.begin(), tally.end()) - tally.begin());
        int shown = 0;
        for (size_t i = 0; i < parts.size() && shown < 4; ++i)
            if (group[i] != main) {
                out.push_back({CheckLevel::Problem, parts[i]->name + " is not attached", "It does not touch the rest of the piece. Move it until it meets another part.", parts[i]->id});
                ++shown;
            }
    }

    // Tall storage belongs against a wall, where an anchor does the steadying.
    const std::string& t = design.templateId;
    const bool anchored = (t == "dresser" || t == "bookcase" || t == "wardrobe") && design.param("height") >= 68;

    // Balance: the centre of mass against the outline of the feet
    if (grounded) {
        DesignMesh mesh = buildDesignMesh(design);
        std::vector<P2> feet;
        for (const auto& v : mesh.vertices)
            if (v.py * 100 - lowest < .8) feet.push_back({v.px * 100.0, v.pz * 100.0});
        Vec3 mass{};
        double total = 0;
        for (const Part* p : parts) {
            double kg = partVolumeCm3(*p) * 1e-6 * materialInfo(p->material).densityKgM3;
            mass = mass + p->position * kg;
            total += kg;
        }
        mass = mass * (1 / std::max(total, 1e-9));
        auto hull = convexHull(feet);
        double margin = hull.size() < 3 ? 0 : 1e9;
        for (size_t i = 0; hull.size() >= 3 && i < hull.size(); ++i) {
            P2 a = hull[i], b = hull[(i + 1) % hull.size()];
            double ex = b.x - a.x, ez = b.z - a.z, l = std::hypot(ex, ez);
            if (l > 1e-6) margin = std::min(margin, (ex * (mass.z - a.z) - ez * (mass.x - a.x)) / l);
        }
        double tilt = std::atan2(margin, std::max(1.0, mass.y)) * 57.29578;
        if (margin <= 0) out.push_back({CheckLevel::Problem, "It would fall over", "The weight sits outside its feet. Widen the base or move the heavy parts inwards.", 0});
        else if (tilt < 8 && anchored) out.push_back({CheckLevel::Tip, "Fix it to the wall", text("On its own it tips over at %.0f degrees, and sooner when climbed or with drawers open. Plan for wall anchors.", tilt), 0});
        else if (tilt < 8) out.push_back({CheckLevel::Problem, "Easy to tip", text("It tips over at %.0f degrees. Widen the base or lower the heavy parts.", tilt), 0});
        else out.push_back({CheckLevel::Good, "Stands steady", text("Tips only past %.0f degrees, empty.", tilt), 0});
    }

    // Shelf sag under a row of books: 5 q L^4 / 384 E I
    double worst = 0;
    const Part* worstShelf = nullptr;
    for (const Part* p : parts) {
        double E = materialInfo(p->material).stiffnessGPa * 1e9;
        if (p->role != PartRole::Shelf || E <= 0) continue;
        double L = p->size.x * .01, t = p->size.y * .01, w = p->size.z * .01, I = w * t * t * t / 12;
        double sag = 5 * (35 * 9.81) * std::pow(L, 4) / (384 * E * I) * 1000;
        double ratio = sag / (L * 1000 / 400);
        if (ratio > worst) { worst = ratio; worstShelf = p; }
    }
    if (worstShelf) {
        double sag = worst * worstShelf->size.x / 40;
        if (worst > 1) {
            double need = std::ceil(worstShelf->size.y * std::cbrt(worst) * 10) / 10;
            out.push_back({CheckLevel::Problem, "Shelves will sag", text("About %.1f mm when full of books. Use %.1f cm boards, or add a column.", sag, need), worstShelf->id});
        } else out.push_back({CheckLevel::Good, "Shelves stay flat", text("At most %.1f mm of sag when full of books.", sag), 0});
    }

    // Comfortable sizes, only where the template tells us what the piece is
    auto range = [&](const char* what, double value, double lo, double hi) {
        if (value < lo) out.push_back({CheckLevel::Tip, std::string(what) + " is low", text("Most people are comfortable between %.0f and %.0f cm.", lo, hi), 0});
        else if (value > hi) out.push_back({CheckLevel::Tip, std::string(what) + " is high", text("Most people are comfortable between %.0f and %.0f cm.", lo, hi), 0});
        else out.push_back({CheckLevel::Good, std::string(what) + " is comfortable", text("Within the usual %.0f to %.0f cm.", lo, hi), 0});
    };
    if (t == "dining-table" || t == "round-table") {
        range("Table height", design.param("height"), 71, 77);
        double knees = design.param("height") - design.param("top") - (t == "dining-table" && design.param("apron") > .5 ? design.param("apronHeight") : 0);
        if (knees < 61) out.push_back({CheckLevel::Tip, "Little room for knees", text("%.0f cm under the table; allow at least 61.", knees), 0});
    }
    if (t == "desk") range("Desk height", design.param("height"), 71, 76);
    if (t == "dining-chair") range("Seat height", design.param("seatHeight"), 42, 48);
    if (t == "sofa" || t == "armchair") range("Seat height", design.param("seatHeight"), 40, 48);
    if (t == "bench") range("Seat height", design.param("height"), 42, 48);
    if (t == "bar-stool" && design.param("height") > 50) {
        double h = design.param("height");
        out.push_back({CheckLevel::Good, "Counter height", text("Suits a counter about %.0f to %.0f cm high.", h + 24, h + 30), 0});
    }
    if (anchored && std::none_of(out.begin(), out.end(), [](const DesignCheck& c) { return c.title == "Fix it to the wall"; }))
        out.push_back({CheckLevel::Tip, "Fix it to the wall", "A tall piece can tip when loaded, climbed or with drawers open. Plan for wall anchors.", 0});

    std::stable_sort(out.begin(), out.end(), [](const DesignCheck& a, const DesignCheck& b) { return a.level > b.level; });
    return out;
}

std::string sharedName(const std::string& a, const std::string& b) {
    if (a == b) return a;
    auto words = [](std::string t) {
        std::vector<std::string> w;
        t[0] = static_cast<char>(std::tolower(static_cast<unsigned char>(t[0])));
        size_t at = 0;
        while (at <= t.size()) {
            size_t sp = std::min(t.find(' ', at), t.size());
            w.push_back(t.substr(at, sp - at));
            at = sp + 1;
        }
        return w;
    };
    if (a.empty() || b.empty()) return "";
    auto x = words(a), y = words(b);
    std::string out;
    while (!x.empty() && !y.empty() && x.back() == y.back()) {
        out = out.empty() ? x.back() : x.back() + " " + out;
        x.pop_back();
        y.pop_back();
    }
    if (!out.empty()) out[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(out[0])));
    return out;
}

std::vector<CutListRow> cutList(const FurnitureDesign& design) {
    std::vector<CutListRow> rows;
    for (const Part& p : design.parts) {
        if (p.hidden) continue;
        std::array<double, 3> s{p.size.x, p.size.y, p.size.z};
        std::sort(s.begin(), s.end());
        double kg = partVolumeCm3(p) * 1e-6 * materialInfo(p.material).densityKgM3;
        const char* material = materialInfo(p.material).name;
        auto same = std::find_if(rows.begin(), rows.end(), [&](const CutListRow& r) {
            return r.material == material && std::abs(r.lengthCm - s[2]) < .05 && std::abs(r.widthCm - s[1]) < .05 &&
                   std::abs(r.thicknessCm - s[0]) < .05 && !sharedName(r.name, p.name).empty();
        });
        if (same == rows.end()) {
            rows.push_back({p.name, material, 1, s[2], s[1], s[0], kg});
        } else {
            same->name = sharedName(same->name, p.name);
            same->weightKg += kg;
            ++same->quantity;
        }
    }
    std::stable_sort(rows.begin(), rows.end(), [](const CutListRow& a, const CutListRow& b) { return std::tie(a.material, b.lengthCm) < std::tie(b.material, a.lengthCm); });
    return rows;
}

} // namespace BriansFurnishings
