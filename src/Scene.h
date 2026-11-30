#pragma once
#include <glm/glm.hpp>
#include <vector>
#include <cstdint>

struct Vertex {
    glm::vec3 pos;
    glm::vec3 nrm;
    glm::vec2 uv;
    float mat; // 0 wall, 1 floor, 2 ceiling, 3 lamp, 4 exit sign
};

struct Wall2 { float x1, z1, x2, z2; };

struct Light {
    glm::vec3 pos;
    glm::vec3 color;
    float intensity;
    float radius;
    float phase;
};

struct SceneStats {
    int cells = 0, corridors = 0, junctions = 0, deadEnds = 0, lamps = 0, ramps = 0;
};

// Procedural backrooms level. All geometry and lamp placement is generated from a
// 32-bit seed; nothing is loaded from external assets.
class Scene {
public:
    static constexpr int N = 1, E = 2, S = 4, W = 8;

    int gw = 21, gh = 21;
    float cell = 4.0f;
    float ceilH = 2.9f;

    std::vector<uint8_t> mask;      // wall bits per cell
    std::vector<Wall2> walls;       // 2D collision / minimap segments
    std::vector<Light> lights;
    std::vector<glm::vec3> lampPositions;

    struct Ramp {
        int axis;        // 0 = x, 1 = z
        float dir;       // +1 / -1, direction of travel into the dead end
        float sDead;     // dir*coordinate of the dead-end wall
        float sJunction; // dir*coordinate of the junction-side boundary
        float delta;
        float x0, z0, x1, z1; // strip rectangle for containment
    };
    std::vector<Ramp> ramps;

    glm::vec3 startPos{0, 1.62f, 0};
    float startYaw = 0;
    int exitCell = -1, exitDir = -1;
    glm::vec3 watcherPos{0};
    SceneStats stats;

    void generate(uint32_t seed);
    float heightAt(float x, float z) const;
    bool inBounds(int cx, int cz) const { return cx >= 0 && cz >= 0 && cx < gw && cz < gh; }
    int openDirs(int cx, int cz, int* dirs) const;
    void buildMesh(std::vector<Vertex>& verts) const;
    void resolveCollision(glm::vec3& p, float radius) const;
    glm::vec3 cellCenter(int cx, int cz) const;
    float cellFloor(int cx, int cz) const;

private:
    void removeWall(int cx, int cz, int dir);
    void addWallFace(std::vector<Vertex>& v, float x1, float z1, float x2, float z2,
                     glm::vec3 n, float mat) const;
};