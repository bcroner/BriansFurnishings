#pragma once
#include "FurnitureDesign.hpp"
#include "StudioRenderer.hpp"
#include "StudioWidgets.hpp"
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace BriansFurnishings::Studio {

// What the Studio asks of the editor it lives in. Leave a function empty and
// the Studio hides the button for it.
struct Host {
    // Put the model in the game scene. Returns a sentence to show, or "" on failure.
    std::function<std::string(const std::string& glbPath, const std::string& name)> addToScene;
    // Reload every copy already in the scene. Returns how many there were.
    std::function<int(const std::string& glbPath)> updateInScene;
    // Put the design in the room planner. Returns a sentence to show, or "" on failure.
    std::function<std::string(const std::string& designJson)> placeInRoom;
};

class FurnitureStudio {
public:
    // Call once, after ImGui and its backends are set up.
    void init(std::filesystem::path folder = {});
    void open() { open_ = true; }
    bool isOpen() const { return open_; }
    // Draws the whole workspace over the main viewport.
    void draw(const Host& host);
    bool openDesign(const std::filesystem::path& file);
    void newDesign(const std::string& templateId);

private:
    enum class Screen { Start, Work };
    enum class Tool { Move, Rotate, Resize };
    enum class DragKind { None, Orbit, Pan, Axis, Plane, Ring, Face };
    struct Drag {
        DragKind kind = DragKind::None;
        int axis = 0, sign = 1;
        bool moved = false;
        double start = 0;
        Vec3 origin{};
        Part before;
    };
    struct SavedFile { std::filesystem::path path; std::string name; FurnitureDesign design; uint32_t thumb = 0; };

    void startScreen();
    void workspace(const Host& host);
    void topBar(const Host& host, float width);
    void partsPanel();
    void designPanel();
    void partPanel(Part& part);
    void checksPanel();
    bool finishRow(const char* id, const std::string& label, BF_MaterialType& material);
    void viewport(ImVec2 at, ImVec2 size);
    void viewToolbar(ImVec2 at, ImVec2 size);
    void drawDimensions();
    void handles(const Part& part);
    void startDrag();
    void continueDrag();
    void keyboard();
    void mirrorSelected();
    void leaveDialog();
    void toastMessage(const std::string& message, bool problem = false);
    void drawToast();

    void edit(const std::string& mergeKey = "") { history_.record(design_, mergeKey); }
    void touched();                         // after any change to the design
    void setDesign(FurnitureDesign design, std::filesystem::path path, bool unsaved);
    bool save();
    std::filesystem::path exportPath(const char* extension);
    void sendToScene(const Host& host, bool another);
    void scanFolder();
    void leave(std::function<void()> then); // asks about unsaved work first
    void lookFrom(float yaw, float pitch);
    void frameView();

    bool project(Vec3 cm, ImVec2& out) const;
    void ray(ImVec2 mouse, Vec3& origin, Vec3& direction) const;
    int pick(ImVec2 mouse) const;
    double snapMove(const Part& part, int axis, double value);

    bool open_ = false, renderOk_ = true;
    Screen screen_ = Screen::Start;
    std::filesystem::path folder_, path_;
    FurnitureDesign design_;
    DesignHistory history_;
    std::vector<DesignCheck> checks_;
    double weight_ = 0;
    bool meshDirty_ = true, unsaved_ = false, inches_ = false, snap_ = true, dimensions_ = true, showGoodChecks_ = false;
    double lastEdit_ = -1;
    int selected_ = 0, hovered_ = 0;
    Tool tool_ = Tool::Move;
    Drag drag_;
    int hotAxis_ = -1, hotSign_ = 1;
    DragKind hotKind_ = DragKind::None;
    std::vector<std::pair<int, double>> guides_;

    StudioRenderer renderer_;
    Camera camera_, goal_;
    ImVec2 viewAt_{}, viewSize_{1, 1};
    std::map<std::string, uint32_t> thumbs_;
    std::vector<SavedFile> saved_;
    bool scanned_ = false, askLeave_ = false;
    std::function<void()> afterLeave_;
    std::string toast_;
    double toastUntil_ = 0;
    bool toastProblem_ = false;
};

} // namespace BriansFurnishings::Studio
