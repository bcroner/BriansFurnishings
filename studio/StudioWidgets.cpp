#include "StudioWidgets.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

extern const unsigned char kFigtreeRegular[];
extern const unsigned int kFigtreeRegularSize;
extern const unsigned char kFigtreeSemiBold[];
extern const unsigned int kFigtreeSemiBoldSize;

namespace BriansFurnishings::Studio {

Fonts& fonts() { static Fonts f; return f; }

void loadFonts() {
    if (fonts().regular) return;
    ImGuiIO& io = ImGui::GetIO();
    if (io.Fonts->Fonts.empty()) io.Fonts->AddFontDefault();   // the rest of the editor keeps its own
    ImFontConfig config;
    config.FontDataOwnedByAtlas = false;
    config.OversampleH = 2;
    auto add = [&](const unsigned char* data, unsigned size) { return io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(data), static_cast<int>(size), 15, &config); };
    fonts().regular = add(kFigtreeRegular, kFigtreeRegularSize);
    fonts().semibold = add(kFigtreeSemiBold, kFigtreeSemiBoldSize);
}

static int themeColors = 0, themeVars = 0;

void pushTheme() {
    auto color = [](ImGuiCol c, ImU32 v) { ImGui::PushStyleColor(c, v); ++themeColors; };
    auto var1 = [](ImGuiStyleVar v, float x) { ImGui::PushStyleVar(v, x); ++themeVars; };
    auto var2 = [](ImGuiStyleVar v, ImVec2 x) { ImGui::PushStyleVar(v, x); ++themeVars; };
    ImGui::PushFont(fonts().regular, 15);
    const ImU32 soft = IM_COL32(243, 244, 247, 255), softer = IM_COL32(233, 236, 241, 255), pressed = IM_COL32(222, 226, 234, 255);
    color(ImGuiCol_Text, Ink::text);
    color(ImGuiCol_TextDisabled, Ink::faint);
    color(ImGuiCol_WindowBg, Ink::canvas);
    color(ImGuiCol_ChildBg, IM_COL32(0, 0, 0, 0));
    color(ImGuiCol_PopupBg, Ink::panel);
    color(ImGuiCol_Border, Ink::line);
    color(ImGuiCol_FrameBg, soft);
    color(ImGuiCol_FrameBgHovered, softer);
    color(ImGuiCol_FrameBgActive, softer);
    color(ImGuiCol_Button, soft);
    color(ImGuiCol_ButtonHovered, softer);
    color(ImGuiCol_ButtonActive, pressed);
    color(ImGuiCol_Header, Ink::accentPale);
    color(ImGuiCol_HeaderHovered, soft);
    color(ImGuiCol_HeaderActive, softer);
    color(ImGuiCol_Separator, Ink::line);
    color(ImGuiCol_SliderGrab, Ink::accent);
    color(ImGuiCol_SliderGrabActive, Ink::accentDark);
    color(ImGuiCol_CheckMark, Ink::accent);
    color(ImGuiCol_TextSelectedBg, IM_COL32(41, 92, 230, 60));
    color(ImGuiCol_ScrollbarBg, IM_COL32(0, 0, 0, 0));
    color(ImGuiCol_ScrollbarGrab, IM_COL32(205, 209, 218, 255));
    color(ImGuiCol_ScrollbarGrabHovered, IM_COL32(180, 186, 198, 255));
    color(ImGuiCol_ScrollbarGrabActive, IM_COL32(150, 156, 168, 255));
    color(ImGuiCol_NavCursor, Ink::accent);
    var1(ImGuiStyleVar_FrameRounding, 7);
    var1(ImGuiStyleVar_PopupRounding, 10);
    var1(ImGuiStyleVar_ChildRounding, 0);
    var1(ImGuiStyleVar_WindowRounding, 0);
    var1(ImGuiStyleVar_WindowBorderSize, 0);
    var1(ImGuiStyleVar_FrameBorderSize, 0);
    var1(ImGuiStyleVar_PopupBorderSize, 1);
    var1(ImGuiStyleVar_ScrollbarSize, 10);
    var1(ImGuiStyleVar_ScrollbarRounding, 5);
    var1(ImGuiStyleVar_GrabRounding, 8);
    var2(ImGuiStyleVar_FramePadding, {11, 8});
    var2(ImGuiStyleVar_ItemSpacing, {8, 8});
    var2(ImGuiStyleVar_WindowPadding, {0, 0});
}

void popTheme() {
    ImGui::PopStyleVar(themeVars);
    ImGui::PopStyleColor(themeColors);
    ImGui::PopFont();
    themeVars = themeColors = 0;
}

void drawIcon(ImDrawList* d, Icon icon, ImVec2 c, float size, ImU32 col) {
    const float s = size * .5f, w = std::max(1.4f, size * .095f);
    auto P = [&](float x, float y) { return ImVec2(c.x + x * s, c.y + y * s); };
    auto line = [&](float a, float b, float e, float f) { d->AddLine(P(a, b), P(e, f), col, w); };
    auto poly = [&](std::initializer_list<ImVec2> pts, bool closed = false) {
        for (auto& p : pts) d->PathLineTo(P(p.x, p.y));
        d->PathStroke(col, w, closed ? ImDrawFlags_Closed : 0);
    };
    auto arrowhead = [&](float x, float y, float dx, float dy) {
        poly({{x - dx * .32f - dy * .3f, y - dy * .32f - dx * .3f}, {x, y}, {x - dx * .32f + dy * .3f, y - dy * .32f + dx * .3f}});
    };
    switch (icon) {
        case Icon::Undo:
        case Icon::Redo: {
            float m = icon == Icon::Undo ? 1.f : -1.f;
            poly({{-m * .35f, -.85f}, {-m * .8f, -.4f}, {-m * .35f, .05f}});
            d->PathLineTo(P(-m * .8f, -.4f));
            d->PathLineTo(P(m * .25f, -.4f));
            d->PathBezierCubicCurveTo(P(m * 1.0f, -.4f), P(m * 1.0f, .7f), P(m * .25f, .7f));
            d->PathLineTo(P(-m * .3f, .7f));
            d->PathStroke(col, w);
            break;
        }
        case Icon::Plus: line(-.7f, 0, .7f, 0); line(0, -.7f, 0, .7f); break;
        case Icon::Copy:
            d->AddRect(P(-.35f, -.35f), P(.8f, .8f), col, 2, w);
            poly({{-.55f, .35f}, {-.8f, .35f}, {-.8f, -.8f}, {.35f, -.8f}, {.35f, -.55f}});
            break;
        case Icon::Mirror:
            for (int i = 0; i < 3; ++i) line(0, -.85f + static_cast<float>(i) * .66f, 0, -.5f + static_cast<float>(i) * .66f);
            poly({{-.3f, -.5f}, {-.3f, .6f}, {-.9f, .6f}}, true);
            d->AddTriangleFilled(P(.3f, -.5f), P(.3f, .6f), P(.9f, .6f), col);
            break;
        case Icon::Trash:
            line(-.75f, -.5f, .75f, -.5f);
            poly({{-.3f, -.5f}, {-.3f, -.8f}, {.3f, -.8f}, {.3f, -.5f}});
            poly({{-.55f, -.5f}, {-.45f, .8f}, {.45f, .8f}, {.55f, -.5f}});
            break;
        case Icon::Move:
            line(-.85f, 0, .85f, 0); line(0, -.85f, 0, .85f);
            arrowhead(.85f, 0, 1, 0); arrowhead(-.85f, 0, -1, 0); arrowhead(0, .85f, 0, 1); arrowhead(0, -.85f, 0, -1);
            break;
        case Icon::Rotate:
            d->PathArcTo(c, s * .72f, -.6f, 4.3f);
            d->PathStroke(col, w);
            poly({{.95f, -.85f}, {.62f, -.36f}, {.1f, -.62f}});
            break;
        case Icon::Resize:
            d->AddRect(P(-.55f, -.05f), P(.05f, .55f), col, 1, w);
            line(.05f, -.05f, .8f, -.8f); poly({{.2f, -.8f}, {.8f, -.8f}, {.8f, -.2f}});
            break;
        case Icon::Select: poly({{-.5f, -.8f}, {.7f, .1f}, {.12f, .22f}, {-.18f, .78f}}, true); break;
        case Icon::Frame:
            for (float x : {-1.f, 1.f}) for (float y : {-1.f, 1.f}) poly({{x * .8f, y * .3f}, {x * .8f, y * .8f}, {x * .3f, y * .8f}});
            break;
        case Icon::Ruler:
            d->AddRect(P(-.9f, -.38f), P(.9f, .38f), col, 2, w);
            for (int i = 0; i < 4; ++i) line(-.52f + static_cast<float>(i) * .35f, -.38f, -.52f + static_cast<float>(i) * .35f, i % 2 ? .02f : -.1f);
            break;
        case Icon::Magnet:
            d->PathLineTo(P(-.65f, -.75f)); d->PathLineTo(P(-.65f, .1f));
            d->PathBezierCubicCurveTo(P(-.65f, 1.0f), P(.65f, 1.0f), P(.65f, .1f));
            d->PathLineTo(P(.65f, -.75f)); d->PathLineTo(P(.25f, -.75f)); d->PathLineTo(P(.25f, .1f));
            d->PathBezierCubicCurveTo(P(.25f, .45f), P(-.25f, .45f), P(-.25f, .1f));
            d->PathLineTo(P(-.25f, -.75f));
            d->PathStroke(col, w, ImDrawFlags_Closed);
            break;
        case Icon::Eye:
        case Icon::EyeOff:
            d->PathLineTo(P(-.95f, 0)); d->PathBezierQuadraticCurveTo(P(0, -1.1f), P(.95f, 0)); d->PathBezierQuadraticCurveTo(P(0, 1.1f), P(-.95f, 0));
            d->PathStroke(col, w);
            if (icon == Icon::Eye) d->AddCircleFilled(c, s * .27f, col); else line(-.75f, .75f, .75f, -.75f);
            break;
        case Icon::Check: poly({{-.6f, .05f}, {-.15f, .5f}, {.65f, -.45f}}); break;
        case Icon::Alert: poly({{0, -.8f}, {.9f, .75f}, {-.9f, .75f}}, true); line(0, -.2f, 0, .25f); d->AddCircleFilled(P(0, .5f), w * .65f, col); break;
        case Icon::Info: d->AddCircle(c, s * .82f, col, 0, w); line(0, -.05f, 0, .42f); d->AddCircleFilled(P(0, -.38f), w * .65f, col); break;
        case Icon::Back: line(-.7f, 0, .75f, 0); poly({{-.1f, -.6f}, {-.7f, 0}, {-.1f, .6f}}); break;
        case Icon::Chevron: poly({{-.45f, -.2f}, {0, .25f}, {.45f, -.2f}}); break;
    }
}

void text(const char* s, ImU32 color, float size, bool semibold) {
    ImGui::PushFont(semibold ? fonts().semibold : fonts().regular, size > 0 ? size : 15);
    ImGui::PushStyleColor(ImGuiCol_Text, color);
    ImGui::TextUnformatted(s);
    ImGui::PopStyleColor();
    ImGui::PopFont();
}
void wrapped(const char* s, ImU32 color, float size) {
    ImGui::PushTextWrapPos(0);
    text(s, color, size);
    ImGui::PopTextWrapPos();
}

void tooltip(const char* s) {
    if (!s || !ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_AllowWhenDisabled)) return;
    ImGui::PushStyleColor(ImGuiCol_PopupBg, Ink::text);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10, 7));
    ImGui::BeginTooltip();
    text(s, IM_COL32_WHITE, 13.5f);
    ImGui::EndTooltip();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
}

bool button(const char* label, bool primary, ImVec2 size) {
    if (primary) {
        ImGui::PushStyleColor(ImGuiCol_Button, Ink::accent);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Ink::accentDark);
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, Ink::accentDark);
        ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32_WHITE);
    }
    ImGui::PushFont(fonts().semibold, 14.5f);
    bool hit = ImGui::Button(label, size);
    ImGui::PopFont();
    if (primary) ImGui::PopStyleColor(4);
    return hit;
}

bool iconButton(const char* id, Icon icon, const char* tip, bool active, bool enabled, float size) {
    ImGui::BeginDisabled(!enabled);
    ImVec2 at = ImGui::GetCursorScreenPos();
    bool hit = ImGui::InvisibleButton(id, {size, size});
    bool hover = ImGui::IsItemHovered(), focus = ImGui::IsItemFocused() && ImGui::GetIO().NavVisible;
    ImDrawList* d = ImGui::GetWindowDrawList();
    if (active || (hover && enabled)) d->AddRectFilled(at, {at.x + size, at.y + size}, active ? Ink::accentPale : IM_COL32(236, 238, 243, 255), 8);
    if (focus) d->AddRect(at, {at.x + size, at.y + size}, Ink::accent, 8, 2);
    drawIcon(d, icon, {at.x + size / 2, at.y + size / 2}, 17, !enabled ? IM_COL32(190, 195, 205, 255) : active ? Ink::accent : Ink::text);
    ImGui::EndDisabled();
    tooltip(tip);
    return hit;
}

bool segmented(const char* id, const std::vector<std::string>& labels, int& value) {
    ImGui::PushID(id);
    ImGui::PushFont(fonts().regular, 13.5f);
    // As many equal columns as the longest label allows
    float total = ImGui::GetContentRegionAvail().x, longest = 0;
    for (auto& l : labels) longest = std::max(longest, ImGui::CalcTextSize(l.c_str()).x);
    int n = static_cast<int>(labels.size()), columns = n;
    while (columns > 1 && total / static_cast<float>(columns) < longest + 14) --columns;
    if (columns > 1 && columns < n && n % columns == 1) --columns;
    columns = std::max(1, columns);
    int rows = (n + columns - 1) / columns;
    const float h = 32;
    ImVec2 at = ImGui::GetCursorScreenPos();
    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddRectFilled(at, {at.x + total, at.y + h * static_cast<float>(rows)}, IM_COL32(240, 241, 245, 255), 8);
    bool changed = false;
    for (int i = 0; i < n; ++i) {
        int row = i / columns, inRow = std::min(columns, n - row * columns);
        float w = total / static_cast<float>(inRow);
        ImVec2 p(at.x + w * static_cast<float>(i % columns), at.y + h * static_cast<float>(row));
        ImGui::SetCursorScreenPos(p);
        if (ImGui::InvisibleButton(labels[static_cast<size_t>(i)].c_str(), {w, h}) && value != i) { value = i; changed = true; }
        bool on = value == i;
        if (on) {
            d->AddRectFilled({p.x + 2.5f, p.y + 2.5f}, {p.x + w - 2.5f, p.y + h - 2.5f}, IM_COL32_WHITE, 6);
            d->AddRect({p.x + 2.5f, p.y + 2.5f}, {p.x + w - 2.5f, p.y + h - 2.5f}, Ink::accent, 6, 1.5f);
        } else if (ImGui::IsItemHovered() || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible))
            d->AddRectFilled({p.x + 2.5f, p.y + 2.5f}, {p.x + w - 2.5f, p.y + h - 2.5f}, IM_COL32(228, 231, 238, 255), 6);
        ImVec2 ts = ImGui::CalcTextSize(labels[static_cast<size_t>(i)].c_str());
        d->AddText({p.x + (w - ts.x) / 2, p.y + (h - ts.y) / 2}, on ? Ink::accentDark : Ink::text, labels[static_cast<size_t>(i)].c_str());
    }
    ImGui::SetCursorScreenPos(at);
    ImGui::Dummy({total, h * static_cast<float>(rows)});
    ImGui::PopFont();
    ImGui::PopID();
    return changed;
}

bool toggle(const char* label, bool& value) {
    ImGui::PushID(label);
    ImVec2 at = ImGui::GetCursorScreenPos();
    float w = ImGui::GetContentRegionAvail().x, h = 28;
    bool hit = ImGui::InvisibleButton("toggle", {w, h});
    if (hit) value = !value;
    ImDrawList* d = ImGui::GetWindowDrawList();
    float tw = 36, th = 20, x = at.x + w - tw, y = at.y + (h - th) / 2;
    bool lit = ImGui::IsItemHovered();
    d->AddRectFilled({x, y}, {x + tw, y + th}, value ? (lit ? Ink::accentDark : Ink::accent) : lit ? IM_COL32(180, 186, 198, 255) : IM_COL32(200, 204, 213, 255), th / 2);
    d->AddCircleFilled({value ? x + tw - th / 2 : x + th / 2, y + th / 2}, th / 2 - 3, IM_COL32_WHITE);
    if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible) d->AddRect({x - 2, y - 2}, {x + tw + 2, y + th + 2}, Ink::accent, th / 2 + 2, 1.5f);
    d->AddText({at.x, at.y + (h - ImGui::GetFontSize()) / 2}, Ink::text, label);
    ImGui::PopID();
    return hit;
}

void sectionTitle(const char* s) {
    ImGui::Dummy({0, 6});
    text(s, Ink::text, 16, true);
}

bool parseLength(const std::string& input, bool inches, double& cm) {
    // Reads a run of numbers, fractions and units: 5' 2 1/2", 29 1/2, 75cm, 1.2 m, 30 in
    const char* p = input.c_str();
    double total = 0, pending = 0;
    bool any = false, open = false, negative = false;
    auto skip = [&] { while (*p == ' ' || *p == '\t') ++p; };
    skip();
    if (*p == '-') { negative = true; ++p; }
    while (true) {
        skip();
        if (!*p) break;
        if ((*p >= '0' && *p <= '9') || *p == '.' || *p == ',') {
            std::string number;
            while ((*p >= '0' && *p <= '9') || *p == '.' || *p == ',') { number += *p == ',' ? '.' : *p; ++p; }
            double v = std::atof(number.c_str());
            if (*p == '/') {
                ++p;
                char* end = nullptr;
                double below = std::strtod(p, &end);
                if (end == p || below <= 0) return false;
                p = end;
                v /= below;
            }
            pending += v;
            any = open = true;
            continue;
        }
        double unit = 0;
        auto word = [&](const char* w, double u) { std::string t(w); if (!unit && std::string(p).compare(0, t.size(), t) == 0) { unit = u; p += t.size(); } };
        word("feet", 30.48); word("ft", 30.48); word("'", 30.48);
        word("inches", 2.54); word("in", 2.54); word("\"", 2.54);
        word("mm", .1); word("cm", 1); word("m", 100);
        if (!unit || !open) return false;
        total += pending * unit;
        pending = 0;
        open = false;
    }
    if (!any) return false;
    cm = (total + pending * (inches ? 2.54 : 1)) * (negative ? -1 : 1);
    return std::isfinite(cm);
}

namespace {

enum class Unit { Length, Angle };

FieldResult valueField(const char* id, const char* prefix, double& value, Unit unit, bool inches, float width) {
    static ImGuiID editing = 0;
    static std::string typed;
    char shown[80];
    if (unit == Unit::Length) std::snprintf(shown, sizeof shown, "%s", formatLength(value, inches).c_str());
    else { std::snprintf(shown, sizeof shown, "%.1f\xC2\xB0", std::abs(value) < .05 ? 0.0 : value); std::string s = shown; if (auto at = s.find(".0"); at != std::string::npos) s.erase(at, 2); std::snprintf(shown, sizeof shown, "%s", s.c_str()); }
    float lead = prefix && *prefix ? 22 : 0;
    ImVec2 at = ImGui::GetCursorScreenPos();
    ImGui::SetNextItemWidth(width);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(lead > 0 ? lead + 6 : 9, 6));
    ImGui::PushFont(fonts().regular, 14);
    FieldResult r;
    bool edited = ImGui::InputText(id, shown, sizeof shown, ImGuiInputTextFlags_AutoSelectAll);
    ImGuiID self = ImGui::GetItemID();
    if (edited) { editing = self; typed = shown; }
    if (ImGui::IsItemDeactivated() && editing == self) {
        double v = 0;
        if (unit == Unit::Length ? parseLength(typed, inches, v) : (v = std::atof(typed.c_str()), !typed.empty())) {
            r.changed = v != value;
            r.finished = true;
            value = v;
        }
        editing = 0;
    }
    if (lead > 0) ImGui::GetWindowDrawList()->AddText({at.x + 9, at.y + 6}, Ink::muted, prefix);
    ImGui::PopFont();
    ImGui::PopStyleVar();
    return r;
}

FieldResult slider(const char* label, double& value, double lo, double hi, Unit unit, bool inches) {
    ImGui::PushID(label);
    float w = ImGui::GetContentRegionAvail().x, field = 84;
    ImVec2 at = ImGui::GetCursorPos();
    ImGui::SetCursorPos({at.x, at.y + 5});
    text(label);
    ImGui::SetCursorPos({at.x + w - field, at.y});
    FieldResult r = valueField("value", "", value, unit, inches, field);
    if (r.changed) value = std::clamp(value, lo, hi);

    ImGui::SetCursorPos({at.x, at.y + 32});
    ImVec2 p = ImGui::GetCursorScreenPos();
    const float h = 20, knob = 8;
    ImGui::InvisibleButton("track", {w, h});
    float t = static_cast<float>((value - lo) / std::max(1e-9, hi - lo));
    if (ImGui::IsItemActive() && (ImGui::IsMouseClicked(0) || ImGui::GetIO().MouseDelta.x != 0)) {
        double want = lo + (hi - lo) * std::clamp((ImGui::GetIO().MousePos.x - p.x - knob) / (w - 2 * knob), 0.f, 1.f);
        double step = unit == Unit::Angle ? .5 : inches ? 2.54 / (hi - lo > 40 ? 4 : 16) : hi - lo > 40 ? 1 : hi - lo > 12 ? .5 : .1;
        want = std::clamp(std::round(want / step) * step, lo, hi);
        if (want != value) { value = want; r.changed = true; }
    }
    if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible) {
        double nudge = (ImGui::IsKeyPressed(ImGuiKey_RightArrow) ? 1 : 0) - (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) ? 1 : 0);
        if (nudge != 0) { value = std::clamp(value + nudge * (inches && unit == Unit::Length ? .635 : 1), lo, hi); r.changed = true; }
    }
    if (ImGui::IsItemDeactivated()) r.finished = true;
    t = static_cast<float>(std::clamp((value - lo) / std::max(1e-9, hi - lo), 0.0, 1.0));
    ImDrawList* d = ImGui::GetWindowDrawList();
    float y = p.y + h / 2, x = p.x + knob + (w - 2 * knob) * t;
    bool hot = ImGui::IsItemHovered() || ImGui::IsItemActive() || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible);
    d->AddRectFilled({p.x, y - 2}, {p.x + w, y + 2}, IM_COL32(224, 227, 234, 255), 2);
    d->AddRectFilled({p.x, y - 2}, {x, y + 2}, Ink::accent, 2);
    d->AddCircleFilled({x, y}, knob, hot ? Ink::accentDark : Ink::accent);
    d->AddCircleFilled({x, y}, knob - 2.5f, IM_COL32_WHITE);
    ImGui::SetCursorPos({at.x, at.y + 56});
    ImGui::Dummy({w, 0});
    ImGui::PopID();
    return r;
}

} // namespace

FieldResult lengthSlider(const char* label, double& cm, double lo, double hi, bool inches) { return slider(label, cm, lo, hi, Unit::Length, inches); }
FieldResult angleSlider(const char* label, double& deg, double lo, double hi) { return slider(label, deg, lo, hi, Unit::Angle, false); }
FieldResult lengthField(const char* id, const char* prefix, double& cm, bool inches, float width) { return valueField(id, prefix, cm, Unit::Length, inches, width); }
FieldResult angleField(const char* id, const char* prefix, double& deg, float width) { return valueField(id, prefix, deg, Unit::Angle, false, width); }

FieldResult countStepper(const char* label, double& value, double lo, double hi) {
    ImGui::PushID(label);
    FieldResult r;
    float w = ImGui::GetContentRegionAvail().x;
    ImVec2 at = ImGui::GetCursorPos();
    ImGui::SetCursorPos({at.x, at.y + 7});
    text(label);
    auto step = [&](const char* id, const char* sign, float x, double by) {
        ImGui::SetCursorPos({x, at.y});
        ImGui::BeginDisabled(value + by < lo || value + by > hi);
        if (ImGui::Button((std::string(sign) + "##" + id).c_str(), {32, 32})) { value += by; r.changed = r.finished = true; }
        ImGui::EndDisabled();
    };
    step("less", "-", at.x + w - 104, -1);
    char n[16];
    std::snprintf(n, sizeof n, "%.0f", value);
    ImGui::SetCursorPos({at.x + w - 52 - ImGui::CalcTextSize(n).x / 2, at.y + 7});
    text(n, Ink::text, 15, true);
    step("more", "+", at.x + w - 32, 1);
    ImGui::SetCursorPos({at.x, at.y + 38});
    ImGui::Dummy({w, 0});
    ImGui::PopID();
    return r;
}

} // namespace BriansFurnishings::Studio
