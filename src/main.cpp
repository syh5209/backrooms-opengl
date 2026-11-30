#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "Scene.h"
#include "Shader.h"
#include "Camera.h"
#include "PngWriter.h"

#include <cstdio>
#include <cstddef>
#include <cstring>
#include <cmath>
#include <string>
#include <vector>
#include <algorithm>
#include <filesystem>
#include <chrono>

namespace fs = std::filesystem;

static int gWidth = 1280, gHeight = 720;
static float gLastX = 640, gLastY = 360;
static bool gFirstMouse = true;
static bool gCaptured = true;
static bool gShowMinimap = true;
static bool gScreenshotRequested = false;

static void framebufferSizeCallback(GLFWwindow*, int w, int h) {
    gWidth = w; gHeight = h;
    glViewport(0, 0, w, h);
}

static void mouseCallback(GLFWwindow*, double x, double y) {
    if (!gCaptured) return;
    if (gFirstMouse) { gLastX = (float)x; gLastY = (float)y; gFirstMouse = false; }
    Camera* cam = (Camera*)glfwGetWindowUserPointer(glfwGetCurrentContext());
    if (cam) cam->rotate((float)x - gLastX, (float)y - gLastY);
    gLastX = (float)x; gLastY = (float)y;
}

struct MapVertex { glm::vec2 p; glm::vec4 c; };

static GLuint makeMesh(const std::vector<Vertex>& verts) {
    GLuint vao, vbo;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, verts.size() * sizeof(Vertex), verts.data(), GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, pos));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, nrm));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, uv));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, mat));
    return vao;
}

static void addRect(std::vector<MapVertex>& out, float x0, float z0, float x1, float z1, glm::vec4 c) {
    out.push_back({{x0, z0}, c}); out.push_back({{x1, z0}, c}); out.push_back({{x1, z1}, c});
    out.push_back({{x0, z0}, c}); out.push_back({{x1, z1}, c}); out.push_back({{x0, z1}, c});
}

static void addThickLine(std::vector<MapVertex>& out, float x1, float z1, float x2, float z2,
                         float half, glm::vec4 c) {
    float dx = x2 - x1, dz = z2 - z1;
    float l = std::sqrt(dx * dx + dz * dz);
    if (l < 1e-5f) return;
    float nx = -dz / l * half, nz = dx / l * half;
    out.push_back({{x1 + nx, z1 + nz}, c}); out.push_back({{x2 + nx, z2 + nz}, c});
    out.push_back({{x2 - nx, z2 - nz}, c});
    out.push_back({{x1 + nx, z1 + nz}, c}); out.push_back({{x2 - nx, z2 - nz}, c});
    out.push_back({{x1 - nx, z1 - nz}, c});
}

struct RenderBuffers {
    GLuint fbo = 0, colorTex = 0, depthRbo = 0;
    int w = 0, h = 0;
};

static void createFBO(RenderBuffers& rb, int w, int h) {
    rb.w = w; rb.h = h;
    glGenFramebuffers(1, &rb.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, rb.fbo);
    glGenTextures(1, &rb.colorTex);
    glBindTexture(GL_TEXTURE_2D, rb.colorTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rb.colorTex, 0);
    glGenRenderbuffers(1, &rb.depthRbo);
    glBindRenderbuffer(GL_RENDERBUFFER, rb.depthRbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb.depthRbo);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        std::fprintf(stderr, "[fbo] incomplete\n");
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// ---------------------------------------------------------------- shots
struct Shot { glm::vec3 pos; float yaw; float pitch; std::string name; std::string note; };

static float yawTo(float dx, float dz) { return std::atan2(dz, dx); }

static int dirToCellDX(int d) { static const int DX[4] = {0, 1, 0, -1}; return DX[d]; }
static int dirToCellDZ(int d) { static const int DZ[4] = {-1, 0, 1, 0}; return DZ[d]; }

static std::vector<Shot> buildShots(const Scene& s) {
    std::vector<Shot> shots;

    // 1. Start corridor.
    shots.push_back({s.startPos, s.startYaw, 0.02f, "01_start_corridor",
                     "Starting corridor: warm fluorescent light, striped wallpaper and damp carpet."});

    // 2. A lamp seen from a short distance down its corridor.
    if (!s.lights.empty()) {
        glm::vec3 lp = s.lights[0].pos;
        int cx = (int)(lp.x / s.cell), cz = (int)(lp.z / s.cell);
        int dirs[4];
        int n = s.openDirs(cx, cz, dirs);
        if (n > 0) {
            int d = dirs[0];
            int nx = cx + dirToCellDX(d), nz = cz + dirToCellDZ(d);
            glm::vec3 p = s.cellCenter(nx, nz);
            p.y = s.heightAt(p.x, p.z) + 1.60f;
            shots.push_back({p, yawTo((float)-dirToCellDX(d), (float)-dirToCellDZ(d)), 0.30f,
                             "02_lamp_corridor",
                             "Fluorescent fixture: the main light source, with distance falloff and a cold green cast."});
        }
    }

    // 3. Ramp: stand at the junction end and look up the slope.
    if (!s.ramps.empty()) {
        const Scene::Ramp& r = s.ramps[0];
        int dcx, dcz;
        if (r.axis == 0) {
            dcx = (r.dir > 0) ? (int)(r.x1 / s.cell) - 1 : (int)(r.x0 / s.cell);
            dcz = (int)(((r.z0 + r.z1) * 0.5f) / s.cell);
        } else {
            dcz = (r.dir > 0) ? (int)(r.z1 / s.cell) - 1 : (int)(r.z0 / s.cell);
            dcx = (int)(((r.x0 + r.x1) * 0.5f) / s.cell);
        }
        int dx = (r.axis == 0) ? (int)r.dir : 0;
        int dz = (r.axis == 1) ? (int)r.dir : 0;
        glm::vec3 p = s.cellCenter(dcx - dx * 2, dcz - dz * 2);
        p.y = s.heightAt(p.x, p.z) + 1.62f;
        shots.push_back({p, yawTo((float)dx, (float)dz), 0.03f, "03_ramp",
                         "Sloped corridor: floor and ceiling follow a continuous height field, so the slope is walkable."});
    }

    // 4. Junction / branch, preferring one with a long sightline.
    {
        int bestRun = -1;
        float bestScore = -1e9f;
        glm::vec3 bp = s.startPos;
        float byaw = s.startYaw;
        for (int cz = 0; cz < s.gh; ++cz) {
            for (int cx = 0; cx < s.gw; ++cx) {
                int dirs[4];
                if (s.openDirs(cx, cz, dirs) < 3) continue;
                glm::vec3 cc = s.cellCenter(cx, cz);
                float dmin = 1e9f;
                for (const Light& L : s.lights) dmin = std::min(dmin, glm::length(cc - L.pos));
                for (int k = 0; k < 4; ++k) {
                    int d = dirs[k], run = 0, x = cx, z = cz;
                    while (run < 12 && x >= 0 && z >= 0 && x < s.gw && z < s.gh &&
                           !(s.mask[z * s.gw + x] & (1 << d))) {
                        ++run;
                        x += dirToCellDX(d); z += dirToCellDZ(d);
                    }
                    float score = run * 3.0f - std::min(dmin, 18.0f) * 2.5f;
                    if (score > bestScore) {
                        bestScore = score;
                        bestRun = run;
                        bp = cc;
                        bp.y = s.heightAt(bp.x, bp.z) + 1.62f;
                        byaw = yawTo((float)dirToCellDX(d), (float)dirToCellDZ(d));
                    }
                }
            }
        }
        (void)bestRun;
        shots.push_back({bp, byaw, 0.0f, "04_junction",
                         "A branch: the maze guarantees several junctions, so the player must choose a route."});
    }

    // 5. Exit sign / dead end.
    if (s.exitCell >= 0) {
        int cx = s.exitCell % s.gw, cz = s.exitCell / s.gw;
        int dirs[4];
        s.openDirs(cx, cz, dirs);
        int open = dirs[0];
        int px = cx + dirToCellDX(open), pz = cz + dirToCellDZ(open);
        glm::vec3 p = s.cellCenter(px, pz);
        p.y = s.heightAt(p.x, p.z) + 1.55f;
        shots.push_back({p, yawTo((float)-dirToCellDX(open), (float)-dirToCellDZ(open)), 0.02f,
                         "05_exit_deadend",
                         "Dead end with the red EXIT sign: a small navigational anchor in the dark."});
    }

    // 6. Watcher silhouette seen from down the corridor.
    {
        int cx = (int)(s.watcherPos.x / s.cell), cz = (int)(s.watcherPos.z / s.cell);
        if (s.inBounds(cx, cz)) {
            int dirs[4];
            int n = s.openDirs(cx, cz, dirs);
            if (n > 0) {
                int d = dirs[0];
                int px = cx + dirToCellDX(d), pz = cz + dirToCellDZ(d);
                glm::vec3 p = s.cellCenter(px, pz);
                p.y = s.heightAt(p.x, p.z) + 1.60f;
                shots.push_back({p, yawTo((float)-dirToCellDX(d), (float)-dirToCellDZ(d)), 0.0f,
                                 "06_watcher",
                                 "The watcher: a distant silhouette that fades out when approached."});
            }
        }
    }

    // 7. A lamp deep in the fog: strong distance cue and the loneliest light in the map.
    {
        int bestRun = -1;
        glm::vec3 bp = s.startPos;
        float byaw = s.startYaw;
        for (const Light& L : s.lights) {
            int lx = (int)(L.pos.x / s.cell), lz = (int)(L.pos.z / s.cell);
            if (!s.inBounds(lx, lz)) continue;
            int dirs[4];
            int n = s.openDirs(lx, lz, dirs);
            for (int k = 0; k < n; ++k) {
                int d = dirs[k], run = 0, x = lx, z = lz;
                while (run < 8 && x >= 0 && z >= 0 && x < s.gw && z < s.gh &&
                       !(s.mask[z * s.gw + x] & (1 << d))) {
                    ++run;
                    x += dirToCellDX(d); z += dirToCellDZ(d);
                }
                if (run < 3) continue;
                int steps = std::min(run, 4);
                glm::vec3 p = s.cellCenter(lx + dirToCellDX(d) * steps, lz + dirToCellDZ(d) * steps);
                p.y = s.heightAt(p.x, p.z) + 1.60f;
                if (run > bestRun) {
                    bestRun = run;
                    bp = p;
                    byaw = yawTo((float)-dirToCellDX(d), (float)-dirToCellDZ(d));
                }
            }
        }
        shots.push_back({bp, byaw, 0.045f, "07_dark_fog",
                         "A light deep in the fog: distance falloff and exponential fog swallow the corridor."});
    }
    return shots;
}

// ---------------------------------------------------------------- render
static void drawMinimap(GLuint mapShader, GLuint staticVao, GLuint staticCount,
                        GLuint dynVao, GLuint dynVbo, const Scene& scene, const Camera& cam,
                        int fbW, int fbH) {
    if (!gShowMinimap) return;

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    float uiScale = fbW / 1280.0f;
    int mapPx = (int)std::min(230.0f * uiScale, std::min(fbW, fbH) / 3.0f);
    float margin = 16.0f * uiScale;
    float cxPx = fbW - margin - mapPx * 0.5f;
    float cyPx = margin + mapPx * 0.5f;
    glm::vec2 offset(cxPx / fbW * 2.0f - 1.0f, 1.0f - cyPx / fbH * 2.0f);
    glm::vec2 half(mapPx / (float)fbW, mapPx / (float)fbH);

    glUseProgram(mapShader);
    glUniform2f(glGetUniformLocation(mapShader, "uCenter"), scene.gw * scene.cell * 0.5f,
                scene.gh * scene.cell * 0.5f);
    glUniform1f(glGetUniformLocation(mapShader, "uWorldHalf"), scene.gw * scene.cell * 0.5f);
    glUniform2f(glGetUniformLocation(mapShader, "uOffset"), offset.x, offset.y);
    glUniform2f(glGetUniformLocation(mapShader, "uHalf"), half.x, half.y);

    glBindVertexArray(staticVao);
    glDrawArrays(GL_TRIANGLES, 0, staticCount);

    // Player arrow (dynamic).
    std::vector<MapVertex> dyn;
    glm::vec3 f(std::cos(cam.yaw), 0, std::sin(cam.yaw));
    glm::vec3 r(-std::sin(cam.yaw), 0, std::cos(cam.yaw));
    glm::vec3 tip = cam.pos + f * 1.35f;
    glm::vec3 a = cam.pos - f * 0.65f + r * 0.75f;
    glm::vec3 b = cam.pos - f * 0.65f - r * 0.75f;
    glm::vec4 pc(0.35f, 1.0f, 0.65f, 1.0f);
    dyn.push_back({{tip.x, tip.z}, pc});
    dyn.push_back({{a.x, a.z}, pc});
    dyn.push_back({{b.x, b.z}, pc});

    glBindVertexArray(dynVao);
    glBindBuffer(GL_ARRAY_BUFFER, dynVbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, dyn.size() * sizeof(MapVertex), dyn.data());
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)dyn.size());

    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

static void renderFrame(GLuint meshVao, GLsizei meshCount, GLuint figureVao, GLuint figureVbo,
                        Shader& sceneShader, Shader& figureShader, Shader& mapShader,
                        GLuint mapStaticVao, GLuint mapStaticCount, GLuint mapDynVao, GLuint mapDynVbo,
                        const Scene& scene, const Camera& cam, float time, int fbW, int fbH,
                        bool drawOverlay) {
    glViewport(0, 0, fbW, fbH);
    glClearColor(0.055f, 0.050f, 0.040f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);

    glm::mat4 view = cam.view();
    glm::mat4 proj = cam.projection((float)fbW / (float)fbH);

    sceneShader.use();
    sceneShader.set("uView", view);
    sceneShader.set("uProj", proj);
    sceneShader.set("uCamPos", cam.pos);
    sceneShader.set("uFogColor", glm::vec3(0.135f, 0.120f, 0.090f));
    sceneShader.set("uFogDensity", 0.052f);
    sceneShader.set("uTime", time);
    sceneShader.set("uResolution", glm::vec2((float)fbW, (float)fbH));

    int n = (int)std::min<size_t>(scene.lights.size(), 16);
    sceneShader.set("uNumLights", n);
    for (int i = 0; i < n; ++i) {
        const Light& L = scene.lights[i];
        // Gentle, non-strobing electrical flicker.
        float flick = 0.92f + 0.08f * std::sin(time * 2.7f + L.phase) * std::sin(time * 0.73f + L.phase * 2.1f);
        std::string idx = "[" + std::to_string(i) + "]";
        sceneShader.set("uLightPos" + idx, L.pos);
        sceneShader.set("uLightColor" + idx, L.color);
        sceneShader.set("uLightData" + idx, glm::vec2(L.intensity * flick, L.radius));
    }
    glBindVertexArray(meshVao);
    glDrawArrays(GL_TRIANGLES, 0, meshCount);

    // Watcher billboard, only visible at a distance.
    float wdist = glm::length(scene.watcherPos - cam.pos);
    float walpha = 0.0f;
    if (wdist > 2.5f) walpha = std::min(1.0f, (wdist - 2.5f) / 3.0f) * 0.90f;
    if (wdist > 40.0f) walpha *= std::max(0.0f, 1.0f - (wdist - 40.0f) / 12.0f);
    if (walpha > 0.01f) {
        glm::vec3 center = scene.watcherPos + glm::vec3(0, 0.04f, 0);
        glm::vec3 fwd = cam.forward();
        glm::vec3 right = glm::normalize(glm::cross(fwd, glm::vec3(0, 1, 0)));
        glm::vec3 up(0, 1, 0);
        float hw = 0.52f, hh = 2.05f;
        std::vector<glm::vec2> quad = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
        glBindVertexArray(figureVao);
        glBindBuffer(GL_ARRAY_BUFFER, figureVbo);
        std::vector<float> uv;
        for (auto& q : quad) { uv.push_back(q.x); uv.push_back(q.y); }
        glBufferSubData(GL_ARRAY_BUFFER, 0, uv.size() * sizeof(float), uv.data());

        figureShader.use();
        figureShader.set("uView", view);
        figureShader.set("uProj", proj);
        figureShader.set("uCenter", center);
        figureShader.set("uRight", right * (hw * 2.0f));
        figureShader.set("uUp", up * hh);
        figureShader.set("uSize", glm::vec2(1.0f, 1.0f));
        figureShader.set("uAlpha", walpha);

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);
        glBindVertexArray(figureVao);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glEnable(GL_CULL_FACE);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }

    if (drawOverlay) {
        drawMinimap(mapShader.id, mapStaticVao, mapStaticCount, mapDynVao, mapDynVbo,
                    scene, cam, fbW, fbH);
    }
}

static bool saveFramebuffer(const std::string& path, int w, int h);

// 2x2 supersampled read-back, used for the deterministic capture mode so the
// documentation screenshots have clean edges.
static bool saveFramebufferSS(const std::string& path, int srcW, int srcH, int dstW, int dstH, int factor) {
    std::vector<unsigned char> rgba((size_t)srcW * srcH * 4);
    glReadPixels(0, 0, srcW, srcH, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    std::vector<unsigned char> rgb((size_t)dstW * dstH * 3);
    for (int y = 0; y < dstH; ++y) {
        for (int x = 0; x < dstW; ++x) {
            int rs = 0, gs = 0, bs = 0;
            for (int fy = 0; fy < factor; ++fy) {
                int sy = srcH - 1 - (y * factor + fy);
                for (int fx = 0; fx < factor; ++fx) {
                    int sx = x * factor + fx;
                    const unsigned char* s = &rgba[((size_t)sy * srcW + sx) * 4];
                    rs += s[0]; gs += s[1]; bs += s[2];
                }
            }
            int n = factor * factor;
            unsigned char* d = &rgb[((size_t)y * dstW + x) * 3];
            d[0] = (unsigned char)(rs / n);
            d[1] = (unsigned char)(gs / n);
            d[2] = (unsigned char)(bs / n);
        }
    }
    return png::write(path.c_str(), dstW, dstH, rgb.data());
}

static bool saveFramebuffer(const std::string& path, int w, int h) {
    std::vector<unsigned char> rgba((size_t)w * h * 4);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    std::vector<unsigned char> rgb((size_t)w * h * 3);
    for (int y = 0; y < h; ++y) {
        int sy = h - 1 - y;
        for (int x = 0; x < w; ++x) {
            const unsigned char* s = &rgba[((size_t)sy * w + x) * 4];
            unsigned char* d = &rgb[((size_t)y * w + x) * 3];
            d[0] = s[0]; d[1] = s[1]; d[2] = s[2];
        }
    }
    return png::write(path.c_str(), w, h, rgb.data());
}

int main(int argc, char** argv) {
    uint32_t seed = (uint32_t)std::chrono::system_clock::now().time_since_epoch().count();
    bool capture = false;
    std::string shotDir = "screenshots";
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--seed" && i + 1 < argc) seed = (uint32_t)std::strtoul(argv[++i], nullptr, 10);
        else if (a == "--capture") capture = true;
        else if (a == "--shots" && i + 1 < argc) shotDir = argv[++i];
        else if (a == "--width" && i + 1 < argc) gWidth = std::atoi(argv[++i]);
        else if (a == "--height" && i + 1 < argc) gHeight = std::atoi(argv[++i]);
        else if (a == "--fixed-seed") seed = 20261130u;
    }
    if (capture) seed = 20261130u;

    if (!glfwInit()) { std::fprintf(stderr, "glfwInit failed\n"); return 1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    if (capture) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);

    GLFWwindow* window = glfwCreateWindow(gWidth, gHeight, "Backrooms", nullptr, nullptr);
    if (!window) { std::fprintf(stderr, "glfwCreateWindow failed\n"); glfwTerminate(); return 2; }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(capture ? 0 : 1);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::fprintf(stderr, "glad load failed\n"); return 3;
    }
    std::printf("GL %s | %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));

    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);

    Camera camera;
    Scene scene;
    scene.generate(seed);
    std::printf("seed=%u | corridors=%d junctions=%d deadEnds=%d lamps=%d ramps=%d\n",
                seed, scene.stats.corridors, scene.stats.junctions, scene.stats.deadEnds,
                scene.stats.lamps, scene.stats.ramps);

    Shader sceneShader, figureShader, mapShader;
    std::string base = "shaders/";
    if (!sceneShader.load(base + "scene.vert", base + "scene.frag")) return 4;
    if (!figureShader.load(base + "figure.vert", base + "figure.frag")) return 4;
    if (!mapShader.load(base + "minimap.vert", base + "minimap.frag")) return 4;

    std::vector<Vertex> verts;
    scene.buildMesh(verts);
    GLuint meshVao = makeMesh(verts);
    GLsizei meshCount = (GLsizei)verts.size();
    int mat4 = 0;
    for (const Vertex& vv : verts) if (vv.mat > 3.5f) ++mat4;
    std::printf("mesh: %zu vertices (%zu triangles), exit sign verts %d, exitCell %d exitDir %d\n",
                verts.size(), verts.size() / 3, mat4, scene.exitCell, scene.exitDir);

    // Figure quad
    GLuint figureVao, figureVbo;
    glGenVertexArrays(1, &figureVao);
    glGenBuffers(1, &figureVbo);
    glBindVertexArray(figureVao);
    glBindBuffer(GL_ARRAY_BUFFER, figureVbo);
    glBufferData(GL_ARRAY_BUFFER, 6 * 2 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);

    // Minimap static geometry
    std::vector<MapVertex> mapStatic;
    float worldSize = scene.gw * scene.cell;
    addRect(mapStatic, 0, 0, worldSize, worldSize, glm::vec4(0.015f, 0.018f, 0.014f, 0.58f));
    glm::vec4 borderCol(0.65f, 0.66f, 0.55f, 0.9f);
    addRect(mapStatic, 0, 0, worldSize, 0.45f, borderCol);
    addRect(mapStatic, 0, worldSize - 0.45f, worldSize, worldSize, borderCol);
    addRect(mapStatic, 0, 0, 0.45f, worldSize, borderCol);
    addRect(mapStatic, worldSize - 0.45f, 0, worldSize, worldSize, borderCol);

    for (const Wall2& w : scene.walls)
        addThickLine(mapStatic, w.x1, w.z1, w.x2, w.z2, 0.14f, glm::vec4(0.72f, 0.70f, 0.55f, 0.85f));
    for (const Light& L : scene.lights)
        addRect(mapStatic, L.pos.x - 0.45f, L.pos.z - 0.45f, L.pos.x + 0.45f, L.pos.z + 0.45f,
                glm::vec4(1.0f, 0.88f, 0.45f, 0.95f));
    if (scene.exitCell >= 0) {
        glm::vec3 p = scene.cellCenter(scene.exitCell % scene.gw, scene.exitCell / scene.gw);
        addRect(mapStatic, p.x - 0.7f, p.z - 0.7f, p.x + 0.7f, p.z + 0.7f,
                glm::vec4(1.0f, 0.15f, 0.1f, 0.95f));
    }

    GLuint mapStaticVao, mapStaticVbo, mapDynVao, mapDynVbo;
    glGenVertexArrays(1, &mapStaticVao);
    glGenBuffers(1, &mapStaticVbo);
    glBindVertexArray(mapStaticVao);
    glBindBuffer(GL_ARRAY_BUFFER, mapStaticVbo);
    glBufferData(GL_ARRAY_BUFFER, mapStatic.size() * sizeof(MapVertex), mapStatic.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(MapVertex), (void*)offsetof(MapVertex, p));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(MapVertex), (void*)offsetof(MapVertex, c));

    glGenVertexArrays(1, &mapDynVao);
    glGenBuffers(1, &mapDynVbo);
    glBindVertexArray(mapDynVao);
    glBindBuffer(GL_ARRAY_BUFFER, mapDynVbo);
    glBufferData(GL_ARRAY_BUFFER, 16 * sizeof(MapVertex), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(MapVertex), (void*)offsetof(MapVertex, p));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(MapVertex), (void*)offsetof(MapVertex, c));

    camera.pos = scene.startPos;
    camera.yaw = scene.startYaw;

    if (capture) {
        RenderBuffers rb;
        createFBO(rb, gWidth * 2, gHeight * 2);
        fs::create_directories(shotDir);
        auto shots = buildShots(scene);
        int idx = 0;
        for (const Shot& s : shots) {
            camera.pos = s.pos;
            camera.yaw = s.yaw;
            camera.pitch = s.pitch;
            glBindFramebuffer(GL_FRAMEBUFFER, rb.fbo);
            renderFrame(meshVao, meshCount, figureVao, figureVbo, sceneShader, figureShader, mapShader,
                        mapStaticVao, (GLuint)mapStatic.size(), mapDynVao, mapDynVbo,
                        scene, camera, 4.0f + idx * 1.37f, gWidth * 2, gHeight * 2, true);
            glFinish();
            std::string path = shotDir + "/" + s.name + ".png";
            bool ok = saveFramebufferSS(path, gWidth * 2, gHeight * 2, gWidth, gHeight, 2);
            std::printf("[shot] %s %s\n", ok ? "saved" : "FAILED", path.c_str());
            ++idx;
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glfwDestroyWindow(window);
        glfwTerminate();
        return 0;
    }

    glfwSetWindowUserPointer(window, &camera);
    glfwSetCursorPosCallback(window, mouseCallback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glfwSetWindowUserPointer(window, &camera);

    double last = glfwGetTime();
    double fpsTimer = 0.0;
    int frames = 0;
    double fps = 0.0;
    double bobPhase = 0.0;

    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();
        float dt = (float)std::min(now - last, 0.05);
        last = now;

        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) {
            gCaptured = !gCaptured;
            glfwSetInputMode(window, GLFW_CURSOR, gCaptured ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
            gFirstMouse = true;
            // Debounce: wait for release.
            while (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwPollEvents();
        }

        glm::vec3 fwd(std::cos(camera.yaw), 0, std::sin(camera.yaw));
        glm::vec3 right(-std::sin(camera.yaw), 0, std::cos(camera.yaw));
        glm::vec3 wish(0);
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) wish += fwd;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) wish -= fwd;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) wish += right;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) wish -= right;
        float speed = (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
                       glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS) ? 4.6f : 2.5f;
        if (glm::length(wish) > 0.01f) {
            wish = glm::normalize(wish) * speed * dt;
            camera.pos.x += wish.x;
            camera.pos.z += wish.z;
            scene.resolveCollision(camera.pos, 0.34f);
            bobPhase += speed * dt * 2.3;
        }
        float floorH = scene.heightAt(camera.pos.x, camera.pos.z);
        camera.pos.y = floorH + 1.62f + std::sin(bobPhase) * 0.018f;

        if (glfwGetKey(window, GLFW_KEY_F12) == GLFW_PRESS) gScreenshotRequested = true;

        renderFrame(meshVao, meshCount, figureVao, figureVbo, sceneShader, figureShader, mapShader,
                    mapStaticVao, (GLuint)mapStatic.size(), mapDynVao, mapDynVbo,
                    scene, camera, (float)now, gWidth, gHeight, true);

        if (gScreenshotRequested) {
            gScreenshotRequested = false;
            fs::create_directories("screenshots");
            auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch()).count();
            std::string path = "screenshots/manual_" + std::to_string(ms) + ".png";
            if (saveFramebuffer(path, gWidth, gHeight)) std::printf("[shot] %s\n", path.c_str());
        }

        glfwSwapBuffers(window);
        glfwPollEvents();

        ++frames;
        fpsTimer += dt;
        if (fpsTimer >= 0.25) {
            fps = frames / fpsTimer;
            frames = 0;
            fpsTimer = 0.0;
            char title[256];
            std::snprintf(title, sizeof(title), "Backrooms | FPS %.0f | pos (%.2f, %.2f, %.2f)",
                          fps, camera.pos.x, camera.pos.y, camera.pos.z);
            glfwSetWindowTitle(window, title);
        }
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}