#include "DesignTemplates.hpp"
#include <algorithm>
#include <cmath>
#include <functional>

namespace BriansFurnishings {
namespace {

using D = FurnitureDesign;
constexpr double kDeg = 3.14159265358979323846 / 180;

struct Builder {
    const D& d;
    std::vector<Part> parts;

    double operator()(const char* id) const { return d.param(id); }
    int count(const char* id) const { return static_cast<int>(std::lround(d.param(id))); }
    bool on(const char* id) const { return d.param(id) > .5; }

    Part& add(std::string key, std::string name, std::string slot, PartShape shape, Vec3 center, Vec3 size, double edge = .25) {
        Part p;
        p.key = std::move(key);
        p.name = std::move(name);
        p.slot = std::move(slot);
        p.shape = shape;
        p.position = center;
        for (int i = 0; i < 3; ++i) p.size[i] = std::max(.3, size[i]);
        p.edge = edge;
        auto it = d.slots.find(p.slot);
        if (it != d.slots.end()) p.material = it->second;
        parts.push_back(std::move(p));
        return parts.back();
    }
    // A block given by its extents, which is how casework is measured.
    Part& block(std::string key, std::string name, std::string slot, double x0, double x1, double y0, double y1, double z0, double z1, double edge = .15) {
        return add(std::move(key), std::move(name), std::move(slot), PartShape::Block,
                   {(x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2}, {x1 - x0, y1 - y0, z1 - z0}, edge);
    }

    // A leg whose top centre sits at (x, top, z), leaning outwards by `splay`.
    void leg(const std::string& key, const std::string& name, const std::string& slot, int style, double x, double z, double top, double thick, double splay) {
        double ax = x == 0 ? 0 : (x > 0 ? splay : -splay), az = z == 0 ? 0 : (z > 0 ? -splay : splay);
        double sx = std::sin(ax * kDeg), cx = std::cos(ax * kDeg), sz = std::sin(az * kDeg), cz = std::cos(az * kDeg);
        double width = style == 3 ? std::max(1.4, thick * .38) : thick, foot = style == 0 ? .55 : style == 2 ? .6 : 1;
        bool roundLeg = style == 0 || style == 3;
        // A leaning foot rests on its rim, so it needs that much less length.
        double down = cx * cz, lift = width * foot * .5 * (roundLeg ? std::hypot(sx, cx * sz) : std::abs(sx) + std::abs(cx * sz));
        double len = (top - lift) / down;
        Part& p = add(key, name, slot, roundLeg ? PartShape::Round : PartShape::Block,
                      {x + sx * cz * len / 2, top - down * len / 2, z - sz * len / 2}, {width, len, width}, style == 3 ? .1 : .3);
        p.rotation = {az, 0, ax};
        p.taper = foot;
        p.role = PartRole::Leg;
    }
    void fourLegs(const std::string& slot, int style, double halfX, double halfZ, double top, double thick, double splay) {
        leg("leg.fl", "Front left leg", slot, style, -halfX, halfZ, top, thick, splay);
        leg("leg.fr", "Front right leg", slot, style, halfX, halfZ, top, thick, splay);
        leg("leg.bl", "Back left leg", slot, style, -halfX, -halfZ, top, thick, splay);
        leg("leg.br", "Back right leg", slot, style, halfX, -halfZ, top, thick, splay);
    }
    void handle(const std::string& key, const std::string& slot, int style, double x, double y, double z, double width, bool vertical = false) {
        if (style == 2) return;
        Part& p = style == 0
            ? add(key, "Knob", slot, PartShape::Round, {x, y, z + 1.2}, {2.8, 2.4, 2.8}, .5)
            : add(key, "Bar pull", slot, PartShape::Block, {x, y, z + 1.2}, vertical ? Vec3{1.2, width, 2.4} : Vec3{width, 1.2, 2.4}, .35);
        if (style == 0) p.rotation = {90, 0, 0};
        p.role = PartRole::Handle;
    }

    // An open box of panels between y0 and y1, divided into columns.
    void carcass(double w, double d_, double y0, double y1, double t, int columns, bool back, const std::string& slot) {
        double x = w / 2, z = d_ / 2;
        block("side.l", "Left side", slot, -x, -x + t, y0, y1, -z, z);
        block("side.r", "Right side", slot, x - t, x, y0, y1, -z, z);
        block("bottom", "Bottom panel", slot, -x + t, x - t, y0, y0 + t, -z, z);
        block("top", "Top panel", slot, -x + t, x - t, y1 - t, y1, -z, z);
        if (back) block("back", "Back panel", slot, -x + t, x - t, y0 + t, y1 - t, -z, -z + .8, .05);
        double inner = (w - t * (columns + 1)) / columns;
        for (int c = 1; c < columns; ++c) {
            double left = -x + t + c * (inner + t) - t;
            block("divider." + std::to_string(c), "Divider", slot, left, left + t, y0 + t, y1 - t, -z + (back ? .8 : 0), z);
        }
    }
    // A hollow base of four boards, set back at the front for toes.
    void plinth(double w, double d_, double h, double toe, const std::string& slot) {
        const double x = w / 2 - 2, z0 = -d_ / 2 + 1, z1 = d_ / 2 - toe, t = 1.8;
        block("plinth.f", "Plinth board", slot, -x, x, 0, h, z1 - t, z1);
        block("plinth.b", "Plinth board", slot, -x, x, 0, h, z0, z0 + t);
        block("plinth.l", "Plinth end", slot, -x, -x + t, 0, h, z0 + t, z1 - t);
        block("plinth.r", "Plinth end", slot, x - t, x, 0, h, z0 + t, z1 - t);
    }
    // Lifts or lowers a part until its top is at `y`.
    void raiseTo(Part& p, double y) { p.position.y += y - d.partBounds(p).max.y; }
    void shelf(const std::string& key, const std::string& slot, double x0, double x1, double y, double z0, double z1, double t) {
        block(key, "Shelf", slot, x0, x1, y - t / 2, y + t / 2, z0, z1).role = PartRole::Shelf;
    }
    void drawers(const std::string& key, const std::string& slot, const std::string& hw, int handleStyle, double x0, double x1, double y0, double y1, double front, int n) {
        const double gap = .3, h = (y1 - y0 - gap * (n + 1)) / n;
        for (int i = 0; i < n; ++i) {
            double top = y1 - gap - i * (h + gap);
            std::string k = key + "." + std::to_string(i);
            block(k, "Drawer front", slot, x0 + gap, x1 - gap, top - h, top, front - 2, front, .2).role = PartRole::Front;
            handle(k + ".pull", hw, handleStyle, (x0 + x1) / 2, top - h * (n > 1 || h < 30 ? .5 : .2), front, std::min(16.0, (x1 - x0) * .4));
        }
    }
    void door(const std::string& key, const std::string& slot, const std::string& hw, int handleStyle, double x0, double x1, double y0, double y1, double front, bool hingeLeft) {
        block(key, "Door", slot, x0 + .3, x1 - .3, y0 + .3, y1 - .3, front - 2, front, .2).role = PartRole::Front;
        double tall = y1 - y0;
        handle(key + ".pull", hw, handleStyle, hingeLeft ? x1 - 4 : x0 + 4, tall > 100 ? y0 + tall * .5 : y1 - std::min(12.0, tall * .3), front, std::min(22.0, tall * .35), true);
    }
};

ParamInfo len(std::string id, std::string label, double lo, double hi, double v, std::string group = "Size") { return {std::move(id), std::move(label), std::move(group), ParamKind::Length, lo, hi, v, {}}; }
ParamInfo ang(std::string id, std::string label, double lo, double hi, double v, std::string group = "Style") { return {std::move(id), std::move(label), std::move(group), ParamKind::Angle, lo, hi, v, {}}; }
ParamInfo num(std::string id, std::string label, double lo, double hi, double v, std::string group = "Layout") { return {std::move(id), std::move(label), std::move(group), ParamKind::Count, lo, hi, v, {}}; }
ParamInfo opt(std::string id, std::string label, std::vector<std::string> c, double v, std::string group = "Style") { double hi = static_cast<double>(c.size()) - 1; return {std::move(id), std::move(label), std::move(group), ParamKind::Choice, 0, hi, v, std::move(c)}; }
ParamInfo yes(std::string id, std::string label, bool v, std::string group = "Style") { return {std::move(id), std::move(label), std::move(group), ParamKind::Toggle, 0, 1, v ? 1.0 : 0.0, {}}; }

const std::vector<std::string> kLegs = {"Tapered", "Square", "Taper square", "Slim rod"};
const std::vector<std::string> kPulls = {"Knob", "Bar", "None"};

void table(Builder& b) {
    double w = b("width"), d = b("depth"), h = b("height"), t = b("top"), leg = b("leg"), inset = b("inset");
    Part& top = b.add("top", "Table top", "Top", PartShape::Block, {0, h - t / 2, 0}, {w, t, d}, std::min(.6, t * .3));
    top.corner = b("corner");
    top.role = PartRole::Top;
    double hx = w / 2 - inset - leg / 2, hz = d / 2 - inset - leg / 2, under = h - t;
    b.fourLegs("Base", b.count("legs"), hx, hz, under, leg, b("splay"));
    if (b.on("apron")) {
        double ah = b("apronHeight"), y0 = under - ah, at = 2.2, cut = leg * .3;
        b.block("apron.f", "Front apron", "Base", -hx + cut, hx - cut, y0, under, hz - at / 2, hz + at / 2);
        b.block("apron.b", "Back apron", "Base", -hx + cut, hx - cut, y0, under, -hz - at / 2, -hz + at / 2);
        b.block("apron.l", "Left apron", "Base", -hx - at / 2, -hx + at / 2, y0, under, -hz + cut, hz - cut);
        b.block("apron.r", "Right apron", "Base", hx - at / 2, hx + at / 2, y0, under, -hz + cut, hz - cut);
    }
    if (b.d.params.count("shelf") && b.on("shelf")) {
        double y = under * .32, out = std::tan(b("splay") * kDeg) * (under - y);
        Part& s = b.add("shelf", "Lower shelf", "Base", PartShape::Block, {0, y, 0}, {2 * (hx + out) + leg * .4, 2, 2 * (hz + out) + leg * .4});
        s.corner = std::min(b("corner"), 6.0);
        s.role = PartRole::Shelf;
    }
}

void roundTable(Builder& b) {
    double w = b("diameter"), h = b("height"), t = b("top"), under = h - t;
    Part& top = b.add("top", "Table top", "Top", PartShape::Round, {0, h - t / 2, 0}, {w, t, w}, std::min(.8, t * .35));
    top.role = PartRole::Top;
    int base = b.count("base");
    if (base == 0) {
        double foot = w * .52, column = b("leg") * 1.7;
        b.add("foot", "Base disc", "Base", PartShape::Round, {0, 1.5, 0}, {foot, 3, foot}, 1.2).role = PartRole::Leg;
        Part& c = b.add("column", "Column", "Base", PartShape::Round, {0, (under + 3) / 2, 0}, {column, under - 3, column}, .2);
        c.taper = 1.25;
        b.add("plate", "Mounting plate", "Base", PartShape::Round, {0, under - 1, 0}, {w * .36, 2, w * .36}, .3);
    } else if (base == 1) {
        double r = w * .29, k = b("leg");
        for (int i = 0; i < 2; ++i) {
            Part& p = b.add("panel." + std::to_string(i), "Base panel", "Base", PartShape::Block, {0, under / 2, 0}, {2 * r, under, k * .8}, .4);
            p.rotation.y = i ? -45 : 45;
            p.role = PartRole::Leg;
        }
    } else {
        double r = w * .27;
        b.fourLegs("Base", 0, r, r, under, b("leg"), 7);
        b.add("plate", "Support ring", "Base", PartShape::Round, {0, under - 2, 0}, {w * .62, 4, w * .62}, .4);
    }
}

void desk(Builder& b) {
    double w = b("width"), d = b("depth"), h = b("height"), t = b("top"), leg = b("leg"), under = h - t;
    Part& top = b.add("top", "Desk top", "Top", PartShape::Block, {0, h - t / 2, 0}, {w, t, d}, .4);
    top.corner = b("corner");
    top.role = PartRole::Top;
    double hx = w / 2 - 5 - leg / 2, hz = d / 2 - 5 - leg / 2;
    b.fourLegs("Base", b.count("legs"), hx, hz, under, leg, b("splay"));
    double bx = w / 2 - 9 - leg, bh = b("drawerHeight"), z = d / 2 - 6;
    int n = b.count("drawers");
    const double board = 1.6, front = z - 2.05;
    b.block("case.b", "Drawer case bottom", "Drawers", -bx, bx, under - bh, under - bh + board, -z, front);
    b.block("case.r", "Drawer case back", "Drawers", -bx, bx, under - bh + board, under, -z, -z + board);
    for (int i = 0; i <= n; ++i) {
        double x = std::clamp(-bx + 2 * bx * i / n - board / 2, -bx, bx - board);
        b.block("divider." + std::to_string(i), "Drawer case side", "Drawers", x, x + board, under - bh + board, under, -z + board, front);
    }
    for (int i = 0; i < n; ++i)
        b.drawers("drawer." + std::to_string(i), "Drawers", "Handles", b.count("pulls"), -bx + 2 * bx * i / n, -bx + 2 * bx * (i + 1) / n, under - bh, under, z, 1);
    if (b.on("hutch")) {
        double hh = 26, hd = 22, z0 = -d / 2 + 1, x = w / 2 - 2;
        b.block("hutch.l", "Hutch side", "Top", -x, -x + 2, h, h + hh, z0, z0 + hd);
        b.block("hutch.r", "Hutch side", "Top", x - 2, x, h, h + hh, z0, z0 + hd);
        b.block("hutch.t", "Hutch shelf", "Top", -x, x, h + hh, h + hh + 2, z0, z0 + hd).role = PartRole::Shelf;
    }
}

void nightstand(Builder& b) {
    double w = b("width"), d = b("depth"), h = b("height"), lh = b("legHeight"), t = 2;
    b.carcass(w, d, lh, h, t, 1, true, "Case");
    int n = b.count("drawers");
    double y0 = lh + t, y1 = h - t, x = w / 2 - t, split = b.on("open") && n ? y0 + (y1 - y0) * .42 : y0;
    if (b.on("open") && n) b.shelf("mid", "Case", -x, x, split, -d / 2 + .8, d / 2, t);
    if (n) b.drawers("drawer", "Fronts", "Handles", b.count("pulls"), -x, x, split + (split > y0 ? t / 2 : 0), y1, d / 2, n);
    b.fourLegs("Legs", b.count("legs"), w / 2 - 5, d / 2 - 5, lh, 3.6, b("splay"));
}

void chair(Builder& b) {
    double w = b("width"), d = b("depth"), sh = b("seatHeight"), h = b("height"), leg = b("leg"), lean = b("lean");
    bool soft = b.on("cushion");
    double board = 2.4, pad = soft ? 5 : 0, seatTop = sh - pad * .7, under = seatTop - board;
    Part& seat = b.add("seat", "Seat", "Frame", PartShape::Block, {0, seatTop - board / 2, 0}, {w, board, d}, .8);
    seat.corner = 5;
    seat.role = PartRole::Seat;
    if (soft) {
        Part& c = b.add("pad", "Seat pad", "Upholstery", PartShape::Cushion, {0, seatTop + pad * .42, .5}, {w - 1.5, pad, d - 2}, 1);
        c.corner = 5;
        c.role = PartRole::Soft;
    }
    double hx = w / 2 - leg / 2 - 1.5, hz = d / 2 - leg / 2 - 1.5;
    b.fourLegs("Frame", b.count("legs"), hx, hz, under, leg, b("splay"));
    b.block("rail.f", "Front rail", "Frame", -hx, hx, under - 4.5, under, hz - 1, hz + 1);
    b.block("rail.b", "Back rail", "Frame", -hx, hx, under - 4.5, under, -hz - 1, -hz + 1);
    b.block("rail.l", "Side rail", "Frame", -hx - 1, -hx + 1, under - 4.5, under, -hz, hz);
    b.block("rail.r", "Side rail", "Frame", hx - 1, hx + 1, under - 4.5, under, -hz, hz);

    double s = std::sin(lean * kDeg), c = std::cos(lean * kDeg), tall = (h - seatTop + .6 - 1.5 * s) / c;
    double bz = -d / 2 + 2.2;
    auto place = [&](Part& p, double along) { p.position.y = seatTop - .6 + along * c; p.position.z = bz - along * s; p.rotation.x = -lean; };
    for (int i = -1; i <= 1; i += 2) {
        Part& post = b.add(i < 0 ? "post.l" : "post.r", "Back post", "Frame", PartShape::Round, {i * (w / 2 - 2.5), 0, 0}, {3, tall, 3}, .8);
        place(post, tall / 2);
    }
    int style = b.count("back");
    if (style == 0) {
        for (int i = 0; i < 5; ++i) {
            Part& p = b.add("spindle." + std::to_string(i), "Spindle", "Frame", PartShape::Round, {(i - 2) * (w - 8) / 5.6, 0, 0}, {1.5, tall - 5, 1.5}, .2);
            place(p, (tall - 5) / 2);
        }
        Part& crest = b.add("crest", "Top rail", "Frame", PartShape::Block, {0, 0, 0}, {w - 2, 7, 2.4}, .9);
        place(crest, tall - 4.2);
    } else if (style == 1) {
        for (int i = 0; i < 3; ++i) {
            Part& p = b.add("slat." + std::to_string(i), "Back slat", "Frame", PartShape::Block, {0, 0, 0}, {w - 6, 5.5, 1.8}, .7);
            place(p, tall - 4 - i * std::min(11.0, (tall - 8) / 3));
        }
    } else {
        double ph = std::max(8.0, tall * .56);
        Part& p = b.add("panel", "Back pad", "Upholstery", PartShape::Cushion, {0, 0, 0}, {w - 3, 5, ph}, 1);
        place(p, tall - ph / 2 - .5);
        p.rotation.x = 90 - lean;
        p.corner = 5;
        p.role = PartRole::Soft;
    }
}

void sofa(Builder& b) {
    int n = b.count("seats");
    double arm = b("arm"), w = n * b("seatWidth") + 2 * arm, d = b("depth"), h = b("height"), sh = b("seatHeight");
    double lh = b("legHeight"), cush = b("cushion"), backT = 15, armH = b("armHeight");
    double deck = std::max(lh + 6, sh - cush * .86), z = d / 2, x = w / 2;
    Part& base = b.add("base", "Seat deck", "Upholstery", PartShape::Block, {0, (lh + deck) / 2, 0}, {w - 2, deck - lh, d - 2}, 2.2);
    base.role = PartRole::Soft;
    for (int i = -1; i <= 1; i += 2) {
        Part& p = b.add(i < 0 ? "arm.l" : "arm.r", i < 0 ? "Left arm" : "Right arm", "Upholstery", PartShape::Block, {i * (x - arm / 2), (lh + armH) / 2, 0}, {arm, armH - lh, d}, std::min(arm * .42, b("soft")));
        p.corner = p.edge;
        p.role = PartRole::Soft;
    }
    double backTop = std::max(armH, h - 7);
    Part& bk = b.add("back", "Back frame", "Upholstery", PartShape::Block, {0, (lh + backTop) / 2, -z + backT / 2}, {w - 2 * arm + 1, backTop - lh, backT}, std::min(6.0, b("soft")));
    bk.corner = 1;
    bk.role = PartRole::Soft;
    double inner = w - 2 * arm, each = inner / n, seatD = d - backT + 1.5;
    // Leaning back 11 degrees, sized so its top edge lands on the overall height
    double backH = std::max(16.0, (h - (deck + cush * .72) - 14 * std::sin(11 * kDeg)) / std::cos(11 * kDeg));
    for (int i = 0; i < n; ++i) {
        double cx = -inner / 2 + each * (i + .5);
        Part& s = b.add("seat." + std::to_string(i), "Seat cushion", "Cushions", PartShape::Cushion, {cx, deck + cush * .42, z - seatD / 2 + .5}, {each - .4, cush, seatD}, 1);
        s.corner = 5;
        s.role = PartRole::Seat;
        Part& c = b.add("rest." + std::to_string(i), "Back cushion", "Cushions", PartShape::Cushion, {cx, h, -z + backT + 6.5}, {each - .8, 19, backH}, 1);
        c.rotation.x = 79;
        c.corner = 7;
        b.raiseTo(c, h);
        c.role = PartRole::Soft;
    }
    if (b.on("pillows")) {
        for (int i = -1; i <= 1; i += 2) {
            Part& p = b.add(i < 0 ? "pillow.l" : "pillow.r", "Throw pillow", "Pillows", PartShape::Cushion, {i * (inner / 2 - 19), sh + 17, -z + backT + 24}, {37, 14, 37}, 1);
            p.rotation = {70, 0, i * -7.0};
            p.corner = 5;
            b.raiseTo(p, std::min(sh + 37, h - 2));
            p.role = PartRole::Soft;
        }
    }
    b.fourLegs("Legs", b.count("legs"), x - 8, z - 8, lh + 1, 4.6, 8);
}

void bench(Builder& b) {
    double w = b("width"), d = b("depth"), h = b("height"), leg = b("leg"), pad = b.on("cushion") ? b("pad") : 0, t = b("top");
    double top = h - pad * .82;
    Part& s = b.add("top", "Seat board", "Frame", PartShape::Block, {0, top - t / 2, 0}, {w, t, d}, .6);
    s.corner = 3;
    s.role = pad > 0 ? PartRole::General : PartRole::Seat;
    if (pad > 0) {
        Part& c = b.add("pad", "Seat cushion", "Upholstery", PartShape::Cushion, {0, top + pad * .42, 0}, {w - 1, pad, d - 1}, 1);
        c.corner = 4;
        c.role = PartRole::Seat;
    }
    int style = b.count("legs");
    if (style == 4) {
        for (int i = -1; i <= 1; i += 2) b.block(i < 0 ? "slab.l" : "slab.r", "End panel", "Frame", i * (w / 2 - 14) - leg / 2, i * (w / 2 - 14) + leg / 2, 0, top - t, -d / 2 + 2, d / 2 - 2, .4).role = PartRole::Leg;
        b.block("stretcher", "Stretcher", "Frame", -w / 2 + 14, w / 2 - 14, (top - t) * .5, (top - t) * .5 + 7, -1.4, 1.4);
    } else {
        b.fourLegs("Frame", style, w / 2 - 9, d / 2 - 6, top - t, leg, b("splay"));
        b.block("rail", "Centre rail", "Frame", -w / 2 + 10, w / 2 - 10, top - t - 5, top - t, -1.5, 1.5);
    }
}

void stool(Builder& b) {
    double w = b("diameter"), h = b("height"), leg = b("leg"), splay = b("splay"), pad = b.on("cushion") ? 6 : 0, t = 3.2, top = h - pad * .85, under = top - t;
    Part& s = b.add("seat", "Seat", "Frame", PartShape::Round, {0, top - t / 2, 0}, {w, t, w}, 1);
    s.role = PartRole::Seat;
    if (pad > 0) b.add("pad", "Seat pad", "Upholstery", PartShape::Round, {0, top + pad * .45, 0}, {w - 1, pad, w - 1}, 2.6).role = PartRole::Seat;
    double r = w * .27;
    b.fourLegs("Frame", b.count("legs"), r, r, under, leg, splay);
    double y = std::min(b("rest"), under - 6), at = r + std::tan(splay * kDeg) * (under - y);
    const char* names[4] = {"rest.f", "rest.b", "rest.l", "rest.r"};
    for (int i = 0; i < 4; ++i) {
        bool front = i < 2;
        double side = i % 2 ? -1 : 1, yy = front ? y : y + 5, half = front ? at : r + std::tan(splay * kDeg) * (under - yy);
        Part& p = b.add(names[i], front ? "Foot rest" : "Side stretcher", "Foot rest", PartShape::Round, front ? Vec3{0, yy, side * half} : Vec3{-side * half, yy, 0}, {2, 2 * half, 2}, .2);
        p.rotation = front ? Vec3{0, 0, 90} : Vec3{90, 0, 0};
    }
}

void bed(Builder& b) {
    static const double sizes[5][2] = {{97, 191}, {137, 191}, {152, 203}, {193, 203}, {183, 213}};
    int k = std::clamp(b.count("size"), 0, 4);
    double mw = sizes[k][0], ml = sizes[k][1], rail = 3.5, w = mw + 2 * rail + 1, l = ml + rail + 1;
    double ph = b("platform"), rh = b("rail"), z0 = -l / 2, z1 = l / 2, hh = b("headboard"), ht = b.count("style") == 1 ? 10 : 4;
    b.block("rail.l", "Side rail", "Frame", -w / 2, -w / 2 + rail, ph - rh, ph, z0, z1, .6);
    b.block("rail.r", "Side rail", "Frame", w / 2 - rail, w / 2, ph - rh, ph, z0, z1, .6);
    b.block("rail.f", "Foot rail", "Frame", -w / 2 + rail, w / 2 - rail, ph - rh, ph, z1 - rail, z1, .6);
    b.block("beam", "Centre beam", "Frame", -4, 4, ph - rh, ph - 7, z0, z1 - rail);
    b.leg("beam.leg", "Centre leg", "Legs", 1, 0, 0, ph - rh + .5, 5, 0);
    for (int i = 0; i < 12; ++i) {
        double z = z0 + 8 + i * (l - rail - 14) / 11.5;
        b.block("slat." + std::to_string(i), "Mattress slat", "Frame", -w / 2 + rail, w / 2 - rail, ph - 7, ph - 5, z - 3.5, z + 3.5);
    }
    b.fourLegs("Legs", b.count("legs"), w / 2 - 3, l / 2 - 5, ph - rh + 1, 5.5, 4);
    double hz = z0 - ht / 2;
    if (b.count("style") == 0) {
        Part& p = b.add("head", "Headboard", "Headboard", PartShape::Block, {0, (hh + ph - rh) / 2, hz}, {w + 4, hh - ph + rh, ht}, 1);
        p.role = PartRole::General;
    } else if (b.count("style") == 1) {
        int n = std::max(2, static_cast<int>(std::lround(w / 32)));
        double pw = (w + 4) / n, bottom = ph - rh;
        for (int i = 0; i < n; ++i) {
            Part& p = b.add("head." + std::to_string(i), "Headboard channel", "Headboard", PartShape::Block, {-(w + 4) / 2 + pw * (i + .5), (hh + bottom) / 2, hz}, {pw, hh - bottom, ht}, 4);
            p.corner = 4;
            p.role = PartRole::Soft;
        }
    } else {
        for (int i = -1; i <= 1; i += 2) b.block(i < 0 ? "post.l" : "post.r", "Headboard post", "Headboard", i * (w / 2) - 2.5, i * (w / 2) + 2.5, 0, hh, hz - 2.5, z0, .6).role = PartRole::Leg;
        b.block("head.top", "Top rail", "Headboard", -w / 2 + 2.5, w / 2 - 2.5, hh - 9, hh - 1, hz - 1.6, hz + 1.6, .6);
        b.block("head.low", "Lower rail", "Headboard", -w / 2 + 2.5, w / 2 - 2.5, ph - 4, ph + 3, hz - 1.6, hz + 1.6, .6);
        int n = static_cast<int>(w / 11);
        for (int i = 0; i < n; ++i) {
            double x = -w / 2 + w * (i + 1) / (n + 1);
            b.block("head.slat." + std::to_string(i), "Headboard slat", "Headboard", x - 1.6, x + 1.6, ph + 2, hh - 8, hz - .8, hz + .8, .3);
        }
    }
    if (b.on("mattress")) {
        double mt = b("mattressHeight"), y = ph - 5;
        Part& m = b.add("mattress", "Mattress", "Mattress", PartShape::Block, {0, y + mt / 2, z0 + ml / 2 + .5}, {mw, mt, ml}, 4.5);
        m.corner = 8;
        m.role = PartRole::Soft;
        Part& c = b.add("duvet", "Duvet", "Bedding", PartShape::Block, {0, y + mt * .62 + 1.6, z0 + ml * .64}, {mw + 6, mt * .76 + 5, ml * .70}, 4.6);
        c.corner = 9;
        c.role = PartRole::Soft;
        int pillows = mw > 110 ? 2 : 1;
        for (int i = 0; i < pillows; ++i) {
            Part& p = b.add("pillow." + std::to_string(i), "Pillow", "Mattress", PartShape::Cushion, {pillows == 1 ? 0 : (i - .5) * mw * .48, y + mt + 7, z0 + 27}, {std::min(68.0, mw * .44), 17, 44}, 1);
            p.rotation.x = 14;
            p.corner = 9;
            p.role = PartRole::Soft;
        }
    }
}

void bookcase(Builder& b) {
    double w = b("width"), d = b("depth"), h = b("height"), t = b("panel"), lh = b("legHeight");
    int columns = b.count("columns"), shelves = b.count("shelves");
    bool plinth = b.count("base") == 0;
    b.carcass(w, d, lh, h, t, columns, b.on("back"), "Case");
    double inner = (w - t * (columns + 1)) / columns, y0 = lh + t, y1 = h - t, z0 = -d / 2 + (b.on("back") ? .8 : 0);
    int doors = b.on("doors") && shelves > 0 ? 1 : 0;
    for (int c = 0; c < columns; ++c) {
        double x0 = -w / 2 + t + c * (inner + t);
        for (int s = 1; s <= shelves; ++s) b.shelf("shelf." + std::to_string(c) + "." + std::to_string(s), "Shelves", x0, x0 + inner, y0 + (y1 - y0) * s / (shelves + 1), z0, d / 2 - (doors && s == 1 ? 2.1 : .5), t);
        if (doors) {
            double top = y0 + (y1 - y0) * std::min(2, shelves) / (shelves + 1) - t / 2;
            std::string k = "door." + std::to_string(c);
            if (inner > 55) {
                b.door(k + "a", "Shelves", "Handles", b.count("pulls"), x0, x0 + inner / 2, y0, top, d / 2, true);
                b.door(k + "b", "Shelves", "Handles", b.count("pulls"), x0 + inner / 2, x0 + inner, y0, top, d / 2, false);
            } else b.door(k, "Shelves", "Handles", b.count("pulls"), x0, x0 + inner, y0, top, d / 2, c % 2 == 0);
        }
    }
    if (plinth) b.plinth(w, d, lh, 3, "Case");
    else b.fourLegs("Case", b.count("base") == 1 ? 0 : 3, w / 2 - 5, d / 2 - 5, lh, 4, 0);
}

void mediaConsole(Builder& b) {
    double w = b("width"), d = b("depth"), h = b("height"), lh = b("legHeight"), t = 2.2;
    int n = b.count("sections");
    b.carcass(w, d, lh, h, t, n, true, "Case");
    double inner = (w - t * (n + 1)) / n, y0 = lh + t, y1 = h - t;
    int layout = b.count("layout");
    for (int i = 0; i < n; ++i) {
        double x0 = -w / 2 + t + i * (inner + t), x1 = x0 + inner;
        std::string k = std::to_string(i);
        bool edge = i == 0 || i == n - 1, open = layout == 3 || (layout == 2 && !edge);
        if (open) b.shelf("shelf." + k, "Case", x0, x1, (y0 + y1) / 2, -d / 2 + .8, d / 2 - 2, 1.8);
        else if (layout == 1) b.drawers("drawer." + k, "Fronts", "Handles", b.count("pulls"), x0, x1, y0, y1, d / 2, 2);
        else b.door("door." + k, "Fronts", "Handles", b.count("pulls"), x0, x1, y0, y1, d / 2, i % 2 == 0);
    }
    b.fourLegs("Legs", b.count("legs"), w / 2 - 14, d / 2 - 7, lh, 4, b("splay"));
}

void dresser(Builder& b) {
    double w = b("width"), d = b("depth"), h = b("height"), lh = b("legHeight"), t = 2.2, over = 1.2, y1 = h - 2.6;
    int columns = b.count("columns");
    b.carcass(w, d, lh, y1, t, columns, true, "Case");
    Part& top = b.block("cap", "Top", "Top", -w / 2 - over, w / 2 + over, y1, h, -d / 2, d / 2 + over, .5);
    top.corner = .8;
    top.role = PartRole::Top;
    double inner = (w - t * (columns + 1)) / columns;
    for (int c = 0; c < columns; ++c) {
        double x0 = -w / 2 + t + c * (inner + t);
        b.drawers("drawer." + std::to_string(c), "Fronts", "Handles", b.count("pulls"), x0, x0 + inner, lh + t, y1 - t, d / 2, b.count("rows"));
    }
    b.fourLegs("Legs", b.count("legs"), w / 2 - 7, d / 2 - 7, lh, 4.4, b("splay"));
}

void wardrobe(Builder& b) {
    double w = b("width"), d = b("depth"), h = b("height"), t = 2.2, lh = b("legHeight");
    int n = b.count("doors");
    bool low = b.on("drawers");
    double board = std::max(t, (w - 2 * t) / 40);   // wide shelves need thicker boards
    b.carcass(w, d, lh, h, t, 1, true, "Case");
    double x = w / 2 - t, y0 = lh + t, split = low ? y0 + 26 : y0, each = 2 * x / n;
    if (low) {
        b.shelf("deck", "Case", -x, x, split, -d / 2 + .8, d / 2 - 2.1, board);
        int m = std::max(1, n / 2);
        for (int i = 0; i < m; ++i) b.drawers("drawer." + std::to_string(i), "Fronts", "Handles", b.count("pulls"), -x + 2 * x * i / m, -x + 2 * x * (i + 1) / m, y0, split, d / 2, 1);
    }
    b.shelf("hat", "Case", -x, x, h - 34, -d / 2 + .8, d / 2 - 2.1, board);
    Part& r = b.add("rail", "Hanging rail", "Handles", PartShape::Round, {0, h - 42, -1}, {2.6, 2 * x, 2.6}, .1);
    r.rotation.z = 90;
    for (int i = 0; i < n; ++i) b.door("door." + std::to_string(i), "Fronts", "Handles", b.count("pulls"), -x + each * i, -x + each * (i + 1), split, h - t, d / 2, i % 2 == 0);
    b.plinth(w, d, lh, 4, "Case");
}

struct Entry { TemplateInfo info; std::function<void(Builder&)> build; };

const std::vector<Entry>& entries() {
    auto dims = [](double w, double w0, double w1, double d, double d0, double d1, double h, double h0, double h1) {
        return std::vector<ParamInfo>{len("width", "Width", w0, w1, w), len("depth", "Depth", d0, d1, d), len("height", "Height", h0, h1, h)};
    };
    auto plus = [](std::vector<ParamInfo> a, std::vector<ParamInfo> b) { a.insert(a.end(), b.begin(), b.end()); return a; };
    static const std::vector<Entry> all = {
        {{"dining-table", "Dining Table", "Tables", "Seats six to eight around a solid top",
          plus(dims(200, 100, 320, 95, 60, 140, 75, 60, 110),
               {len("top", "Top thickness", 1.5, 8, 3.4), len("corner", "Corner radius", 0, 60, 6, "Style"), opt("legs", "Leg style", kLegs, 0), len("leg", "Leg thickness", 3, 14, 7, "Style"),
                len("inset", "Leg inset", 0, 30, 7, "Style"), ang("splay", "Leg angle", 0, 14, 5), yes("apron", "Apron", true), len("apronHeight", "Apron height", 4, 14, 7, "Style")}),
          {{"Top", BF_MAT_SOLID_WALNUT}, {"Base", BF_MAT_SOLID_WALNUT}}}, table},
        {{"round-table", "Round Table", "Tables", "Pedestal, cross or four-leg base",
          {len("diameter", "Diameter", 60, 180, 120), len("height", "Height", 45, 110, 75), len("top", "Top thickness", 1.5, 6, 2.6), opt("base", "Base", {"Pedestal", "Cross panels", "Four legs"}, 0), len("leg", "Base thickness", 3, 14, 7, "Style")},
          {{"Top", BF_MAT_CARRARA}, {"Base", BF_MAT_BLACK_STEEL}}}, roundTable},
        {{"coffee-table", "Coffee Table", "Tables", "Low, soft-cornered, with a shelf below",
          plus(dims(120, 60, 180, 65, 40, 120, 38, 25, 55),
               {len("top", "Top thickness", 1.5, 8, 3), len("corner", "Corner radius", 0, 60, 30, "Style"), opt("legs", "Leg style", kLegs, 0), len("leg", "Leg thickness", 2.5, 12, 5, "Style"),
                len("inset", "Leg inset", 0, 30, 9, "Style"), ang("splay", "Leg angle", 0, 14, 7), yes("apron", "Apron", false), len("apronHeight", "Apron height", 3, 10, 5, "Style"), yes("shelf", "Lower shelf", true)}),
          {{"Top", BF_MAT_WHITE_OAK}, {"Base", BF_MAT_WHITE_OAK}}}, table},
        {{"desk", "Writing Desk", "Tables", "A drawer or three and room for your knees",
          plus(dims(140, 90, 220, 68, 45, 100, 75, 65, 85),
               {len("top", "Top thickness", 1.5, 6, 2.6), len("corner", "Corner radius", 0, 20, 3, "Style"), opt("legs", "Leg style", kLegs, 2), len("leg", "Leg thickness", 3, 10, 5, "Style"), ang("splay", "Leg angle", 0, 12, 3),
                num("drawers", "Drawers", 1, 4, 3), len("drawerHeight", "Drawer height", 8, 18, 11, "Layout"), opt("pulls", "Handles", kPulls, 0), yes("hutch", "Hutch shelf", false)}),
          {{"Top", BF_MAT_CHERRY}, {"Base", BF_MAT_CHERRY}, {"Drawers", BF_MAT_CHERRY}, {"Handles", BF_MAT_BRUSHED_BRASS}}}, desk},
        {{"dining-chair", "Dining Chair", "Seating", "Spindle, slat or padded back",
          {len("width", "Width", 38, 60, 46), len("depth", "Depth", 38, 58, 46), len("height", "Overall height", 65, 115, 82), len("seatHeight", "Seat height", 38, 55, 46),
           opt("back", "Back style", {"Spindles", "Slats", "Padded"}, 0), ang("lean", "Back angle", 0, 20, 10), opt("legs", "Leg style", kLegs, 0), len("leg", "Leg thickness", 2.5, 6, 3.8, "Style"), ang("splay", "Leg angle", 0, 12, 5), yes("cushion", "Seat pad", true)},
          {{"Frame", BF_MAT_WHITE_OAK}, {"Upholstery", BF_MAT_LINEN_OAT}}}, chair},
        {{"armchair", "Armchair", "Seating", "One deep seat, soft arms",
          {num("seats", "Seats", 1, 4, 1), len("seatWidth", "Seat width", 48, 100, 60), len("depth", "Depth", 70, 115, 86), len("height", "Overall height", 65, 110, 82), len("seatHeight", "Seat height", 34, 55, 44),
           len("arm", "Arm width", 8, 35, 17, "Style"), len("armHeight", "Arm height", 45, 80, 62, "Style"), len("cushion", "Cushion height", 8, 26, 17, "Style"), len("soft", "Softness", .5, 9, 7.5, "Style"),
           len("legHeight", "Leg height", 3, 25, 15, "Style"), opt("legs", "Leg style", kLegs, 0), yes("pillows", "Throw pillows", false)},
          {{"Upholstery", BF_MAT_BOUCLE_IVORY}, {"Cushions", BF_MAT_BOUCLE_IVORY}, {"Pillows", BF_MAT_VELVET_RUST}, {"Legs", BF_MAT_SOLID_WALNUT}}}, sofa},
        {{"sofa", "Sofa", "Seating", "Two to four seats, sized to your room",
          {num("seats", "Seats", 1, 4, 3), len("seatWidth", "Seat width", 48, 100, 66), len("depth", "Depth", 75, 125, 94), len("height", "Overall height", 65, 105, 84), len("seatHeight", "Seat height", 34, 55, 44),
           len("arm", "Arm width", 8, 35, 16, "Style"), len("armHeight", "Arm height", 45, 80, 60, "Style"), len("cushion", "Cushion height", 8, 26, 18, "Style"), len("soft", "Softness", .5, 9, 6, "Style"),
           len("legHeight", "Leg height", 3, 25, 14, "Style"), opt("legs", "Leg style", kLegs, 0), yes("pillows", "Throw pillows", true)},
          {{"Upholstery", BF_MAT_VELVET_FOREST}, {"Cushions", BF_MAT_VELVET_FOREST}, {"Pillows", BF_MAT_LINEN_OAT}, {"Legs", BF_MAT_SOLID_WALNUT}}}, sofa},
        {{"bench", "Bench", "Seating", "For a hallway, a table or the end of a bed",
          {len("width", "Width", 60, 220, 125), len("depth", "Depth", 25, 60, 38), len("height", "Height", 35, 60, 46), len("top", "Board thickness", 2, 7, 3), opt("legs", "Leg style", {"Tapered", "Square", "Taper square", "Slim rod", "End panels"}, 4),
           len("leg", "Leg thickness", 2.5, 9, 4, "Style"), ang("splay", "Leg angle", 0, 14, 6), yes("cushion", "Cushion", true), len("pad", "Cushion height", 3, 12, 7, "Style")},
          {{"Frame", BF_MAT_TEAK}, {"Upholstery", BF_MAT_LEATHER_COGNAC}}}, bench},
        {{"bar-stool", "Bar Stool", "Seating", "Counter or bar height, with a foot rest",
          {len("height", "Seat height", 45, 82, 66), len("diameter", "Seat diameter", 28, 48, 35), len("rest", "Foot rest height", 10, 40, 22, "Layout"), opt("legs", "Leg style", kLegs, 0), len("leg", "Leg thickness", 2.5, 6, 3.6, "Style"), ang("splay", "Leg angle", 2, 14, 8), yes("cushion", "Seat pad", true)},
          {{"Frame", BF_MAT_EBONIZED_ASH}, {"Upholstery", BF_MAT_LEATHER_COGNAC}, {"Foot rest", BF_MAT_BRUSHED_BRASS}}}, stool},
        {{"bed", "Platform Bed", "Bedroom", "Twin to California king, three headboards",
          {opt("size", "Mattress", {"Twin", "Full", "Queen", "King", "Cal king"}, 2, "Size"), len("headboard", "Headboard height", 60, 160, 108), len("platform", "Platform height", 20, 45, 32), len("rail", "Rail height", 10, 28, 17),
           opt("style", "Headboard", {"Panel", "Channelled", "Slatted"}, 1), opt("legs", "Leg style", kLegs, 0), yes("mattress", "Show mattress", true), len("mattressHeight", "Mattress height", 15, 40, 26, "Style")},
          {{"Frame", BF_MAT_WHITE_OAK}, {"Headboard", BF_MAT_LINEN_OAT}, {"Legs", BF_MAT_WHITE_OAK}, {"Mattress", BF_MAT_PAINT_WHITE}, {"Bedding", BF_MAT_BOUCLE_IVORY}}}, bed},
        {{"nightstand", "Nightstand", "Bedroom", "A drawer, a shelf, slim legs",
          plus(dims(48, 30, 80, 40, 28, 55, 56, 35, 80),
               {num("drawers", "Drawers", 0, 4, 1), yes("open", "Open shelf", true, "Layout"), len("legHeight", "Leg height", 5, 35, 17, "Style"), opt("legs", "Leg style", kLegs, 0), ang("splay", "Leg angle", 0, 12, 5), opt("pulls", "Handles", kPulls, 0)}),
          {{"Case", BF_MAT_SOLID_WALNUT}, {"Fronts", BF_MAT_SOLID_WALNUT}, {"Legs", BF_MAT_SOLID_WALNUT}, {"Handles", BF_MAT_BRUSHED_BRASS}}}, nightstand},
        {{"dresser", "Dresser", "Bedroom", "Rows and columns of drawers",
          plus(dims(140, 60, 200, 48, 35, 65, 80, 50, 140),
               {num("columns", "Columns", 1, 4, 2), num("rows", "Rows", 1, 7, 3), len("legHeight", "Leg height", 4, 30, 15, "Style"), opt("legs", "Leg style", kLegs, 0), ang("splay", "Leg angle", 0, 12, 4), opt("pulls", "Handles", kPulls, 1)}),
          {{"Case", BF_MAT_WHITE_OAK}, {"Top", BF_MAT_WHITE_OAK}, {"Fronts", BF_MAT_PAINT_SAGE}, {"Legs", BF_MAT_WHITE_OAK}, {"Handles", BF_MAT_BRUSHED_BRASS}}}, dresser},
        {{"wardrobe", "Wardrobe", "Bedroom", "Hanging space, a hat shelf and drawers",
          plus(dims(140, 60, 260, 60, 45, 75, 210, 160, 260),
               {num("doors", "Doors", 1, 6, 3), yes("drawers", "Lower drawers", true, "Layout"), len("legHeight", "Plinth height", 4, 20, 8, "Style"), opt("pulls", "Handles", kPulls, 1)}),
          {{"Case", BF_MAT_PAINT_NAVY}, {"Fronts", BF_MAT_PAINT_NAVY}, {"Handles", BF_MAT_BRUSHED_BRASS}}}, wardrobe},
        {{"bookcase", "Bookcase", "Storage", "Any number of shelves and columns",
          plus(dims(100, 40, 260, 32, 18, 60, 195, 60, 270),
               {num("shelves", "Shelves", 0, 9, 4), num("columns", "Columns", 1, 6, 1), len("panel", "Panel thickness", 1.5, 5, 2.4, "Style"), yes("back", "Back panel", true), yes("doors", "Lower doors", false, "Layout"),
                opt("base", "Base", {"Plinth", "Tapered legs", "Slim legs"}, 0), len("legHeight", "Base height", 3, 30, 7, "Style"), opt("pulls", "Handles", kPulls, 0)}),
          {{"Case", BF_MAT_MAPLE}, {"Shelves", BF_MAT_MAPLE}, {"Handles", BF_MAT_BLACK_STEEL}}}, bookcase},
        {{"media-console", "Media Console", "Storage", "Low and long, open or closed",
          plus(dims(180, 90, 280, 42, 30, 60, 55, 35, 90),
               {num("sections", "Sections", 2, 6, 4), opt("layout", "Fronts", {"Doors", "Drawers", "Doors + open", "Open"}, 2, "Layout"), len("legHeight", "Leg height", 4, 30, 15, "Style"), opt("legs", "Leg style", kLegs, 0), ang("splay", "Leg angle", 0, 12, 6), opt("pulls", "Handles", kPulls, 0)}),
          {{"Case", BF_MAT_TEAK}, {"Fronts", BF_MAT_TEAK}, {"Legs", BF_MAT_TEAK}, {"Handles", BF_MAT_BLACK_STEEL}}}, mediaConsole},
    };
    return all;
}

} // namespace

const std::vector<TemplateInfo>& furnitureTemplates() {
    static const std::vector<TemplateInfo> infos = [] {
        std::vector<TemplateInfo> v;
        for (const auto& e : entries()) v.push_back(e.info);
        return v;
    }();
    return infos;
}

const TemplateInfo* findTemplate(const std::string& id) {
    for (const auto& t : furnitureTemplates())
        if (t.id == id) return &t;
    return nullptr;
}

std::vector<Part> buildTemplateParts(const FurnitureDesign& design) {
    for (const auto& e : entries())
        if (e.info.id == design.templateId) {
            Builder b{design, {}};
            e.build(b);
            return std::move(b.parts);
        }
    return {};
}

} // namespace BriansFurnishings
