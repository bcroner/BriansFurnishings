#include "FurnitureDesign.hpp"
#include "Materials.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <sstream>
#include <utility>

namespace BriansFurnishings {
namespace {

// ---- A small JSON reader ------------------------------------------------

struct Json {
    enum Kind { Null, Bool, Number, String, Array, Object } kind = Null;
    double number = 0;
    std::string string;
    std::vector<Json> items;               // array elements, or an object's values
    std::vector<std::string> names;        // an object's names, matching items

    const Json* get(const char* key) const {
        for (size_t i = 0; i < names.size(); ++i)
            if (names[i] == key) return &items[i];
        return nullptr;
    }
    double num(const char* key, double fallback) const { const Json* j = get(key); return j && (j->kind == Number || j->kind == Bool) ? j->number : fallback; }
    std::string str(const char* key) const { const Json* j = get(key); return j && j->kind == String ? j->string : ""; }
};

struct Reader {
    const char* p;
    const char* end;
    std::string error;

    void space() { while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) ++p; }
    bool fail(const char* why) { if (error.empty()) error = why; return false; }
    bool literal(const char* word) {
        size_t n = std::strlen(word);
        if (static_cast<size_t>(end - p) < n || std::memcmp(p, word, n) != 0) return fail("unexpected text");
        p += n;
        return true;
    }
    bool hex4(unsigned& out) {
        if (end - p < 4) return false;
        out = 0;
        for (int i = 0; i < 4; ++i, ++p) {
            char c = *p;
            unsigned d = c >= '0' && c <= '9' ? unsigned(c - '0') : c >= 'a' && c <= 'f' ? unsigned(c - 'a' + 10) : c >= 'A' && c <= 'F' ? unsigned(c - 'A' + 10) : 16u;
            if (d > 15) return false;
            out = out * 16 + d;
        }
        return true;
    }
    static void utf8(std::string& s, unsigned c) {
        if (c < 0x80) s += static_cast<char>(c);
        else if (c < 0x800) { s += static_cast<char>(0xC0 | c >> 6); s += static_cast<char>(0x80 | (c & 63)); }
        else if (c < 0x10000) { s += static_cast<char>(0xE0 | c >> 12); s += static_cast<char>(0x80 | (c >> 6 & 63)); s += static_cast<char>(0x80 | (c & 63)); }
        else { s += static_cast<char>(0xF0 | c >> 18); s += static_cast<char>(0x80 | (c >> 12 & 63)); s += static_cast<char>(0x80 | (c >> 6 & 63)); s += static_cast<char>(0x80 | (c & 63)); }
    }
    bool text(std::string& out) {
        ++p;
        while (p < end && *p != '"') {
            if (*p != '\\') { out += *p++; continue; }
            if (++p >= end) break;
            char c = *p++;
            switch (c) {
                case 'n': out += '\n'; break;
                case 't': out += '\t'; break;
                case 'r': out += '\r'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'u': {
                    unsigned a, b;
                    if (!hex4(a)) return fail("bad \\u escape");
                    if (a >= 0xD800 && a < 0xDC00 && end - p >= 6 && p[0] == '\\' && p[1] == 'u') {
                        p += 2;
                        if (!hex4(b)) return fail("bad \\u escape");
                        a = 0x10000 + ((a - 0xD800) << 10) + (b - 0xDC00);
                    }
                    utf8(out, a);
                    break;
                }
                default: out += c;
            }
        }
        if (p >= end) return fail("unfinished text");
        ++p;
        return true;
    }
    bool value(Json& out, int depth = 0) {
        if (depth > 64) return fail("nested too deeply");
        space();
        if (p >= end) return fail("the file ends too early");
        switch (*p) {
            case '{':
                out.kind = Json::Object;
                ++p;
                space();
                if (p < end && *p == '}') { ++p; return true; }
                while (true) {
                    std::string name;
                    space();
                    if (p >= end || *p != '"' || !text(name)) return fail("expected a name");
                    space();
                    if (p >= end || *p++ != ':') return fail("expected ':'");
                    out.names.push_back(std::move(name));
                    out.items.emplace_back();
                    if (!value(out.items.back(), depth + 1)) return false;
                    space();
                    if (p < end && *p == ',') { ++p; continue; }
                    if (p < end && *p == '}') { ++p; return true; }
                    return fail("expected ',' or '}'");
                }
            case '[':
                out.kind = Json::Array;
                ++p;
                space();
                if (p < end && *p == ']') { ++p; return true; }
                while (true) {
                    out.items.emplace_back();
                    if (!value(out.items.back(), depth + 1)) return false;
                    space();
                    if (p < end && *p == ',') { ++p; continue; }
                    if (p < end && *p == ']') { ++p; return true; }
                    return fail("expected ',' or ']'");
                }
            case '"': out.kind = Json::String; return text(out.string);
            case 't': out.kind = Json::Bool; out.number = 1; return literal("true");
            case 'f': out.kind = Json::Bool; return literal("false");
            case 'n': return literal("null");
            default: {
                std::string digits;
                while (p < end && (std::strchr("+-.eE", *p) || (*p >= '0' && *p <= '9'))) digits += *p++;
                char* stop = nullptr;
                out.number = std::strtod(digits.c_str(), &stop);
                if (digits.empty() || *stop || !std::isfinite(out.number)) return fail("not a number");
                out.kind = Json::Number;
                return true;
            }
        }
    }
};

const char* const kShapes[] = {"block", "round", "cushion"};
const char* const kRoles[] = {"general", "leg", "top", "seat", "shelf", "front", "handle", "soft"};

template <size_t N>
int indexOf(const char* const (&names)[N], const std::string& name) {
    for (size_t i = 0; i < N; ++i)
        if (name == names[i]) return static_cast<int>(i);
    return 0;
}

std::string number(double v) {
    char buf[40];
    std::snprintf(buf, sizeof buf, "%.4f", v);
    std::string s = buf;
    while (s.back() == '0') s.pop_back();
    if (s.back() == '.') s.pop_back();
    return s == "-0" ? "0" : s;
}
std::string vec(Vec3 v) { return "[" + number(v.x) + ", " + number(v.y) + ", " + number(v.z) + "]"; }

bool writeFile(const std::string& path, const std::string& bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    out.close();
    return out.good();
}

// ---- PNG, uncompressed --------------------------------------------------

uint32_t crc32(const uint8_t* data, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) {
        c ^= data[i];
        for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    }
    return ~c;
}
void big32(std::string& s, uint32_t v) { for (int i = 3; i >= 0; --i) s += static_cast<char>(v >> (i * 8)); }
void little32(std::string& s, uint32_t v) { for (int i = 0; i < 4; ++i) s += static_cast<char>(v >> (i * 8)); }

std::string encodePng(const std::vector<uint8_t>& rgba, int size) {
    std::string out("\x89PNG\r\n\x1a\n", 8);
    auto chunk = [&](const char* type, const std::string& data) {
        big32(out, static_cast<uint32_t>(data.size()));
        std::string body = type + data;
        out += body;
        big32(out, crc32(reinterpret_cast<const uint8_t*>(body.data()), body.size()));
    };
    std::string head;
    big32(head, static_cast<uint32_t>(size));
    big32(head, static_cast<uint32_t>(size));
    head += std::string("\x08\x02\x00\x00\x00", 5);
    chunk("IHDR", head);
    std::string raw;
    for (int y = 0; y < size; ++y) {
        raw += '\0';
        for (int x = 0; x < size; ++x)
            for (int c = 0; c < 3; ++c) raw += static_cast<char>(rgba[(static_cast<size_t>(y) * static_cast<size_t>(size) + static_cast<size_t>(x)) * 4 + static_cast<size_t>(c)]);
    }
    std::string z("\x78\x01", 2);
    uint32_t a = 1, b = 0;
    for (char c : raw) { a = (a + static_cast<uint8_t>(c)) % 65521; b = (b + a) % 65521; }
    for (size_t at = 0; at < raw.size(); at += 65535) {
        size_t n = std::min<size_t>(65535, raw.size() - at);
        z += static_cast<char>(at + n == raw.size());
        z += static_cast<char>(n & 255); z += static_cast<char>(n >> 8);
        z += static_cast<char>(~n & 255); z += static_cast<char>((~n >> 8) & 255);
        z.append(raw, at, n);
    }
    big32(z, b << 16 | a);
    chunk("IDAT", z);
    chunk("IEND", "");
    return out;
}

std::string htmlEscape(const std::string& s) {
    std::string out;
    for (char c : s) out += c == '&' ? "&amp;" : c == '<' ? "&lt;" : c == '>' ? "&gt;" : c == '"' ? "&quot;" : std::string(1, c);
    return out;
}

// One orthographic view: parts as outlines, far ones first.
std::string drawView(const FurnitureDesign& d, int across, int up, int toward, double sign, const char* title, bool inches, double scale) {
    struct Shape { double depth; std::vector<std::pair<double, double>> hull; BF_MaterialType material; };
    std::vector<Shape> shapes;
    Bounds b = d.bounds();
    for (const Part& p : d.parts) {
        if (p.hidden) continue;
        DesignMesh m;
        appendPartMesh(p, m);
        std::vector<std::pair<double, double>> pts;
        for (const auto& v : m.vertices) {
            double q[3] = {v.px * 100, v.py * 100, v.pz * 100};
            pts.emplace_back(q[across], q[up]);
        }
        std::sort(pts.begin(), pts.end());
        std::vector<std::pair<double, double>> h(pts.size() * 2);
        size_t k = 0;
        auto cross = [](auto o, auto a, auto c) { return (a.first - o.first) * (c.second - o.second) - (a.second - o.second) * (c.first - o.first); };
        for (size_t i = 0; i < pts.size(); ++i) { while (k >= 2 && cross(h[k - 2], h[k - 1], pts[i]) <= 0) --k; h[k++] = pts[i]; }
        for (size_t i = pts.size() - 1, t = k + 1; i-- > 0;) { while (k >= t && cross(h[k - 2], h[k - 1], pts[i]) <= 0) --k; h[k++] = pts[i]; }
        h.resize(k ? k - 1 : 0);
        Bounds pb = d.partBounds(p);
        shapes.push_back({sign > 0 ? pb.max[toward] : -pb.min[toward], std::move(h), p.material});
    }
    std::stable_sort(shapes.begin(), shapes.end(), [](const Shape& a, const Shape& c) { return a.depth < c.depth; });
    double w = b.size()[across] * scale, h = b.size()[up] * scale, pad = 34;
    // The plan is drawn with the front of the piece at the bottom of the page.
    auto X = [&](double v) { return pad + (v - b.min[across]) * scale; };
    auto Y = [&](double v) { return 8 + (up == 2 ? v - b.min[up] : b.max[up] - v) * scale; };
    std::ostringstream s;
    s << "<figure><svg width=\"" << w + pad * 2 << "\" height=\"" << h + 40 << "\" viewBox=\"0 0 " << w + pad * 2 << " " << h + 40 << "\">";
    for (const auto& shape : shapes) {
        const auto& m = materialInfo(shape.material);
        auto tint = [&](int i) { return static_cast<int>(255 - (1 - m.color[i]) * 90); };
        s << "<polygon fill=\"rgb(" << tint(0) << "," << tint(1) << "," << tint(2) << ")\" points=\"";
        for (auto [x, y] : shape.hull) s << number(X(x)) << "," << number(Y(y)) << " ";
        s << "\"/>";
    }
    double yb = 8 + h + 14, xr = pad + w + 12;
    s << "<path class=\"dim\" d=\"M" << pad << " " << yb << "H" << pad + w << "M" << pad << " " << yb - 4 << "v8M" << pad + w << " " << yb - 4 << "v8"
      << "M" << xr << " 8V" << 8 + h << "M" << xr - 4 << " 8h8M" << xr - 4 << " " << 8 + h << "h8\"/>"
      << "<text x=\"" << pad + w / 2 << "\" y=\"" << yb + 15 << "\">" << formatLength(b.size()[across], inches) << "</text>"
      << "<text transform=\"translate(" << xr + 14 << " " << 8 + h / 2 << ") rotate(-90)\">" << formatLength(b.size()[up], inches) << "</text>"
      << "</svg><figcaption>" << title << "</figcaption></figure>";
    return s.str();
}

} // namespace

std::string jsonEscape(const std::string& text) {
    std::string out;
    for (char ch : text) {
        auto c = static_cast<unsigned char>(ch);
        if (c == '"' || c == '\\') { out += '\\'; out += ch; }
        else if (c == '\n') out += "\\n";
        else if (c == '\t') out += "\\t";
        else if (c < 0x20) { char buf[8]; std::snprintf(buf, sizeof buf, "\\u%04x", c); out += buf; }
        else out += ch;
    }
    return out;
}

std::string formatLength(double cm, bool inches) {
    char buf[80];
    if (!inches) {
        std::snprintf(buf, sizeof buf, "%.1f cm", cm);
        std::string s = buf;
        if (auto at = s.find(".0 "); at != std::string::npos) s.erase(at, 2);
        return s;
    }
    // To the nearest sixteenth, the way a tape measure reads.
    long n = std::lround(cm / 2.54 * 16), whole = n / 16, top = std::labs(n % 16), bottom = 16;
    while (top && top % 2 == 0) { top /= 2; bottom /= 2; }
    if (!top) std::snprintf(buf, sizeof buf, "%ld\"", whole);
    else if (!whole) std::snprintf(buf, sizeof buf, "%s%ld/%ld\"", n < 0 ? "-" : "", top, bottom);
    else std::snprintf(buf, sizeof buf, "%ld %ld/%ld\"", whole, top, bottom);
    return buf;
}

std::string designToJson(const FurnitureDesign& d) {
    std::ostringstream s;
    s << "{\n  \"format\": \"brians-furnishings-design\",\n  \"version\": 1,\n  \"units\": \"cm\",\n  \"name\": \"" << jsonEscape(d.name)
      << "\",\n  \"template\": \"" << jsonEscape(d.templateId) << "\",\n  \"parameters\": {";
    const char* sep = "";
    for (const auto& [k, v] : d.params) { s << sep << "\n    \"" << jsonEscape(k) << "\": " << number(v); sep = ","; }
    s << "\n  },\n  \"finishes\": {";
    sep = "";
    for (const auto& [k, v] : d.slots) { s << sep << "\n    \"" << jsonEscape(k) << "\": \"" << materialInfo(v).key << "\""; sep = ","; }
    s << "\n  },\n  \"parts\": [";
    sep = "";
    for (const Part& p : d.parts) {
        s << sep << "\n    { \"id\": " << p.id << ", \"key\": \"" << jsonEscape(p.key) << "\", \"name\": \"" << jsonEscape(p.name) << "\", \"finish\": \"" << jsonEscape(p.slot)
          << "\", \"material\": \"" << materialInfo(p.material).key << "\", \"shape\": \"" << kShapes[static_cast<int>(p.shape)] << "\", \"role\": \"" << kRoles[static_cast<int>(p.role)]
          << "\",\n      \"size\": " << vec(p.size) << ", \"position\": " << vec(p.position) << ", \"rotation\": " << vec(p.rotation)
          << ", \"edge\": " << number(p.edge) << ", \"corner\": " << number(p.corner) << ", \"taper\": " << number(p.taper) << (p.hidden ? ", \"hidden\": true" : "") << " }";
        sep = ",";
    }
    s << "\n  ]\n}\n";
    return s.str();
}

bool designFromJson(const std::string& json, FurnitureDesign& out, std::string* error) {
    auto fail = [&](const std::string& why) { if (error) *error = why; return false; };
    Reader r{json.data(), json.data() + json.size(), {}};
    Json root;
    if (!r.value(root)) return fail("This file is not valid JSON: " + r.error + ".");
    if (root.str("format") != "brians-furnishings-design") return fail("This is not a furniture design file.");
    if (root.num("version", 0) > 1) return fail("This design was made with a newer version.");

    FurnitureDesign d;
    d.name = root.str("name");
    if (d.name.empty()) d.name = "Untitled";
    d.templateId = root.str("template");
    if (!findTemplate(d.templateId)) d.templateId.clear();
    if (const Json* p = root.get("parameters"))
        for (size_t i = 0; i < p->names.size(); ++i)
            if (p->items[i].kind == Json::Number) d.params[p->names[i]] = p->items[i].number;
    if (const TemplateInfo* t = findTemplate(d.templateId))
        for (const ParamInfo& p : t->params) {
            auto it = d.params.find(p.id);
            d.params[p.id] = it == d.params.end() ? p.initial : std::clamp(it->second, p.min, p.max);
        }
    if (const Json* f = root.get("finishes"))
        for (size_t i = 0; i < f->names.size(); ++i) {
            BF_MaterialType m;
            if (materialFromKey(f->items[i].string, m)) d.slots[f->names[i]] = m;
        }
    const Json* parts = root.get("parts");
    if (!parts || parts->kind != Json::Array) return fail("The design has no parts list.");
    for (const Json& j : parts->items) {
        Part p;
        auto read = [&](const char* key, Vec3& v) {
            const Json* a = j.get(key);
            if (!a || a->kind != Json::Array || a->items.size() != 3) return false;
            for (int i = 0; i < 3; ++i) {
                if (a->items[static_cast<size_t>(i)].kind != Json::Number) return false;
                v[i] = std::clamp(a->items[static_cast<size_t>(i)].number, -1e5, 1e5);
            }
            return true;
        };
        if (!read("size", p.size) || !read("position", p.position)) return fail("A part is missing its size or position.");
        read("rotation", p.rotation);
        for (int i = 0; i < 3; ++i) p.size[i] = std::clamp(p.size[i], .1, 1e4);
        p.id = static_cast<int>(std::clamp(j.num("id", 0), 0.0, 1e9));
        if (p.id <= 0 || d.find(p.id)) p.id = d.nextId;
        d.nextId = std::max(d.nextId, p.id + 1);
        p.key = j.str("key");
        p.name = j.str("name");
        if (p.name.empty()) p.name = "Part";
        p.slot = j.str("finish");
        p.shape = static_cast<PartShape>(indexOf(kShapes, j.str("shape")));
        p.role = static_cast<PartRole>(indexOf(kRoles, j.str("role")));
        materialFromKey(j.str("material"), p.material);
        p.edge = std::max(0.0, j.num("edge", p.edge));
        p.corner = std::max(0.0, j.num("corner", 0));
        p.taper = std::clamp(j.num("taper", 1), .1, 3.0);
        p.hidden = j.num("hidden", 0) > .5;
        d.parts.push_back(std::move(p));
    }
    out = std::move(d);
    return true;
}

bool saveDesign(const FurnitureDesign& design, const std::string& path) {
    // Write beside it first, so a full disk never costs the previous version.
    std::string temp = path + ".tmp";
    if (!writeFile(temp, designToJson(design))) { std::remove(temp.c_str()); return false; }
#ifdef _WIN32
    std::remove(path.c_str());
#endif
    return std::rename(temp.c_str(), path.c_str()) == 0;
}

bool loadDesign(const std::string& path, FurnitureDesign& out, std::string* error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        if (error) *error = "The file could not be opened.";
        return false;
    }
    std::ostringstream s;
    s << in.rdbuf();
    return designFromJson(s.str(), out, error);
}

bool exportGlb(const FurnitureDesign& d, const std::string& path) { return exportGlb(buildDesignMesh(d), d.name, path); }

bool exportGlb(const DesignMesh& mesh, const std::string& title, const std::string& path) {
    if (mesh.indices.empty()) return false;

    std::vector<BF_MaterialType> materials;
    for (const auto& r : mesh.ranges)
        if (std::find(materials.begin(), materials.end(), r.material) == materials.end()) materials.push_back(r.material);

    std::string bin, views, accessors, primitives, mats, textures, images;
    int viewCount = 0, accessorCount = 0;
    auto view = [&](const std::string& bytes, const char* extra) {
        while (bin.size() % 4) bin += '\0';
        views += std::string(viewCount ? "," : "") + "{\"buffer\":0,\"byteOffset\":" + std::to_string(bin.size()) + ",\"byteLength\":" + std::to_string(bytes.size()) + extra + "}";
        bin += bytes;
        return viewCount++;
    };
    auto accessor = [&](int v, int component, size_t count, const char* type, const std::string& extra) {
        accessors += std::string(accessorCount ? "," : "") + "{\"bufferView\":" + std::to_string(v) + ",\"componentType\":" + std::to_string(component) + ",\"count\":" + std::to_string(count) + ",\"type\":\"" + type + "\"" + extra + "}";
        return accessorCount++;
    };
    auto put = [](std::string& s, float f) { uint32_t u; std::memcpy(&u, &f, 4); little32(s, u); };

    for (size_t mi = 0; mi < materials.size(); ++mi) {
        const MaterialInfo& info = materialInfo(materials[mi]);
        const float repeat = 100.0f / info.tileCm;
        std::string pos, nor, uv, idx;
        std::map<uint32_t, uint32_t> remap;
        float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
        size_t indexCount = 0;
        for (const auto& r : mesh.ranges) {
            if (r.material != materials[mi]) continue;
            for (uint32_t i = r.indexOffset; i < r.indexOffset + r.indexCount; ++i, ++indexCount) {
                auto [it, fresh] = remap.emplace(mesh.indices[i], static_cast<uint32_t>(remap.size()));
                if (fresh) {
                    const BF_GpuVertex& v = mesh.vertices[mesh.indices[i]];
                    const float p[3] = {v.px, v.py, v.pz};
                    for (int c = 0; c < 3; ++c) { put(pos, p[c]); lo[c] = std::min(lo[c], p[c]); hi[c] = std::max(hi[c], p[c]); }
                    put(nor, v.nx); put(nor, v.ny); put(nor, v.nz);
                    put(uv, v.u * repeat); put(uv, v.v * repeat);
                }
                little32(idx, it->second);
            }
        }
        char box[200];
        std::snprintf(box, sizeof box, ",\"min\":[%.9g,%.9g,%.9g],\"max\":[%.9g,%.9g,%.9g]", lo[0], lo[1], lo[2], hi[0], hi[1], hi[2]);
        int aPos = accessor(view(pos, ",\"target\":34962"), 5126, remap.size(), "VEC3", box);
        int aNor = accessor(view(nor, ",\"target\":34962"), 5126, remap.size(), "VEC3", "");
        int aUv = accessor(view(uv, ",\"target\":34962"), 5126, remap.size(), "VEC2", "");
        int aIdx = accessor(view(idx, ",\"target\":34963"), 5125, indexCount, "SCALAR", "");
        int size = info.pattern == SurfacePattern::Plain ? 4 : 512;
        int image = view(encodePng(renderMaterialTexture(materials[mi], size), size), "");
        std::string n = std::to_string(mi), comma = mi ? "," : "";
        images += comma + "{\"bufferView\":" + std::to_string(image) + ",\"mimeType\":\"image/png\"}";
        textures += comma + "{\"source\":" + n + ",\"sampler\":0}";
        mats += comma + "{\"name\":\"" + info.name + "\",\"pbrMetallicRoughness\":{\"baseColorFactor\":[1,1,1," + number(info.opacity) + "],\"baseColorTexture\":{\"index\":" + n + "},\"metallicFactor\":" + number(info.metallic) + ",\"roughnessFactor\":" + number(info.roughness) + "}" + (info.opacity < 1 ? ",\"alphaMode\":\"BLEND\"" : "") + "}";
        primitives += comma + "{\"attributes\":{\"POSITION\":" + std::to_string(aPos) + ",\"NORMAL\":" + std::to_string(aNor) + ",\"TEXCOORD_0\":" + std::to_string(aUv) + "},\"indices\":" + std::to_string(aIdx) + ",\"material\":" + n + "}";
    }
    while (bin.size() % 4) bin += '\0';
    std::string name = jsonEscape(title);
    std::string json = "{\"asset\":{\"version\":\"2.0\",\"generator\":\"BriansFurnishings\"},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0,\"name\":\"" + name + "\"}],\"meshes\":[{\"name\":\"" + name +
        "\",\"primitives\":[" + primitives + "]}],\"materials\":[" + mats + "],\"textures\":[" + textures + "],\"images\":[" + images + "],\"samplers\":[{\"magFilter\":9729,\"minFilter\":9987,\"wrapS\":10497,\"wrapT\":10497}],\"accessors\":[" + accessors +
        "],\"bufferViews\":[" + views + "],\"buffers\":[{\"byteLength\":" + std::to_string(bin.size()) + "}]}";
    while (json.size() % 4) json += ' ';
    std::string out = "glTF";
    little32(out, 2);
    little32(out, static_cast<uint32_t>(12 + 8 + json.size() + 8 + bin.size()));
    little32(out, static_cast<uint32_t>(json.size()));
    out += "JSON" + json;
    little32(out, static_cast<uint32_t>(bin.size()));
    out += std::string("BIN\0", 4) + bin;
    return writeFile(path, out);
}

bool exportObj(const FurnitureDesign& d, const std::string& path) {
    DesignMesh mesh = buildDesignMesh(d);
    if (mesh.indices.empty()) return false;
    std::string stem = path.ends_with(".obj") ? path.substr(0, path.size() - 4) : path;
    std::string mtlName = stem.substr(stem.find_last_of("/\\") + 1) + ".mtl";
    std::ostringstream obj, mtl;
    obj << "# " << d.name << " - BriansFurnishings, metres\nmtllib " << mtlName << "\n";
    for (const auto& v : mesh.vertices) obj << "v " << v.px << ' ' << v.py << ' ' << v.pz << '\n';
    for (const auto& v : mesh.vertices) obj << "vt " << v.u << ' ' << v.v << '\n';
    for (const auto& v : mesh.vertices) obj << "vn " << v.nx << ' ' << v.ny << ' ' << v.nz << '\n';
    std::vector<BF_MaterialType> used;
    for (const auto& r : mesh.ranges) {
        const Part* p = d.find(r.partId);
        std::string n = p->name;
        std::replace(n.begin(), n.end(), ' ', '_');
        obj << "o " << n << '_' << r.partId << "\nusemtl " << materialInfo(r.material).key << '\n';
        for (uint32_t i = r.indexOffset; i < r.indexOffset + r.indexCount; i += 3) {
            obj << 'f';
            for (uint32_t k = 0; k < 3; ++k) { uint32_t q = mesh.indices[i + k] + 1; obj << ' ' << q << '/' << q << '/' << q; }
            obj << '\n';
        }
        if (std::find(used.begin(), used.end(), r.material) == used.end()) used.push_back(r.material);
    }
    for (auto t : used) {
        const auto& m = materialInfo(t);
        mtl << "newmtl " << m.key << "\nKd " << m.color[0] << ' ' << m.color[1] << ' ' << m.color[2] << "\nPr " << m.roughness << "\nPm " << m.metallic << "\nd " << m.opacity << "\n\n";
    }
    return writeFile(stem + ".mtl", mtl.str()) && writeFile(path, obj.str());
}

bool exportStl(const FurnitureDesign& d, const std::string& path) {
    DesignMesh mesh = buildDesignMesh(d);
    if (mesh.indices.empty()) return false;
    std::string out(80, ' ');
    little32(out, static_cast<uint32_t>(mesh.indices.size() / 3));
    auto put = [&](double v) { float f = static_cast<float>(v); uint32_t u; std::memcpy(&u, &f, 4); little32(out, u); };
    for (size_t i = 0; i < mesh.indices.size(); i += 3) {
        Vec3 p[3];
        for (size_t k = 0; k < 3; ++k) { const auto& v = mesh.vertices[mesh.indices[i + k]]; p[k] = {v.px * 1000.0, -v.pz * 1000.0, v.py * 1000.0}; } // Z up
        Vec3 e = p[1] - p[0], f = p[2] - p[0], n{e.y * f.z - e.z * f.y, e.z * f.x - e.x * f.z, e.x * f.y - e.y * f.x};
        double l = std::max(1e-12, length(n));
        put(n.x / l); put(n.y / l); put(n.z / l);
        for (auto& q : p) { put(q.x); put(q.y); put(q.z); }
        out += std::string(2, '\0');
    }
    return writeFile(path, out);
}

bool exportCutListCsv(const FurnitureDesign& d, const std::string& path) {
    std::ostringstream s;
    s << "Part,Material,Quantity,Length (cm),Width (cm),Thickness (cm),Length (in),Width (in),Thickness (in),Weight (kg)\n";
    auto quote = [](std::string t) {
        // A leading = + - @ would run as a formula in a spreadsheet.
        if (!t.empty() && std::strchr("=+-@", t[0])) t = "'" + t;
        std::string q = "\"";
        for (char c : t) { if (c == '"') q += '"'; q += c; }
        return q + "\"";
    };
    for (const auto& r : cutList(d)) {
        char buf[200];
        std::snprintf(buf, sizeof buf, "%d,%.1f,%.1f,%.1f,%.3f,%.3f,%.3f,%.2f", r.quantity, r.lengthCm, r.widthCm, r.thicknessCm, r.lengthCm / 2.54, r.widthCm / 2.54, r.thicknessCm / 2.54, r.weightKg);
        s << quote(r.name) << ',' << quote(r.material) << ',' << buf << '\n';
    }
    return writeFile(path, s.str());
}

bool exportBuildSheet(const FurnitureDesign& d, const std::string& path, bool inches) {
    if (d.parts.empty()) return false;
    Vec3 size = d.bounds().size();
    double scale = std::min(300 / std::max(size.x + size.z, 1.0), 250 / std::max(size.y, 1.0));
    scale = std::min(scale, 200 / std::max(size.z, 1.0)) * 1.15;
    std::ostringstream s;
    s << "<!doctype html><html lang=\"en\"><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width\"><title>" << htmlEscape(d.name) << " - build sheet</title><style>"
      << "body{font:14px/1.5 Figtree,system-ui,sans-serif;color:#2b2722;margin:40px auto;max-width:820px;padding:0 20px}h1{font-size:28px;margin:0}p{margin:4px 0 24px;color:#6b645a}"
      << "section{display:flex;flex-wrap:wrap;gap:8px 20px;align-items:flex-end;margin-bottom:28px}figure{margin:0}figcaption{text-align:center;color:#6b645a}svg{max-width:100%}polygon{stroke:#2b2722;stroke-width:.8;stroke-linejoin:round}.dim{stroke:#b4532a;fill:none}text{font-size:11px;fill:#b4532a;text-anchor:middle}"
      << "table{border-collapse:collapse;width:100%}th,td{text-align:left;padding:6px 8px;border-bottom:1px solid #ddd6cb}td.n,th.n{text-align:right;font-variant-numeric:tabular-nums}tr{break-inside:avoid}li{margin:3px 0}h2{font-size:17px;margin:28px 0 8px}@media print{body{margin:0}}</style>"
      << "<h1>" << htmlEscape(d.name) << "</h1><p>" << formatLength(size.x, inches) << " wide, " << formatLength(size.z, inches) << " deep, " << formatLength(size.y, inches) << " high. About " << std::lround(d.weightKg()) << " kg.</p><section>"
      << drawView(d, 0, 1, 2, 1, "Front", inches, scale) << drawView(d, 2, 1, 0, -1, "Side", inches, scale) << drawView(d, 0, 2, 1, 1, "Top", inches, scale)
      << "</section><h2>Cut list</h2><table><tr><th>Part</th><th>Material</th><th class=\"n\">Qty</th><th class=\"n\">Length</th><th class=\"n\">Width</th><th class=\"n\">Thickness</th></tr>";
    for (const auto& r : cutList(d))
        s << "<tr><td>" << htmlEscape(r.name) << "</td><td>" << r.material << "</td><td class=\"n\">" << r.quantity << "</td><td class=\"n\">" << formatLength(r.lengthCm, inches) << "</td><td class=\"n\">" << formatLength(r.widthCm, inches) << "</td><td class=\"n\">" << formatLength(r.thicknessCm, inches) << "</td></tr>";
    s << "</table><h2>Before you build</h2><ul>";
    for (const auto& c : checkDesign(d))
        if (c.level != CheckLevel::Good) s << "<li><b>" << htmlEscape(c.title) << ".</b> " << htmlEscape(c.detail) << "</li>";
    s << "<li>Sizes are finished sizes. Add length for tenons and allow for the saw kerf.</li><li>Drawer boxes, runners, hinges, screws and upholstery foam layers are not listed.</li><li>Weight and strength figures are estimates from typical material values, not an engineering certification.</li></ul></html>";
    return writeFile(path, s.str());
}

} // namespace BriansFurnishings
