#pragma once
#include "FurnitureDesign.hpp"
#include <cstdint>
#include <glm/glm.hpp>
#include <map>

namespace BriansFurnishings::Studio {

struct Camera {
    glm::vec3 target{0, .4f, 0};
    float yaw = 32, pitch = 16, distance = 4;   // degrees, metres
    float fov = 28;
    glm::vec3 eye() const;
    glm::mat4 view() const;
    glm::mat4 projection(float aspect) const;
    // Backs away until the box fills the view, keeping the angle.
    void frame(const Bounds& bounds, float aspect, float margin = 1.12f);
};

struct RenderOptions {
    glm::vec3 backdrop{.90f, .905f, .91f};      // sRGB
    int selected = 0, hovered = 0;
    float outlinePixels = 2;
    int samplesPerFrame = 4;
};

// A small product-photography renderer. Each frame adds a few samples, each with
// its own light position and sub-pixel offset, so a still view settles into soft
// shadows, ambient occlusion and smooth edges.
class StudioRenderer {
public:
    ~StudioRenderer();
    bool init();
    void setMesh(DesignMesh mesh);
    // Returns a GL texture holding the picture.
    uint32_t render(int width, int height, const Camera& camera, const RenderOptions& options);
    // Renders a design on its own into a new texture that the caller keeps.
    uint32_t thumbnail(const FurnitureDesign& design, int width, int height, glm::vec3 backdrop);
    static void deleteTexture(uint32_t texture);
    uint32_t materialTexture(BF_MaterialType material);   // surface height in alpha
    uint32_t swatchTexture(BF_MaterialType material);     // opaque, for buttons
    bool settled() const { return main_.samples >= kSettled; }
    const DesignMesh& mesh() const { return mesh_; }

private:
    static constexpr int kSettled = 160, kShadowSize = 2048;
    struct Target {
        uint32_t sampleFbo = 0, sampleColor = 0, sampleDepth = 0;
        uint32_t sumFbo[2]{}, sumColor[2]{};     // the running average, read from one while writing the other
        int current = 0;
        uint32_t maskFbo = 0, mask = 0;
        uint32_t outFbo = 0, out = 0;
        int width = 0, height = 0, samples = 0;
        glm::mat4 lastView{0}, lastProjection{0};
        glm::vec3 lastBackdrop{0};
    };
    struct GpuMesh { uint32_t vao = 0, vbo = 0, ebo = 0; };

    void upload(GpuMesh& gpu, const DesignMesh& mesh);
    void resize(Target& t, int width, int height);
    void release(Target& t);
    void addSample(Target& t, const GpuMesh& gpu, const DesignMesh& mesh, const Camera& camera, const RenderOptions& options, bool preview);
    void resolve(Target& t, const GpuMesh* gpu, const DesignMesh* mesh, const Camera& camera, const RenderOptions& options);
    glm::mat4 drawShadow(const GpuMesh& gpu, const DesignMesh& mesh, uint32_t fbo, glm::vec3 direction, glm::vec3 center, float radius);

    bool ready_ = false;
    uint32_t litProgram_ = 0, depthProgram_ = 0, floorProgram_ = 0, sumProgram_ = 0, resolveProgram_ = 0, maskProgram_ = 0;
    uint32_t shadowFbo_[2]{}, shadowTex_[2]{}, emptyVao_ = 0;
    Target main_;
    GpuMesh gpu_;
    DesignMesh mesh_;
    std::map<int, uint32_t> textures_, swatches_;
};

} // namespace BriansFurnishings::Studio
