#pragma once
#include "FurnitureDesign.hpp"
#include "imgui.h"
#include <string>

namespace BriansFurnishings::Studio {

// The Studio's own look, kept apart from the editor's.
namespace Ink {
constexpr ImU32 text = IM_COL32(28, 31, 38, 255), muted = IM_COL32(98, 104, 117, 255), faint = IM_COL32(150, 156, 168, 255);
constexpr ImU32 line = IM_COL32(222, 225, 231, 255), panel = IM_COL32(255, 255, 255, 255), canvas = IM_COL32(240, 241, 244, 255);
constexpr ImU32 accent = IM_COL32(41, 92, 230, 255), accentDark = IM_COL32(30, 73, 194, 255), accentPale = IM_COL32(231, 238, 255, 255);
constexpr ImU32 good = IM_COL32(26, 127, 86, 255), warn = IM_COL32(180, 83, 9, 255), tip = IM_COL32(98, 104, 117, 255);
}

enum class Icon { Undo, Redo, Plus, Copy, Mirror, Trash, Move, Rotate, Resize, Select, Frame, Ruler, Magnet, Eye, EyeOff, Check, Alert, Info, Back, Chevron };

void drawIcon(ImDrawList* list, Icon icon, ImVec2 center, float size, ImU32 color);

struct Fonts { ImFont* regular = nullptr; ImFont* semibold = nullptr; };
Fonts& fonts();
void loadFonts();

void pushTheme();
void popTheme();

void text(const char* s, ImU32 color = Ink::text, float size = 0, bool semibold = false);
void wrapped(const char* s, ImU32 color = Ink::text, float size = 0);
bool button(const char* label, bool primary = false, ImVec2 size = {0, 0});
bool iconButton(const char* id, Icon icon, const char* tooltip, bool active = false, bool enabled = true, float size = 34);
bool segmented(const char* id, const std::vector<std::string>& labels, int& value);
bool toggle(const char* label, bool& value);
void sectionTitle(const char* s);
void tooltip(const char* s);

// A label, an editable value and a slider. Lengths are held in centimetres and
// typed in whichever unit is showing (30, 30.5, 29 1/2, 5'2", 75cm, 12 in).
struct FieldResult { bool changed = false, finished = false; };
FieldResult lengthSlider(const char* label, double& cm, double min, double max, bool inches);
FieldResult angleSlider(const char* label, double& degrees, double min, double max);
FieldResult countStepper(const char* label, double& value, double min, double max);
FieldResult lengthField(const char* id, const char* prefix, double& cm, bool inches, float width);
FieldResult angleField(const char* id, const char* prefix, double& degrees, float width);
bool parseLength(const std::string& text, bool inches, double& cm);

} // namespace BriansFurnishings::Studio
