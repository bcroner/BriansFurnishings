#include "FurnitureDesign.hpp"
#include "Materials.hpp"
#include <algorithm>
#include <cmath>

namespace BriansFurnishings {
namespace {

constexpr double kPi = 3.14159265358979323846;

// One closed outline, seen from above, with a normal and a distance along the edge per point.
struct OutlinePoint { double x, z, nx, nz, s; };

std::vector<OutlinePoint> roundedRect(double a, double b, double r, int cornerSegments) {
    std::vector<OutlinePoint> pts;
    static const double sx[4] = {1, -1, -1, 1}, sz[4] = {1, 1, -1, -1};
    for (int c = 0; c < 4; ++c)
        for (int i = 0; i <= cornerSegments; ++i) {
            double t = (c + static_cast<double>(i) / cornerSegments) * kPi / 2;
            double nx = std::cos(t), nz = std::sin(t);
            pts.push_back({sx[c] * (a - r) + r * nx, sz[c] * (b - r) + r * nz, nx, nz, 0});
        }
    return pts;
}

std::vector<OutlinePoint> ellipse(double a, double b, int segments) {
    std::vector<OutlinePoint> pts;
    for (int i = 0; i < segments; ++i) {
        double t = 2 * kPi * i / segments, c = std::cos(t), s = std::sin(t);
        double l = std::hypot(c / a, s / b);
        pts.push_back({a * c, b * s, c / a / l, s / b / l, 0});
    }
    return pts;
}

struct Ring { double y, inset, scale, radial, up; };

} // namespace

// Every part is one outline swept from bottom to top: the ends round over by
// `edge`, the sides narrow by `taper`, and a cushion's faces swell outwards.
void appendPartMesh(const Part& part, DesignMesh& mesh) {
    const double a = std::max(.05, part.size.x * .5), b = std::max(.05, part.size.z * .5);
    const double h = std::max(.05, part.size.y);
    const bool cushion = part.shape == PartShape::Cushion, round = part.shape == PartShape::Round;
    const double crown = cushion ? h * .16 : 0;
    const double half = h * .5 - crown;
    double edge = cushion ? half * .92 : part.edge;
    edge = std::clamp(edge, 0.0, std::min(half, std::min(a, b)) * .98);
    double corner = std::clamp(std::max(part.corner, edge), 0.0, std::min(a, b) * .999);
    const double taper = std::clamp(part.taper, .1, 3.0);
    const int cornerSegments = corner < .05 ? 1 : corner < 1 ? 3 : corner < 5 ? 6 : 12;
    const int roundSegments = std::max(a, b) < 3 ? 24 : std::max(a, b) < 15 ? 40 : 72;

    auto outline = [&](double inset, double scale) {
        double ra = std::max(1e-4, a * scale - inset), rb = std::max(1e-4, b * scale - inset);
        if (round) return ellipse(ra, rb, roundSegments);
        double r = std::clamp(corner * scale - inset, 0.0, std::min(ra, rb));
        return roundedRect(ra, rb, r, cornerSegments);
    };

    std::vector<OutlinePoint> base = outline(0, 1);
    base.push_back(base.front());
    double run = 0;
    for (size_t i = 0; i < base.size(); ++i) {
        if (i) run += std::hypot(base[i].x - base[i - 1].x, base[i].z - base[i - 1].z);
        base[i].s = run;
    }

    std::vector<Ring> rings;
    auto scaleAt = [&](double y) { return taper + (1 - taper) * (y + half) / (2 * half); };
    const double slope = -(1 - taper) * (a + b) * .5 / (2 * half);
    const int steps = edge < .01 ? 0 : edge < 1 ? 3 : 7;
    for (int side = -1; side <= 1; side += 2)
        for (int i = 0; i <= steps; ++i) {
            double t = steps ? static_cast<double>(side < 0 ? steps - i : i) / steps * kPi / 2 : 0;
            double y = side * (half - edge + edge * std::sin(t));
            rings.push_back({y, edge * (1 - std::cos(t)), scaleAt(y), std::cos(t), side * std::sin(t) + slope * std::cos(t)});
        }

    const Basis basis = basisFromEuler(part.rotation);
    const bool upright = h >= std::max(part.size.x, part.size.z);
    const bool grainAlongX = part.size.x >= part.size.z;
    // Shift the pattern so two boards of the same wood never show the same figure.
    const uint32_t seed = static_cast<uint32_t>(part.id) * 2654435761u;
    const double du = (seed & 0xFFFF) / 65536.0 * 1.7, dv = (seed >> 16) / 65536.0 * 1.7;
    const uint32_t indexStart = static_cast<uint32_t>(mesh.indices.size());

    auto push = [&](Vec3 p, Vec3 n, double u, double v) {
        double l = length(n);
        n = rotate(basis, l > 1e-9 ? n * (1 / l) : Vec3{0, 1, 0});
        p = part.position + rotate(basis, p);
        mesh.vertices.push_back({static_cast<float>(p.x * .01), static_cast<float>(p.y * .01), static_cast<float>(p.z * .01),
                                 static_cast<float>(n.x), static_cast<float>(n.y), static_cast<float>(n.z),
                                 static_cast<float>(u * .01 + du), static_cast<float>(v * .01 + dv)});
        return static_cast<uint32_t>(mesh.vertices.size() - 1);
    };
    auto triangle = [&](uint32_t i, uint32_t j, uint32_t k) {
        auto P = [&](uint32_t q) { const auto& v = mesh.vertices[q]; return Vec3{v.px, v.py, v.pz}; };
        Vec3 e = P(j) - P(i), f = P(k) - P(i);
        Vec3 g{e.y * f.z - e.z * f.y, e.z * f.x - e.x * f.z, e.x * f.y - e.y * f.x};
        if (length(g) < 1e-12) return;
        const auto &x = mesh.vertices[i], &y = mesh.vertices[j], &z = mesh.vertices[k];
        Vec3 n{double(x.nx) + y.nx + z.nx, double(x.ny) + y.ny + z.ny, double(x.nz) + y.nz + z.nz};
        if (dot(g, n) < 0) std::swap(j, k);
        mesh.indices.insert(mesh.indices.end(), {i, j, k});
    };

    // Sides
    std::vector<uint32_t> previous;
    for (const Ring& ring : rings) {
        auto pts = outline(ring.inset, ring.scale);
        pts.push_back(pts.front());
        std::vector<uint32_t> current;
        for (size_t i = 0; i < pts.size(); ++i) {
            double u = base[i].s, v = ring.y;
            if (!upright) std::swap(u, v);
            current.push_back(push({pts[i].x, ring.y, pts[i].z},
                                   {pts[i].nx * ring.radial, ring.up, pts[i].nz * ring.radial}, u, v));
        }
        for (size_t i = 0; !previous.empty() && i + 1 < pts.size(); ++i) {
            triangle(previous[i], previous[i + 1], current[i]);
            triangle(previous[i + 1], current[i + 1], current[i]);
        }
        previous = std::move(current);
    }

    // End faces, flat or domed
    for (int side = -1; side <= 1; side += 2) {
        const Ring& ring = side < 0 ? rings.front() : rings.back();
        auto pts = outline(ring.inset, ring.scale);
        pts.push_back(pts.front());
        const int domeSteps = cushion ? 6 : 1;
        std::vector<uint32_t> outer;
        for (int k = 0; k <= domeSteps; ++k) {
            double t = 1 - static_cast<double>(k) / domeSteps, rise = (1 - t * t) * (1 - t * t);
            double dip = cushion ? 4 * t * (1 - t * t) * crown : 0;
            std::vector<uint32_t> inner;
            for (const auto& p : pts) {
                double x = p.x * t, z = p.z * t, u = grainAlongX ? z : x, v = grainAlongX ? x : z;
                inner.push_back(push({x, ring.y + side * crown * rise, z}, {dip * p.x / (a * a), double(side), dip * p.z / (b * b)}, u, v));
                if (k == domeSteps) break;
            }
            for (size_t i = 0; k && i + 1 < pts.size(); ++i) {
                uint32_t c0 = inner[std::min(i, inner.size() - 1)], c1 = inner[std::min(i + 1, inner.size() - 1)];
                triangle(outer[i], outer[i + 1], c0);
                if (c0 != c1) triangle(outer[i + 1], c1, c0);
            }
            outer = std::move(inner);
        }
    }
    mesh.ranges.push_back({part.id, part.material, indexStart, static_cast<uint32_t>(mesh.indices.size()) - indexStart});
}

DesignMesh buildDesignMesh(const FurnitureDesign& design) {
    DesignMesh mesh;
    for (const Part& p : design.parts)
        if (!p.hidden) appendPartMesh(p, mesh);
    return mesh;
}

double partVolumeCm3(const Part& part) {
    Part local = part;
    local.position = local.rotation = {};
    DesignMesh mesh;
    appendPartMesh(local, mesh);
    double volume = 0;
    for (size_t i = 0; i < mesh.indices.size(); i += 3) {
        const auto &p = mesh.vertices[mesh.indices[i]], &q = mesh.vertices[mesh.indices[i + 1]], &r = mesh.vertices[mesh.indices[i + 2]];
        volume += (double(p.px) * (double(q.py) * r.pz - double(q.pz) * r.py) +
                   double(p.py) * (double(q.pz) * r.px - double(q.px) * r.pz) +
                   double(p.pz) * (double(q.px) * r.py - double(q.py) * r.px)) / 6;
    }
    return std::abs(volume) * 1e6;
}

} // namespace BriansFurnishings
