#include "StudioRenderer.hpp"
#include "Materials.hpp"
#ifdef __APPLE__
#include <OpenGL/gl3.h>
#elif __has_include(<glad/gl.h>)
#include <glad/gl.h>
#else
#define GL_GLEXT_PROTOTYPES 1
#include <GL/glcorearb.h>
#endif
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <utility>

namespace BriansFurnishings::Studio {
namespace {

const char* kMeshVS = R"(#version 330 core
layout(location=0) in vec3 aPos; layout(location=1) in vec3 aNormal; layout(location=2) in vec2 aUV;
uniform mat4 uViewProj; out vec3 vPos; out vec3 vNormal; out vec2 vUV;
void main() { vPos = aPos; vNormal = aNormal; vUV = aUV; gl_Position = uViewProj * vec4(aPos, 1.0); })";

const char* kEmptyFS = "#version 330 core\nvoid main() {}";
const char* kMaskFS = "#version 330 core\nuniform vec4 uMask; out vec4 o; void main() { o = uMask; }";

const char* kFullVS = R"(#version 330 core
out vec2 vUV; void main() { vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2); vUV = p; gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0); })";

// Shared by the furniture and the floor
#define LIGHTING R"(
uniform mat4 uKeyMatrix; uniform mat4 uSkyMatrix; uniform sampler2DShadow uKeyShadow; uniform sampler2DShadow uSkyShadow;
uniform vec3 uKeyDir; uniform vec3 uSkyDir; uniform float uBlur; uniform float uTexel;
const vec2 kTaps[8] = vec2[8](vec2(-.33,.63),vec2(.71,.32),vec2(-.82,-.12),vec2(.17,-.79),vec2(.36,.90),vec2(.93,-.31),vec2(-.62,-.70),vec2(.06,.04));
float lit(sampler2DShadow map, mat4 m, vec3 p, vec3 n, vec3 l) {
    vec4 q = m * vec4(p + n * uTexel * (1.5 + 2.5 * (1.0 - abs(dot(n, l)))), 1.0);
    vec3 c = q.xyz * .5 + .5;
    if (c.z > 1.0) return 1.0;
    float s = 0.0;
    for (int i = 0; i < 8; ++i) s += texture(map, vec3(c.xy + kTaps[i] * uBlur, c.z - .0006));
    return s / 8.0;
}
vec3 toLinear(vec3 c) { return pow(c, vec3(2.2)); }
)"

const char* kLitFS = "#version 330 core\n" LIGHTING R"(
in vec3 vPos; in vec3 vNormal; in vec2 vUV; out vec4 o;
uniform sampler2D uTexture; uniform float uTile, uRough, uMetal, uOpacity, uBump, uSheen; uniform vec3 uEye; uniform vec3 uBackdrop;
// The room a polished surface reflects: a bright ceiling panel, a window on the left, a dark floor.
vec3 room(vec3 d, float rough) {
    float e = mix(.03, .55, rough);
    vec3 c = mix(uBackdrop * .42, uBackdrop * .85, smoothstep(-.35 - e, .35 + e, d.y));
    vec2 a = d.xz / max(d.y, .05);
    float panel = smoothstep(-e, e, d.y - .3) * smoothstep(1.0 + e, 1.0 - e, abs(a.x - .3)) * smoothstep(.8 + e, .8 - e, abs(a.y - .2));
    float window = smoothstep(-e, e, -d.x - .55) * smoothstep(.42 + e, .42 - e, abs(d.y - .25)) * smoothstep(.5 + e, .5 - e, abs(d.z - .25));
    return c + vec3(1.0, .98, .95) * panel * mix(2.6, .8, rough) + vec3(.95, .98, 1.0) * window * mix(1.8, .5, rough);
}
void main() {
    vec2 uv = vUV / uTile;
    vec4 tex = texture(uTexture, uv);
    vec3 albedo = toLinear(tex.rgb);
    vec3 V = normalize(uEye - vPos), N = normalize(vNormal);
    if (!gl_FrontFacing) N = dot(N, V) < 0.0 ? -N : N;
    vec3 G = N;
    if (uBump > 0.0) {                       // surface relief from the height channel
        vec3 px = dFdx(vPos), py = dFdy(vPos), r1 = cross(py, N), r2 = cross(N, px);
        float det = dot(px, r1);
        float hx = texture(uTexture, uv + dFdx(uv)).a - tex.a, hy = texture(uTexture, uv + dFdy(uv)).a - tex.a;
        float fade = 1.0 / (1.0 + 60.0 * length(fwidth(uv)));
        N = normalize(abs(det) * N - sign(det) * uBump * fade * (hx * r1 + hy * r2));
    }
    float key = max(dot(N, uKeyDir), 0.0); if (key > 0.0) key *= lit(uKeyShadow, uKeyMatrix, vPos, G, uKeyDir);
    float sky = max(dot(N, uSkyDir), 0.0) * 2.0; if (sky > 0.0) sky *= lit(uSkyShadow, uSkyMatrix, vPos, G, uSkyDir);
    float open = sky > 0.0 ? 1.0 : 0.0;
    vec3 light = vec3(1.0, .965, .91) * key * .86 + vec3(.93, .97, 1.0) * sky * .44 + uBackdrop * (.13 + .10 * (.5 - .5 * N.y));

    float a = max(uRough * uRough, .004), a2 = a * a;
    vec3 H = normalize(V + uKeyDir), R = reflect(-V, N);
    float nh = max(dot(N, H), 0.0), nv = max(dot(N, V), .02), vh = max(dot(V, H), 0.0);
    float D = a2 / (3.14159 * pow(nh * nh * (a2 - 1.0) + 1.0, 2.0));
    vec3 F0 = mix(vec3(.04), albedo, uMetal);
    vec3 spec = min(D, 12.0) * (F0 + (1.0 - F0) * pow(1.0 - vh, 5.0)) * key * .25 / max(nv, .25);
    vec3 F = F0 + (max(vec3(1.0 - uRough), F0) - F0) * pow(1.0 - nv, 5.0);
    float shade = mix(.35, 1.0, clamp(.3 + sky * .5 + key * .5, 0.0, 1.0));
    vec3 color = albedo * (1.0 - uMetal) * light + spec + room(R, uRough) * F * shade * (1.0 - .75 * uSheen);
    color += albedo * uSheen * pow(1.0 - nv, 3.0) * 1.6 * (.35 + .65 * light);   // the soft rim of a pile fabric
    float alpha = uOpacity;
    if (uOpacity < 1.0) { alpha = clamp(uOpacity + pow(1.0 - nv, 4.0) * .6, 0.0, 1.0); color = albedo * light * .55 + (room(R, .05) * (.05 + .95 * pow(1.0 - nv, 5.0)) + spec) / max(alpha, .1); }
    o = vec4(color, alpha);
})";

const char* kFloorVS = R"(#version 330 core
uniform mat4 uViewProj; uniform vec3 uCenter; uniform float uExtent; out vec3 vPos;
void main() { vec2 p = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.0 - 1.0; vPos = vec3(uCenter.x + p.x * uExtent, -.0005, uCenter.z + p.y * uExtent); gl_Position = uViewProj * vec4(vPos, 1.0); })";
const char* kFloorFS = "#version 330 core\n" LIGHTING R"(
in vec3 vPos; out vec4 o; uniform vec3 uBackdrop, uCenter; uniform float uExtent;
void main() {
    vec3 n = vec3(0, 1, 0);
    float key = lit(uKeyShadow, uKeyMatrix, vPos, n, uKeyDir), sky = uSkyDir.y * 2.0 * lit(uSkyShadow, uSkyMatrix, vPos, n, uSkyDir);
    float s = .36 * key + .50 * sky + .14;
    float edge = smoothstep(.35, .95, length(vPos.xz - uCenter.xz) / uExtent);
    o = vec4(uBackdrop * mix(s, 1.0, edge), 1.0);
})";

// Averages in the shader: not every GPU can blend or filter 32-bit float targets.
const char* kSumFS = R"(#version 330 core
out vec4 o; uniform sampler2D uTexture; uniform sampler2D uPrevious; uniform float uWeight;
void main() {
    ivec2 p = ivec2(gl_FragCoord.xy);
    vec3 fresh = min(texelFetch(uTexture, p, 0).rgb, vec3(8.0));
    o = vec4(uWeight >= 1.0 ? fresh : mix(texelFetch(uPrevious, p, 0).rgb, fresh, uWeight), 1.0);
})";

const char* kResolveFS = R"(#version 330 core
in vec2 vUV; out vec4 o; uniform sampler2D uTexture; uniform sampler2D uMask; uniform float uOutline; uniform vec3 uAccent;
float ring(int c) {
    vec2 px = uOutline / vec2(textureSize(uMask, 0));
    float here = texture(uMask, vUV)[c], most = 0.0;
    for (int i = 0; i < 16; ++i) { float a = float(i) * .3927; most = max(most, texture(uMask, vUV + vec2(cos(a), sin(a)) * px)[c]); }
    return clamp(most - here, 0.0, 1.0);
}
void main() {
    vec3 c = texelFetch(uTexture, ivec2(gl_FragCoord.xy), 0).rgb;
    c = mix(c, .72 + (1.0 - exp(-(c - .72) / .34)) * .34, step(.72, c));        // roll off highlights only
    c = pow(max(c, 0.0), vec3(1.0 / 2.2));
    c = mix(c, uAccent, .45 * ring(1));
    c = mix(c, uAccent, ring(0));
    float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(.06711056, .00583715))));
    o = vec4(c + (n - .5) / 255.0, 1.0);
})";

uint32_t compile(const char* vs, const char* fs) {
    uint32_t program = glCreateProgram();
    const std::pair<GLenum, const char*> stages[] = {{GL_VERTEX_SHADER, vs}, {GL_FRAGMENT_SHADER, fs}};
    for (const auto& [kind, source] : stages) {
        uint32_t s = glCreateShader(kind);
        glShaderSource(s, 1, &source, nullptr);
        glCompileShader(s);
        GLint ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[2048];
            glGetShaderInfoLog(s, sizeof log, nullptr, log);
            std::fprintf(stderr, "[Furniture Studio] shader: %s\n", log);
        }
        glAttachShader(program, s);
        glDeleteShader(s);
    }
    glLinkProgram(program);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (ok) return program;
    glDeleteProgram(program);
    return 0;
}

struct Uniforms {
    uint32_t p;
    GLint at(const char* n) const { return glGetUniformLocation(p, n); }
    void set(const char* n, float v) const { glUniform1f(at(n), v); }
    void set(const char* n, int v) const { glUniform1i(at(n), v); }
    void set(const char* n, glm::vec3 v) const { glUniform3fv(at(n), 1, glm::value_ptr(v)); }
    void set(const char* n, glm::vec4 v) const { glUniform4fv(at(n), 1, glm::value_ptr(v)); }
    void set(const char* n, const glm::mat4& v) const { glUniformMatrix4fv(at(n), 1, GL_FALSE, glm::value_ptr(v)); }
};

uint32_t makeTexture(GLint internal, int w, int h, GLenum format, GLenum type) {
    uint32_t t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, internal, w, h, 0, format, type, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}

float halton(int i, int base) {
    float f = 1, r = 0;
    while (i > 0) { f /= static_cast<float>(base); r += f * static_cast<float>(i % base); i /= base; }
    return r;
}

glm::vec3 linear(glm::vec3 c) { return glm::pow(c, glm::vec3(2.2f)); }

} // namespace

glm::vec3 Camera::eye() const {
    float y = glm::radians(yaw), p = glm::radians(pitch);
    return target + distance * glm::vec3(std::sin(y) * std::cos(p), std::sin(p), std::cos(y) * std::cos(p));
}
glm::mat4 Camera::view() const {
    // Looking straight down needs another "up".
    float y = glm::radians(yaw);
    glm::vec3 up = pitch > 89 ? glm::vec3(-std::sin(y), 0, -std::cos(y)) : glm::vec3(0, 1, 0);
    return glm::lookAt(eye(), target, up);
}
glm::mat4 Camera::projection(float aspect) const { return glm::perspective(glm::radians(fov), aspect, std::max(.02f, distance * .04f), distance * 6 + 30); }

void Camera::frame(const Bounds& b, float aspect, float margin) {
    Vec3 c = b.center();
    target = glm::vec3(c.x, c.y, c.z) * .01f;
    distance = 1;
    glm::mat4 v = view();
    glm::vec3 right(v[0][0], v[1][0], v[2][0]), up(v[0][1], v[1][1], v[2][1]), back(v[0][2], v[1][2], v[2][2]);
    float tall = std::tan(glm::radians(fov * .5f)), need = .15f;
    for (int i = 0; i < 8; ++i) {
        glm::vec3 o = glm::vec3(i & 1 ? b.max.x : b.min.x, i & 2 ? b.max.y : b.min.y, i & 4 ? b.max.z : b.min.z) * .01f - target;
        float z = glm::dot(o, back);
        need = std::max({need, std::abs(glm::dot(o, up)) * margin / tall + z, std::abs(glm::dot(o, right)) * margin / (tall * aspect) + z});
    }
    distance = need;
}

StudioRenderer::~StudioRenderer() {
    // The GL context may already be gone when the editor closes, and it frees everything with it.
}

bool StudioRenderer::init() {
    if (ready_) return true;
    litProgram_ = compile(kMeshVS, kLitFS);
    depthProgram_ = compile(kMeshVS, kEmptyFS);
    maskProgram_ = compile(kMeshVS, kMaskFS);
    floorProgram_ = compile(kFloorVS, kFloorFS);
    sumProgram_ = compile(kFullVS, kSumFS);
    resolveProgram_ = compile(kFullVS, kResolveFS);
    if (!litProgram_ || !depthProgram_ || !maskProgram_ || !floorProgram_ || !sumProgram_ || !resolveProgram_) return false;
    glGenVertexArrays(1, &emptyVao_);
    for (int i = 0; i < 2; ++i) {
        shadowTex_[i] = makeTexture(GL_DEPTH_COMPONENT24, kShadowSize, kShadowSize, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
        const float one[4] = {1, 1, 1, 1};
        glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, one);
        glGenFramebuffers(1, &shadowFbo_[i]);
        glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTex_[i], 0);
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return ready_ = true;
}

static uint32_t uploadMaterial(BF_MaterialType material, int size, bool opaque) {
    if (materialInfo(material).pattern == SurfacePattern::Plain) size = 8;
    auto pixels = renderMaterialTexture(material, size);
    if (opaque) for (size_t i = 3; i < pixels.size(); i += 4) pixels[i] = 255;
    uint32_t t;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameterf(GL_TEXTURE_2D, 0x84FE /* anisotropy, ignored where unsupported */, 8);
    while (glGetError() != GL_NO_ERROR) {}
    return t;
}

uint32_t StudioRenderer::materialTexture(BF_MaterialType material) {
    uint32_t& t = textures_[material];
    return t ? t : t = uploadMaterial(material, 768, false);
}

uint32_t StudioRenderer::swatchTexture(BF_MaterialType material) {
    uint32_t& t = swatches_[material];
    return t ? t : t = uploadMaterial(material, 256, true);
}

void StudioRenderer::upload(GpuMesh& gpu, const DesignMesh& mesh) {
    if (!gpu.vao) {
        glGenVertexArrays(1, &gpu.vao);
        glGenBuffers(1, &gpu.vbo);
        glGenBuffers(1, &gpu.ebo);
    }
    glBindVertexArray(gpu.vao);
    glBindBuffer(GL_ARRAY_BUFFER, gpu.vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(mesh.vertices.size() * sizeof(BF_GpuVertex)), mesh.vertices.data(), GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, gpu.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(mesh.indices.size() * sizeof(uint32_t)), mesh.indices.data(), GL_DYNAMIC_DRAW);
    const size_t offsets[3] = {offsetof(BF_GpuVertex, px), offsetof(BF_GpuVertex, nx), offsetof(BF_GpuVertex, u)};
    for (GLuint i = 0; i < 3; ++i) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, i == 2 ? 2 : 3, GL_FLOAT, GL_FALSE, sizeof(BF_GpuVertex), reinterpret_cast<const void*>(offsets[i]));
    }
    glBindVertexArray(0);
}

void StudioRenderer::setMesh(DesignMesh mesh) {
    mesh_ = std::move(mesh);
    if (init()) upload(gpu_, mesh_);
    main_.samples = 0;
}

void StudioRenderer::release(Target& t) {
    for (uint32_t* f : {&t.sampleFbo, &t.sumFbo[0], &t.sumFbo[1], &t.maskFbo, &t.outFbo}) if (*f) glDeleteFramebuffers(1, f);
    for (uint32_t* x : {&t.sampleColor, &t.sampleDepth, &t.sumColor[0], &t.sumColor[1], &t.mask, &t.out}) if (*x) glDeleteTextures(1, x);
    t = {};
}

void StudioRenderer::resize(Target& t, int w, int h) {
    if (t.width == w && t.height == h) return;
    release(t);
    t.width = w;
    t.height = h;
    auto attach = [](uint32_t& fbo, uint32_t color, uint32_t depth) {
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, color, 0);
        if (depth) glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depth, 0);
    };
    t.sampleColor = makeTexture(GL_RGBA16F, w, h, GL_RGBA, GL_FLOAT);
    t.sampleDepth = makeTexture(GL_DEPTH_COMPONENT24, w, h, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT);
    for (int i = 0; i < 2; ++i) {
        t.sumColor[i] = makeTexture(GL_RGBA32F, w, h, GL_RGBA, GL_FLOAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        attach(t.sumFbo[i], t.sumColor[i], 0);
    }
    t.mask = makeTexture(GL_RGBA8, w, h, GL_RGBA, GL_UNSIGNED_BYTE);
    t.out = makeTexture(GL_RGBA8, w, h, GL_RGBA, GL_UNSIGNED_BYTE);
    attach(t.sampleFbo, t.sampleColor, t.sampleDepth);
    attach(t.maskFbo, t.mask, 0);
    attach(t.outFbo, t.out, 0);
}

glm::mat4 StudioRenderer::drawShadow(const GpuMesh& gpu, const DesignMesh& mesh, uint32_t fbo, glm::vec3 dir, glm::vec3 center, float r) {
    glm::vec3 up = std::abs(dir.y) > .95f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0);
    glm::mat4 m = glm::ortho(-r, r, -r, r, 0.f, 4 * r) * glm::lookAt(center + dir * 2.f * r, center, up);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, kShadowSize, kShadowSize);
    glClear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(depthProgram_);
    Uniforms{depthProgram_}.set("uViewProj", m);
    glBindVertexArray(gpu.vao);
    for (const auto& range : mesh.ranges)
        if (materialInfo(range.material).opacity > .9f)
            glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(range.indexCount), GL_UNSIGNED_INT, reinterpret_cast<const void*>(static_cast<uintptr_t>(range.indexOffset) * 4));
    return m;
}

void StudioRenderer::addSample(Target& t, const GpuMesh& gpu, const DesignMesh& mesh, const Camera& camera, const RenderOptions& options, bool preview) {
    glm::vec3 lo(1e9f), hi(-1e9f);
    for (const auto& v : mesh.vertices) { glm::vec3 p(v.px, v.py, v.pz); lo = glm::min(lo, p); hi = glm::max(hi, p); }
    if (mesh.vertices.empty()) lo = hi = glm::vec3(0);
    glm::vec3 center = (lo + hi) * .5f;
    float radius = glm::length(hi - lo) * .5f + .05f;

    const int i = t.samples + 1;
    const float two = 6.2831853f;
    float u1 = halton(i, 2), u2 = halton(i, 3), u3 = halton(i, 5), u4 = halton(i, 7);
    glm::vec3 key = glm::normalize(glm::vec3(-.62f, 1.05f, .68f));
    glm::vec3 side = glm::normalize(glm::cross(key, glm::vec3(0, 1, 0))), over = glm::cross(side, key);
    float r = .24f * std::sqrt(u1);
    glm::vec3 keyDir = glm::normalize(key + side * r * std::cos(two * u2) + over * r * std::sin(two * u2));
    float y = .04f + .96f * u3, h = std::sqrt(1 - y * y);
    glm::vec3 skyDir(h * std::cos(two * u4), y, h * std::sin(two * u4));

    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    glm::mat4 keyM = drawShadow(gpu, mesh, shadowFbo_[0], keyDir, center, radius);
    glm::mat4 skyM = drawShadow(gpu, mesh, shadowFbo_[1], skyDir, center, radius);

    glBindFramebuffer(GL_FRAMEBUFFER, t.sampleFbo);
    glViewport(0, 0, t.width, t.height);
    glm::vec3 bg = linear(options.backdrop);
    glClearColor(bg.r, bg.g, bg.b, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glm::mat4 proj = camera.projection(static_cast<float>(t.width) / static_cast<float>(t.height));
    proj[2][0] += (halton(i, 11) - .5f) * 2 / static_cast<float>(t.width) * 1.3f;
    proj[2][1] += (halton(i, 13) - .5f) * 2 / static_cast<float>(t.height) * 1.3f;
    glm::mat4 vp = proj * camera.view();

    auto lighting = [&](uint32_t program) {
        glUseProgram(program);
        Uniforms u{program};
        u.set("uViewProj", vp);
        u.set("uKeyMatrix", keyM);
        u.set("uSkyMatrix", skyM);
        u.set("uKeyDir", keyDir);
        u.set("uSkyDir", skyDir);
        u.set("uKeyShadow", 1);
        u.set("uSkyShadow", 2);
        u.set("uBlur", preview ? .014f : .0011f);
        u.set("uTexel", 2 * radius / kShadowSize);
        u.set("uBackdrop", bg);
        return u;
    };
    for (int s = 0; s < 2; ++s) { glActiveTexture(GL_TEXTURE1 + static_cast<GLenum>(s)); glBindTexture(GL_TEXTURE_2D, shadowTex_[s]); }
    glActiveTexture(GL_TEXTURE0);

    Uniforms f = lighting(floorProgram_);
    f.set("uCenter", center);
    f.set("uExtent", std::max(3.f, radius * 4));
    glBindVertexArray(emptyVao_);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);

    Uniforms u = lighting(litProgram_);
    u.set("uTexture", 0);
    u.set("uEye", camera.eye());
    glBindVertexArray(gpu.vao);
    for (int pass = 0; pass < 2; ++pass) {
        if (pass) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); }
        for (const auto& range : mesh.ranges) {
            const MaterialInfo& m = materialInfo(range.material);
            if ((m.opacity < 1) != (pass == 1)) continue;
            glBindTexture(GL_TEXTURE_2D, materialTexture(range.material));
            u.set("uTile", m.tileCm * .01f);
            u.set("uRough", m.roughness);
            u.set("uMetal", m.metallic);
            u.set("uOpacity", m.opacity);
            float bump = 0, sheen = 0;
            switch (m.pattern) {
                case SurfacePattern::WoodGrain: bump = .00025f; break;
                case SurfacePattern::Weave: bump = .0012f; sheen = .35f; break;
                case SurfacePattern::Boucle: bump = .0045f; sheen = .4f; break;
                case SurfacePattern::Velvet: bump = .0003f; sheen = 1; break;
                case SurfacePattern::Pebbled: bump = .0008f; break;
                case SurfacePattern::Travertine: bump = .0008f; break;
                default: break;
            }
            u.set("uBump", bump);
            u.set("uSheen", sheen);
            glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(range.indexCount), GL_UNSIGNED_INT, reinterpret_cast<const void*>(static_cast<uintptr_t>(range.indexOffset) * 4));
        }
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_DEPTH_TEST);

    // Running average
    glDisable(GL_BLEND);
    glBindFramebuffer(GL_FRAMEBUFFER, t.sumFbo[1 - t.current]);
    glUseProgram(sumProgram_);
    Uniforms c{sumProgram_};
    c.set("uTexture", 0);
    c.set("uPrevious", 1);
    c.set("uWeight", 1.f / static_cast<float>(t.samples + 1));
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, t.sumColor[t.current]);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, t.sampleColor);
    glBindVertexArray(emptyVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    t.current = 1 - t.current;
    ++t.samples;
}

void StudioRenderer::resolve(Target& t, const GpuMesh* gpu, const DesignMesh* mesh, const Camera& camera, const RenderOptions& options) {
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_FRAMEBUFFER, t.maskFbo);
    glViewport(0, 0, t.width, t.height);
    glClearColor(0, 0, 0, 0);
    glClear(GL_COLOR_BUFFER_BIT);
    if (gpu && (options.selected || options.hovered)) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        glUseProgram(maskProgram_);
        Uniforms u{maskProgram_};
        u.set("uViewProj", camera.projection(static_cast<float>(t.width) / static_cast<float>(t.height)) * camera.view());
        glBindVertexArray(gpu->vao);
        for (const auto& r : mesh->ranges) {
            if (r.partId != options.selected && r.partId != options.hovered) continue;
            u.set("uMask", glm::vec4(r.partId == options.selected, r.partId == options.hovered, 0, 0));
            glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(r.indexCount), GL_UNSIGNED_INT, reinterpret_cast<const void*>(static_cast<uintptr_t>(r.indexOffset) * 4));
        }
        glDisable(GL_BLEND);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, t.outFbo);
    glUseProgram(resolveProgram_);
    Uniforms u{resolveProgram_};
    u.set("uTexture", 0);
    u.set("uMask", 1);
    u.set("uOutline", options.outlinePixels);
    u.set("uAccent", glm::vec3(.16f, .36f, .90f));
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, t.mask);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, t.sumColor[t.current]);
    glBindVertexArray(emptyVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

uint32_t StudioRenderer::render(int w, int h, const Camera& camera, const RenderOptions& options) {
    if (!init()) return 0;
    resize(main_, std::max(w, 8), std::max(h, 8));
    glm::mat4 view = camera.view(), proj = camera.projection(1);
    if (view != main_.lastView || proj != main_.lastProjection || options.backdrop != main_.lastBackdrop) main_.samples = 0;
    main_.lastView = view;
    main_.lastProjection = proj;
    main_.lastBackdrop = options.backdrop;
    for (int i = 0; i < options.samplesPerFrame && main_.samples < kSettled; ++i)
        addSample(main_, gpu_, mesh_, camera, options, main_.samples < 4);
    resolve(main_, &gpu_, &mesh_, camera, options);
    return main_.out;
}

uint32_t StudioRenderer::thumbnail(const FurnitureDesign& design, int w, int h, glm::vec3 backdrop) {
    if (!init()) return 0;
    DesignMesh mesh = buildDesignMesh(design);
    GpuMesh gpu;
    upload(gpu, mesh);
    Camera cam;
    cam.yaw = 34;
    cam.pitch = 15;
    cam.fov = 24;
    cam.frame(design.bounds(), static_cast<float>(w) / static_cast<float>(h), 1.16f);
    Target t;
    resize(t, w, h);
    RenderOptions options;
    options.backdrop = backdrop;
    for (int i = 0; i < 32; ++i) addSample(t, gpu, mesh, cam, options, false);
    resolve(t, nullptr, nullptr, cam, options);
    uint32_t out = t.out;
    t.out = 0;
    release(t);
    glDeleteVertexArrays(1, &gpu.vao);
    glDeleteBuffers(1, &gpu.vbo);
    glDeleteBuffers(1, &gpu.ebo);
    return out;
}

void StudioRenderer::deleteTexture(uint32_t texture) { if (texture) glDeleteTextures(1, &texture); }

} // namespace BriansFurnishings::Studio
