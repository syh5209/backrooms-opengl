#include "Scene.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <set>
#include <cstdio>

static const int DX[4] = {0, 1, 0, -1};
static const int DZ[4] = {-1, 0, 1, 0};
static const int BIT[4] = {Scene::N, Scene::E, Scene::S, Scene::W};
static inline int opp(int d) { return (d + 2) % 4; }

static void pushQuad(std::vector<Vertex>& v, glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d,
                     glm::vec3 n, float mat, glm::vec2 ua, glm::vec2 ub, glm::vec2 uc, glm::vec2 ud) {
    // Ensure counter-clockwise winding when viewed from the normal side.
    if (glm::dot(glm::cross(b - a, c - a), n) < 0.0f) {
        std::swap(b, d);
        std::swap(ub, ud);
    }
    v.push_back({a, n, ua, mat});
    v.push_back({b, n, ub, mat});
    v.push_back({c, n, uc, mat});
    v.push_back({a, n, ua, mat});
    v.push_back({c, n, uc, mat});
    v.push_back({d, n, ud, mat});
}

void Scene::removeWall(int cx, int cz, int dir) {
    if (!inBounds(cx, cz)) return;
    int nx = cx + DX[dir], nz = cz + DZ[dir];
    mask[cz * gw + cx] &= (uint8_t)~BIT[dir];
    if (inBounds(nx, nz)) mask[nz * gw + nx] &= (uint8_t)~BIT[opp(dir)];
}

int Scene::openDirs(int cx, int cz, int* dirs) const {
    int n = 0;
    for (int d = 0; d < 4; ++d) {
        int nx = cx + DX[d], nz = cz + DZ[d];
        if (!inBounds(nx, nz)) continue;
        if (!(mask[cz * gw + cx] & BIT[d])) {
            if (dirs) dirs[n] = d;
            ++n;
        }
    }
    return n;
}

glm::vec3 Scene::cellCenter(int cx, int cz) const {
    return glm::vec3((cx + 0.5f) * cell, 0.0f, (cz + 0.5f) * cell);
}

float Scene::cellFloor(int cx, int cz) const {
    glm::vec3 c = cellCenter(cx, cz);
    return heightAt(c.x, c.z);
}

float Scene::heightAt(float x, float z) const {
    float h = 0.0f;
    for (const Ramp& r : ramps) {
        if (x < r.x0 || x > r.x1 || z < r.z0 || z > r.z1) continue;
        float s = (r.axis == 0 ? x : z) * r.dir;
        float denom = r.sJunction - r.sDead;
        if (std::fabs(denom) < 1e-6f) continue;
        float t = (r.sJunction - s) / denom;
        h += r.delta * std::clamp(t, 0.0f, 1.0f);
    }
    return h;
}

void Scene::generate(uint32_t seed) {
    std::mt19937 rng(seed);
    auto rf = [&]() { return std::uniform_real_distribution<float>(0.0f, 1.0f)(rng); };
    auto ri = [&](int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng); };

    mask.assign(gw * gh, 0xF);
    ramps.clear();
    lights.clear();
    lampPositions.clear();
    walls.clear();

    // 1. Randomized depth-first maze: guarantees a connected, branchy layout.
    std::vector<uint8_t> visited(gw * gh, 0);
    std::vector<int> stack;
    int startCell = ri(0, gw * gh - 1);
    visited[startCell] = 1;
    stack.push_back(startCell);
    while (!stack.empty()) {
        int c = stack.back();
        int cx = c % gw, cz = c / gw;
        int cand[4], nc = 0;
        for (int d = 0; d < 4; ++d) {
            int nx = cx + DX[d], nz = cz + DZ[d];
            if (inBounds(nx, nz) && !visited[nz * gw + nx]) cand[nc++] = d;
        }
        if (nc == 0) { stack.pop_back(); continue; }
        int d = cand[ri(0, nc - 1)];
        int nx = cx + DX[d], nz = cz + DZ[d];
        removeWall(cx, cz, d);
        visited[nz * gw + nx] = 1;
        stack.push_back(nz * gw + nx);
    }

    // 2. Extra loops: removes some dead ends and makes the space feel less linear.
    for (int cz = 0; cz < gh; ++cz) {
        for (int cx = 0; cx < gw; ++cx) {
            if (cx + 1 < gw && (mask[cz * gw + cx] & E) && rf() < 0.11f) removeWall(cx, cz, 1);
            if (cz + 1 < gh && (mask[cz * gw + cx] & S) && rf() < 0.11f) removeWall(cx, cz, 2);
        }
    }

    // 3. A few small open rooms for visual variety.
    for (int r = 0; r < 3; ++r) {
        int rx = ri(1, gw - 3), rz = ri(1, gh - 3);
        removeWall(rx, rz, 1);
        removeWall(rx, rz + 1, 1);
        removeWall(rx, rz, 2);
        removeWall(rx + 1, rz, 2);
    }

    // 4. Corridor statistics and a start position with at least two exits.
    stats = SceneStats{};
    stats.cells = gw * gh;
    std::vector<int> junctions, open2, deadEnds;
    for (int cz = 0; cz < gh; ++cz) {
        for (int cx = 0; cx < gw; ++cx) {
            int dirs[4];
            int n = openDirs(cx, cz, dirs);
            if (n == 1) ++stats.deadEnds, deadEnds.push_back(cz * gw + cx);
            if (n >= 3) ++stats.junctions, junctions.push_back(cz * gw + cx);
            if (n == 2) {
                ++stats.corridors;
                open2.push_back(cz * gw + cx);
            }
        }
    }

    int sc = junctions.empty() ? open2[ri(0, (int)open2.size() - 1)] : junctions[ri(0, (int)junctions.size() - 1)];
    int scx = sc % gw, scz = sc / gw;
    {
        // Prefer a start with a long straight sightline: it reads better and makes
        // the first seconds of play less claustrophobic.
        int bestRun = -1, bestCx = scx, bestCz = scz, bestDir = 0;
        for (int cz = 0; cz < gh; ++cz) {
            for (int cx = 0; cx < gw; ++cx) {
                int dirs[4];
                int n = openDirs(cx, cz, dirs);
                if (n < 2) continue;
                for (int k = 0; k < n; ++k) {
                    int d = dirs[k], run = 0;
                    int x = cx, z = cz;
                    while (run < 10 && inBounds(x, z) && !(mask[z * gw + x] & BIT[d])) {
                        ++run;
                        x += DX[d]; z += DZ[d];
                    }
                    if (run > bestRun) { bestRun = run; bestCx = cx; bestCz = cz; bestDir = d; }
                }
            }
        }
        scx = bestCx; scz = bestCz;
        startPos = cellCenter(scx, scz);
        startPos.y = 1.62f + cellFloor(scx, scz);
        startYaw = std::atan2((float)DZ[bestDir], (float)DX[bestDir]);
    }

    // 5. Slopes: put a ramp inside a straight dead-end corridor, rising toward the
    //    dead end. Because the corridor is closed on three sides, the height field
    //    is continuous everywhere the player can walk.
    struct RampCand { int cx, cz, dir, len; };
    std::vector<RampCand> cands;
    for (int c : deadEnds) {
        int cx = c % gw, cz = c / gw;
        int dirs[4];
        if (openDirs(cx, cz, dirs) != 1) continue;
        int d = dirs[0];
        int len = 1;
        for (int i = 1; i <= 4; ++i) {
            int nx = cx + DX[d] * i, nz = cz + DZ[d] * i;
            if (!inBounds(nx, nz)) break;
            int nd[4];
            if (openDirs(nx, nz, nd) != 2) break;
            bool hasBack = false, hasFwd = false;
            for (int k = 0; k < 2; ++k) {
                if (nd[k] == opp(d)) hasBack = true;
                if (nd[k] == d) hasFwd = true;
            }
            if (!hasBack || !hasFwd) break;
            ++len;
        }
        if (len >= 3) cands.push_back({cx, cz, d, std::min(len, 5)});
    }
    std::shuffle(cands.begin(), cands.end(), rng);

    auto overlaps = [&](const Ramp& r) {
        for (const Ramp& o : ramps) {
            if (r.x0 < o.x1 + 1.0f && r.x1 > o.x0 - 1.0f && r.z0 < o.z1 + 1.0f && r.z1 > o.z0 - 1.0f) return true;
        }
        return false;
    };

    int placed = 0;
    for (const RampCand& cd : cands) {
        if (placed >= 2) break;
        int cx = cd.cx, cz = cd.cz, d = cd.dir, L = cd.len;
        int ex = cx + DX[d] * (L - 1), ez = cz + DZ[d] * (L - 1); // junction-side cell
        Ramp r;
        r.axis = (DX[d] != 0) ? 0 : 1;
        r.dir = (float)(DX[d] != 0 ? DX[d] : DZ[d]);
        r.delta = (placed == 0) ? 1.15f : -0.85f;

        int minx = std::min(cx, ex), maxx = std::max(cx, ex);
        int minz = std::min(cz, ez), maxz = std::max(cz, ez);
        r.x0 = minx * cell; r.x1 = (maxx + 1) * cell;
        r.z0 = minz * cell; r.z1 = (maxz + 1) * cell;

        if (r.axis == 0) {
            float deadC = (DX[d] > 0) ? cx * cell : (cx + 1) * cell;
            float juncC = (DX[d] > 0) ? (ex + 1) * cell : ex * cell;
            r.sDead = deadC * r.dir;
            r.sJunction = juncC * r.dir;
        } else {
            float deadC = (DZ[d] > 0) ? cz * cell : (cz + 1) * cell;
            float juncC = (DZ[d] > 0) ? (ez + 1) * cell : ez * cell;
            r.sDead = deadC * r.dir;
            r.sJunction = juncC * r.dir;
        }
        if (r.sJunction < r.sDead) std::swap(r.sDead, r.sJunction);
        if (overlaps(r)) continue;
        ramps.push_back(r);
        ++placed;
    }
    stats.ramps = (int)ramps.size();

    // 6. Fluorescent lamps, always at least two, placed in open cells.
    for (int cz = 0; cz < gh; ++cz) {
        for (int cx = 0; cx < gw; ++cx) {
            int dirs[4];
            int n = openDirs(cx, cz, dirs);
            if (n < 2) continue;
            uint32_t h = (uint32_t)(cx * 73856093u) ^ (uint32_t)(cz * 19349663u) ^ seed;
            h = (h ^ (h >> 13)) * 1274126177u;
            if ((h & 3u) != 0u) continue;
            if ((int)lights.size() >= 12) break;
            glm::vec3 p = cellCenter(cx, cz);
            p.y = heightAt(p.x, p.z) + ceilH - 0.16f;
            Light L;
            L.pos = p;
            L.color = (lights.size() % 3 == 0) ? glm::vec3(1.00f, 0.93f, 0.76f)
                                               : glm::vec3(0.86f, 0.94f, 0.80f);
            L.intensity = 2.6f + rf() * 1.2f;
            L.radius = 10.0f + rf() * 3.5f;
            L.phase = rf() * 6.283f;
            lights.push_back(L);
            lampPositions.push_back(p);
        }
    }
    if (lights.size() < 2) {
        // Guarantee the lab requirement even on pathological layouts.
        for (int i = (int)lights.size(); i < 2; ++i) {
            glm::vec3 p = cellCenter(scx + i, scz);
            p.y = heightAt(p.x, p.z) + ceilH - 0.16f;
            Light L{p, glm::vec3(1.0f, 0.93f, 0.76f), 3.4f, 13.0f, 0.3f * i};
            lights.push_back(L);
            lampPositions.push_back(p);
        }
    }
    // The start cell must never be pitch black: add a lamp if none is nearby.
    {
        bool nearLight = false;
        for (const Light& L : lights)
            if (glm::length(L.pos - startPos) < 9.0f) { nearLight = true; break; }
        if (!nearLight) {
            glm::vec3 p = cellCenter(scx, scz);
            p.y = heightAt(p.x, p.z) + ceilH - 0.16f;
            lights.push_back(Light{p, glm::vec3(1.0f, 0.91f, 0.72f), 3.6f, 13.5f, 1.7f});
            lampPositions.push_back(p);
        }
    }
    stats.lamps = (int)lights.size();

    // Light the ramps so slopes are readable.
    for (const Ramp& r : ramps) {
        if ((int)lights.size() >= 16) break;
        int dcx, dcz;
        if (r.axis == 0) {
            dcx = (r.dir > 0) ? (int)(r.x1 / cell) - 1 : (int)(r.x0 / cell);
            dcz = (int)(((r.z0 + r.z1) * 0.5f) / cell);
        } else {
            dcz = (r.dir > 0) ? (int)(r.z1 / cell) - 1 : (int)(r.z0 / cell);
            dcx = (int)(((r.x0 + r.x1) * 0.5f) / cell);
        }
        glm::vec3 p = cellCenter(dcx, dcz);
        p.y = heightAt(p.x, p.z) + ceilH - 0.16f;
        lights.push_back(Light{p, glm::vec3(1.0f, 0.90f, 0.70f), 3.2f, 12.0f, 2.4f + r.delta});
        lampPositions.push_back(p);
    }

    // 7. Red exit sign in the dead end farthest from the start.
    float best = -1.0f;
    for (int c : deadEnds) {
        int cx = c % gw, cz = c / gw;
        glm::vec3 p = cellCenter(cx, cz);
        float d2 = (p.x - startPos.x) * (p.x - startPos.x) + (p.z - startPos.z) * (p.z - startPos.z);
        if (d2 > best) {
            best = d2;
            exitCell = c;
            int dirs[4];
            openDirs(cx, cz, dirs);
            exitDir = opp(dirs[0]); // wall side; normal points back into the cell
        }
    }

    // 8. A distant watcher silhouette in another dead end.
    watcherPos = glm::vec3(0);
    float wbest = -1.0f;
    for (int c : deadEnds) {
        if (c == exitCell) continue;
        int cx = c % gw, cz = c / gw;
        glm::vec3 p = cellCenter(cx, cz);
        float d2 = (p.x - startPos.x) * (p.x - startPos.x) + (p.z - startPos.z) * (p.z - startPos.z);
        if (d2 > wbest) { wbest = d2; watcherPos = p; }
    }
    watcherPos.y = heightAt(watcherPos.x, watcherPos.z);
    // A single dim, cold lamp above the watcher turns it into a backlit silhouette.
    if (glm::length(watcherPos) > 0.001f && lights.size() < 16) {
        glm::vec3 p(watcherPos.x, heightAt(watcherPos.x, watcherPos.z) + ceilH - 0.16f, watcherPos.z);
        lights.push_back(Light{p, glm::vec3(0.72f, 0.80f, 0.72f), 1.7f, 9.0f, 4.1f});
        lampPositions.push_back(p);
    }

    // 9. Collision / minimap wall segments (one per existing face).
    for (int cz = 0; cz < gh; ++cz) {
        for (int cx = 0; cx < gw; ++cx) {
            float x0 = cx * cell, x1 = (cx + 1) * cell;
            float z0 = cz * cell, z1 = (cz + 1) * cell;
            if (mask[cz * gw + cx] & N) walls.push_back({x0, z0, x1, z0});
            if (mask[cz * gw + cx] & S) walls.push_back({x0, z1, x1, z1});
            if (mask[cz * gw + cx] & W) walls.push_back({x0, z0, x0, z1});
            if (mask[cz * gw + cx] & E) walls.push_back({x1, z0, x1, z1});
        }
    }
}

void Scene::addWallFace(std::vector<Vertex>& v, float x1, float z1, float x2, float z2,
                        glm::vec3 n, float mat) const {
    float h1 = heightAt(x1, z1);
    float h2 = heightAt(x2, z2);
    float bottom = 0.18f;
    glm::vec3 b1(x1, h1 - bottom, z1), b2(x2, h2 - bottom, z2);
    glm::vec3 t2(x2, h2 + ceilH, z2), t1(x1, h1 + ceilH, z1);
    float len = std::sqrt((x2 - x1) * (x2 - x1) + (z2 - z1) * (z2 - z1));
    pushQuad(v, b1, b2, t2, t1, n, mat,
             {0.0f, b1.y}, {len, b2.y}, {len, t2.y}, {0.0f, t1.y});
}

void Scene::buildMesh(std::vector<Vertex>& v) const {
    v.clear();
    v.reserve(gw * gh * 30 + walls.size() * 6 + lights.size() * 6);

    for (int cz = 0; cz < gh; ++cz) {
        for (int cx = 0; cx < gw; ++cx) {
            float x0 = cx * cell, x1 = (cx + 1) * cell;
            float z0 = cz * cell, z1 = (cz + 1) * cell;
            float h00 = heightAt(x0, z0), h10 = heightAt(x1, z0);
            float h11 = heightAt(x1, z1), h01 = heightAt(x0, z1);

            // Floor (normal +Y)
            pushQuad(v, {x0, h00, z0}, {x1, h10, z0}, {x1, h11, z1}, {x0, h01, z1},
                     {0, 1, 0}, 1.0f,
                     {x0, z0}, {x1, z0}, {x1, z1}, {x0, z1});

            // Ceiling (normal -Y)
            pushQuad(v, {x0, h00 + ceilH, z0}, {x1, h10 + ceilH, z0},
                     {x1, h11 + ceilH, z1}, {x0, h01 + ceilH, z1},
                     {0, -1, 0}, 2.0f,
                     {x0, z0}, {x1, z0}, {x1, z1}, {x0, z1});

            uint8_t m = mask[cz * gw + cx];
            if (m & N) addWallFace(v, x0, z0, x1, z0, {0, 0, 1}, 0.0f);
            if (m & S) addWallFace(v, x1, z1, x0, z1, {0, 0, -1}, 0.0f);
            if (m & W) addWallFace(v, x0, z1, x0, z0, {1, 0, 0}, 0.0f);
            if (m & E) addWallFace(v, x1, z0, x1, z1, {-1, 0, 0}, 0.0f);
        }
    }

    // Emissive lamp panels just under the ceiling.
    for (const Light& L : lights) {
        float y = L.pos.y - 0.01f;
        float hx = 0.62f, hz = 0.16f;
        glm::vec3 a(L.pos.x - hx, y, L.pos.z - hz);
        glm::vec3 b(L.pos.x + hx, y, L.pos.z - hz);
        glm::vec3 c(L.pos.x + hx, y, L.pos.z + hz);
        glm::vec3 d(L.pos.x - hx, y, L.pos.z + hz);
        pushQuad(v, a, b, c, d, {0, -1, 0}, 3.0f, {0, 0}, {1, 0}, {1, 1}, {0, 1});
    }

    // Red exit sign on the dead-end wall.
    if (exitCell >= 0) {
        int cx = exitCell % gw, cz = exitCell / gw;
        float fx = (cx + 0.5f) * cell, fz = (cz + 0.5f) * cell;
        float y = heightAt(fx, fz) + 2.15f;
        float hw = 0.34f, hh = 0.13f;
        glm::vec3 n(0, 0, 0);
        glm::vec3 a, b, c, d;
        if (exitDir == N) {
            float z = cz * cell + 0.015f; n = {0, 0, 1};
            a = {fx - hw, y - hh, z}; b = {fx + hw, y - hh, z};
            c = {fx + hw, y + hh, z}; d = {fx - hw, y + hh, z};
        } else if (exitDir == S) {
            float z = (cz + 1) * cell - 0.015f; n = {0, 0, -1};
            a = {fx + hw, y - hh, z}; b = {fx - hw, y - hh, z};
            c = {fx - hw, y + hh, z}; d = {fx + hw, y + hh, z};
        } else if (exitDir == W) {
            float x = cx * cell + 0.015f; n = {1, 0, 0};
            a = {x, y - hh, fz + hw}; b = {x, y - hh, fz - hw};
            c = {x, y + hh, fz - hw}; d = {x, y + hh, fz + hw};
        } else {
            float x = (cx + 1) * cell - 0.015f; n = {-1, 0, 0};
            a = {x, y - hh, fz - hw}; b = {x, y - hh, fz + hw};
            c = {x, y + hh, fz + hw}; d = {x, y + hh, fz - hw};
        }
        pushQuad(v, a, b, c, d, n, 4.0f, {0, 0}, {1, 0}, {1, 1}, {0, 1});
    }
}

void Scene::resolveCollision(glm::vec3& p, float radius) const {
    for (int iter = 0; iter < 3; ++iter) {
        for (const Wall2& w : walls) {
            float vx = w.x2 - w.x1, vz = w.z2 - w.z1;
            float wx = p.x - w.x1, wz = p.z - w.z1;
            float len2 = vx * vx + vz * vz;
            float t = len2 > 1e-8f ? std::clamp((wx * vx + wz * vz) / len2, 0.0f, 1.0f) : 0.0f;
            float cx = w.x1 + vx * t, cz = w.z1 + vz * t;
            float dx = p.x - cx, dz = p.z - cz;
            float d2 = dx * dx + dz * dz;
            if (d2 < radius * radius) {
                float d = std::sqrt(std::max(d2, 1e-8f));
                float push = radius - d;
                p.x += dx / d * push;
                p.z += dz / d * push;
            }
        }
    }
    p.x = std::clamp(p.x, radius, gw * cell - radius);
    p.z = std::clamp(p.z, radius, gh * cell - radius);
}