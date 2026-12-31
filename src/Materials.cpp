#include "Materials.hpp"
#include <algorithm>
#include <cmath>

namespace BriansFurnishings {
namespace {

using F = MaterialFamily;
using P = SurfacePattern;

const std::vector<MaterialInfo> kCatalog = {
    {BF_MAT_SOLID_WALNUT,     "walnut",       "Solid Walnut",        F::Wood,     {.45f,.30f,.20f}, {.27f,.165f,.105f}, .52f, 0, 1,    610, 11.6f, P::WoodGrain, 70},
    {BF_MAT_BRUSHED_ALUMINUM, "aluminum",     "Brushed Aluminum",    F::Metal,    {.80f,.81f,.83f}, {.70f,.71f,.73f},   .34f, 1, 1,   2700, 69,    P::Brushed,   30},
    {BF_MAT_VITREOUS_CHINA,   "china",        "Vitreous China",      F::Ceramic,  {.95f,.95f,.94f}, {.95f,.95f,.94f},   .12f, 0, 1,   2400, 0,     P::Plain,     50},
    {BF_MAT_BRUSHED_BRASS,    "brass",        "Brushed Brass",       F::Metal,    {.84f,.69f,.41f}, {.75f,.59f,.32f},   .30f, 1, 1,   8500, 100,   P::Brushed,   30},
    {BF_MAT_STAINLESS_STEEL,  "stainless",    "316 Stainless Steel", F::Metal,    {.75f,.75f,.75f}, {.66f,.66f,.67f},   .28f, 1, 1,   8000, 193,   P::Brushed,   30},
    {BF_MAT_TEMPERED_GLASS,   "glass",        "Tempered Glass",      F::Glass,    {.80f,.90f,.88f}, {.80f,.90f,.88f},   .04f, 0, .24f, 2500, 70,   P::Plain,     50},
    {BF_MAT_CARBON_FIBER,     "carbon",       "Carbon Fiber",        F::Metal,    {.17f,.18f,.19f}, {.08f,.085f,.09f},  .28f, .3f, 1, 1600, 70,    P::Twill,     6},
    {BF_MAT_FLOOR,            "floor",        "Floor",               F::Building, {.74f,.66f,.55f}, {.62f,.53f,.42f},   .60f, 0, 1,    700, 11,    P::WoodGrain, 90},
    {BF_MAT_WALL,             "wall",         "Wall",                F::Building, {.93f,.92f,.89f}, {.93f,.92f,.89f},   .90f, 0, 1,    800, 0,     P::Plain,     50},
    {BF_MAT_CHROME_HARDWARE,  "chrome",       "Chrome Hardware",     F::Metal,    {.90f,.91f,.92f}, {.90f,.91f,.92f},   .08f, 1, 1,   7800, 200,   P::Plain,     30},
    {BF_MAT_WHITE_OAK,        "white-oak",    "White Oak",           F::Wood,     {.80f,.67f,.50f}, {.65f,.50f,.34f},   .55f, 0, 1,    750, 12.3f, P::WoodGrain, 70},
    {BF_MAT_CHERRY,           "cherry",       "Cherry",              F::Wood,     {.70f,.42f,.27f}, {.55f,.30f,.18f},   .48f, 0, 1,    560, 10.3f, P::WoodGrain, 75},
    {BF_MAT_MAPLE,            "maple",        "Hard Maple",          F::Wood,     {.90f,.79f,.64f}, {.80f,.66f,.49f},   .50f, 0, 1,    705, 12.6f, P::WoodGrain, 80},
    {BF_MAT_EBONIZED_ASH,     "ebonized-ash", "Ebonized Ash",        F::Wood,     {.145f,.13f,.12f}, {.075f,.07f,.065f}, .55f, 0, 1,   675, 12.0f, P::WoodGrain, 60},
    {BF_MAT_TEAK,             "teak",         "Teak",                F::Wood,     {.66f,.45f,.27f}, {.49f,.31f,.17f},   .50f, 0, 1,    655, 12.3f, P::WoodGrain, 65},
    {BF_MAT_BIRCH_PLYWOOD,    "birch-ply",    "Birch Plywood",       F::Wood,     {.89f,.80f,.65f}, {.82f,.71f,.54f},   .60f, 0, 1,    680, 9.0f,  P::WoodGrain, 95},
    {BF_MAT_PAINT_WHITE,      "paint-white",  "Painted Chalk White", F::Paint,    {.93f,.92f,.89f}, {.93f,.92f,.89f},   .45f, 0, 1,    730, 3.5f,  P::Plain,     50},
    {BF_MAT_PAINT_SAGE,       "paint-sage",   "Painted Sage",        F::Paint,    {.56f,.62f,.52f}, {.56f,.62f,.52f},   .45f, 0, 1,    730, 3.5f,  P::Plain,     50},
    {BF_MAT_PAINT_NAVY,       "paint-navy",   "Painted Navy",        F::Paint,    {.13f,.20f,.31f}, {.13f,.20f,.31f},   .42f, 0, 1,    730, 3.5f,  P::Plain,     50},
    {BF_MAT_PAINT_CLAY,       "paint-clay",   "Painted Clay",        F::Paint,    {.74f,.43f,.33f}, {.74f,.43f,.33f},   .45f, 0, 1,    730, 3.5f,  P::Plain,     50},
    {BF_MAT_BLACK_STEEL,      "black-steel",  "Matte Black Steel",   F::Metal,    {.10f,.10f,.105f}, {.10f,.10f,.105f}, .50f, .5f, 1, 7850, 200,   P::Plain,     50},
    {BF_MAT_CARRARA,          "carrara",      "Carrara Marble",      F::Stone,    {.93f,.93f,.92f}, {.60f,.62f,.65f},   .16f, 0, 1,   2700, 50,    P::Marble,    110},
    {BF_MAT_NERO_MARBLE,      "nero",         "Nero Marble",         F::Stone,    {.085f,.085f,.09f}, {.72f,.70f,.66f}, .14f, 0, 1,   2700, 50,    P::Marble,    120},
    {BF_MAT_TRAVERTINE,       "travertine",   "Travertine",          F::Stone,    {.86f,.78f,.67f}, {.74f,.63f,.50f},   .42f, 0, 1,   2500, 40,    P::Travertine, 90},
    {BF_MAT_LINEN_OAT,        "linen-oat",    "Oat Linen",           F::Fabric,   {.83f,.77f,.67f}, {.69f,.62f,.51f},   .95f, 0, 1,     60, 0,     P::Weave,     9},
    {BF_MAT_BOUCLE_IVORY,     "boucle-ivory", "Ivory Boucle",        F::Fabric,   {.93f,.90f,.84f}, {.74f,.69f,.61f},   .98f, 0, 1,     60, 0,     P::Boucle,    16},
    {BF_MAT_WOOL_CHARCOAL,    "wool-charcoal", "Charcoal Wool",      F::Fabric,   {.30f,.31f,.33f}, {.17f,.18f,.19f},   .95f, 0, 1,     60, 0,     P::Weave,     11},
    {BF_MAT_VELVET_FOREST,    "velvet-forest", "Forest Velvet",      F::Fabric,   {.13f,.29f,.23f}, {.08f,.20f,.155f},  .80f, 0, 1,     60, 0,     P::Velvet,    40},
    {BF_MAT_VELVET_RUST,      "velvet-rust",  "Rust Velvet",         F::Fabric,   {.67f,.32f,.17f}, {.52f,.22f,.11f},   .80f, 0, 1,     60, 0,     P::Velvet,    40},
    {BF_MAT_LEATHER_COGNAC,   "leather-cognac", "Cognac Leather",    F::Leather,  {.62f,.34f,.18f}, {.46f,.23f,.115f},  .42f, 0, 1,     80, 0,     P::Pebbled,   14},
    {BF_MAT_LEATHER_BLACK,    "leather-black", "Black Leather",      F::Leather,  {.12f,.115f,.11f}, {.07f,.068f,.066f}, .38f, 0, 1,    80, 0,     P::Pebbled,   14},
    {BF_MAT_SMOKED_GLASS,     "smoked-glass", "Smoked Glass",        F::Glass,    {.22f,.21f,.20f}, {.22f,.21f,.20f},   .05f, 0, .55f, 2500, 70,   P::Plain,     50},
};

uint32_t hash2(int x, int y, uint32_t seed) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
double rnd(int x, int y, uint32_t seed) { return (hash2(x, y, seed) & 0xFFFFFF) / 16777215.0; }
int wrap(int v, int n) { return ((v % n) + n) % n; }

// Value noise that repeats every (px, py) lattice cells, so textures tile.
double noise(double u, double v, int px, int py, uint32_t seed) {
    double x = u * px, y = v * py;
    int xi = static_cast<int>(std::floor(x)), yi = static_cast<int>(std::floor(y));
    double fx = x - xi, fy = y - yi;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    auto at = [&](int a, int b) { return rnd(wrap(xi + a, px), wrap(yi + b, py), seed); };
    double top = at(0, 0) + (at(1, 0) - at(0, 0)) * fx;
    double bot = at(0, 1) + (at(1, 1) - at(0, 1)) * fx;
    return top + (bot - top) * fy;
}
double fbm(double u, double v, int px, int py, uint32_t seed, int octaves) {
    double sum = 0, amp = .5, total = 0;
    for (int o = 0; o < octaves; ++o) {
        sum += amp * noise(u, v, px << o, py << o, seed + static_cast<uint32_t>(o) * 17u);
        total += amp;
        amp *= .5;
    }
    return sum / total;
}
// Distance to the nearest scattered point, tiling; 0 at a point, about 1 between points.
double cells(double u, double v, int n, uint32_t seed) {
    double x = u * n, y = v * n, best = 9;
    int xi = static_cast<int>(std::floor(x)), yi = static_cast<int>(std::floor(y));
    for (int b = -1; b <= 1; ++b)
        for (int a = -1; a <= 1; ++a) {
            int cx = wrap(xi + a, n), cy = wrap(yi + b, n);
            double dx = xi + a + rnd(cx, cy, seed) - x, dy = yi + b + rnd(cx, cy, seed + 1) - y;
            best = std::min(best, dx * dx + dy * dy);
        }
    return std::min(1.0, std::sqrt(best));
}
double smooth(double a, double b, double x) {
    double t = std::clamp((x - a) / (b - a), 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

struct Texel { double mix; double shade; double height; };

Texel evaluate(SurfacePattern pattern, double u, double v) {
    const double tau = 6.283185307179586;
    switch (pattern) {
        case P::WoodGrain: {
            double warp = fbm(u, v, 3, 1, 11, 4);
            double rings = .5 + .5 * std::sin(tau * (5 * u + 2.6 * warp));
            rings = std::pow(rings, 1.6);
            double band = fbm(u, v, 6, 1, 29, 3);
            double fibre = fbm(u, v, 90, 3, 47, 3);
            double pore = smooth(.70, .92, noise(u, v, 190, 14, 83));
            double mix = std::clamp(.42 * rings + .30 * band + .42 * (fibre - .35), 0.0, 1.0);
            return {mix, 1.0 - .16 * pore, .62 - .22 * fibre - .3 * pore};
        }
        case P::Weave: {
            const int n = 24;
            double a = u * n, b = v * n;
            bool over = (wrap(static_cast<int>(std::floor(a)), 2) + wrap(static_cast<int>(std::floor(b)), 2)) % 2 == 0;
            double fa = std::sin(3.14159265 * (a - std::floor(a))), fb = std::sin(3.14159265 * (b - std::floor(b)));
            double h = over ? fa * (.55 + .45 * fb) : fb * (.55 + .45 * fa);
            double slub = over ? noise(u, v, n, 5, 7) : noise(u, v, 5, n, 9);
            return {std::clamp(.75 - .75 * h + .5 * (slub - .5), 0.0, 1.0), .90 + .10 * fbm(u, v, 60, 60, 5, 2), h};
        }
        case P::Boucle: {
            double c = cells(u + .03 * noise(u, v, 12, 12, 3), v + .03 * noise(u, v, 12, 12, 4), 22, 13);
            double c2 = cells(u, v, 41, 23);
            double h = 1 - std::clamp(.7 * c * c + .35 * c2, 0.0, 1.0);
            return {std::clamp(1 - h * 1.35, 0.0, 1.0), .92 + .08 * noise(u, v, 90, 90, 5), h};
        }
        case P::Velvet: {
            double n = fbm(u, v, 4, 4, 31, 3), f = noise(u, v, 200, 200, 37);
            return {std::clamp(.15 + .7 * (n - .3), 0.0, 1.0), .94 + .06 * f, .5 + .15 * f};
        }
        case P::Pebbled: {
            double c = cells(u, v, 34, 51), c2 = cells(u, v, 61, 53);
            double h = 1 - smooth(.25, .95, .75 * c + .25 * c2);
            return {std::clamp(.75 - .8 * h + .5 * (fbm(u, v, 3, 3, 57, 3) - .5), 0.0, 1.0), 1, h};
        }
        case P::Marble: {
            double w1 = fbm(u, v, 3, 3, 61, 5), w2 = fbm(u, v, 3, 3, 67, 5);
            double a = noise(u + .28 * w1, v + .28 * w2, 3, 3, 71);
            double vein = 1 - std::min(1.0, std::abs(a - .5) * 14);
            double b = noise(u + .16 * w2, v + .16 * w1, 7, 7, 73);
            double fine = 1 - std::min(1.0, std::abs(b - .5) * 20);
            double cloud = fbm(u, v, 4, 4, 79, 4);
            double m = .75 * vein * vein * smooth(.35, .65, w1) + .28 * fine * fine * w2 + .18 * smooth(.45, .75, cloud);
            return {std::clamp(m, 0.0, 1.0), 1, .5};
        }
        case P::Travertine: {
            double w = fbm(u, v, 2, 2, 91, 4);
            double band = .5 + .5 * std::sin(tau * (9 * u + 1.4 * w));
            double pit = smooth(.76, .86, noise(u, v, 70, 22, 97)) * smooth(.4, .7, band);
            return {std::clamp(.55 * band + .5 * (fbm(u, v, 24, 5, 93, 3) - .4), 0.0, 1.0), 1 - .28 * pit, .7 - .6 * pit};
        }
        case P::Brushed: {
            double s = fbm(u, v, 160, 2, 101, 3);
            return {s, 1, .4 + .2 * s};
        }
        case P::Twill: {
            const int n = 8;
            int a = static_cast<int>(std::floor(u * n)), b = static_cast<int>(std::floor(v * n));
            bool over = wrap(a + b, 4) < 2;
            double t = over ? u * n - a : v * n - b;
            return {over ? .15 + .35 * t : .65 + .3 * t, 1, .5};
        }
        case P::Plain: break;
    }
    return {0, 1, .5};
}

} // namespace

const std::vector<MaterialInfo>& materialCatalog() { return kCatalog; }

const MaterialInfo& materialInfo(BF_MaterialType type) {
    auto i = static_cast<size_t>(type);
    return i < kCatalog.size() ? kCatalog[i] : kCatalog[0];
}

const char* materialFamilyName(MaterialFamily family) {
    switch (family) {
        case F::Wood: return "Wood";
        case F::Paint: return "Paint";
        case F::Metal: return "Metal";
        case F::Stone: return "Stone";
        case F::Glass: return "Glass";
        case F::Fabric: return "Fabric";
        case F::Leather: return "Leather";
        case F::Ceramic: return "Ceramic";
        case F::Building: return "Building";
    }
    return "Other";
}

bool materialFromKey(const std::string& keyOrName, BF_MaterialType& out) {
    for (const auto& m : kCatalog)
        if (keyOrName == m.key || keyOrName == m.name) {
            out = m.type;
            return true;
        }
    return false;
}

std::vector<uint8_t> renderMaterialTexture(BF_MaterialType type, int size) {
    const MaterialInfo& m = materialInfo(type);
    std::vector<uint8_t> px(static_cast<size_t>(size) * static_cast<size_t>(size) * 4);
    auto byte = [](double v) { return static_cast<uint8_t>(std::lround(std::clamp(v, 0.0, 1.0) * 255)); };
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x) {
            Texel t = evaluate(m.pattern, (x + .5) / size, (y + .5) / size);
            uint8_t* p = &px[(static_cast<size_t>(y) * static_cast<size_t>(size) + static_cast<size_t>(x)) * 4];
            for (int c = 0; c < 3; ++c) p[c] = byte((m.color[c] + (m.accent[c] - m.color[c]) * t.mix) * t.shade);
            p[3] = byte(t.height);
        }
    return px;
}

} // namespace BriansFurnishings
