#version 330 core

in vec3 vWorld;
in vec3 vNormal;
in vec2 vUV;
in float vMat;

out vec4 FragColor;

#define MAX_LIGHTS 16

uniform vec3  uCamPos;
uniform vec3  uLightPos[MAX_LIGHTS];
uniform vec3  uLightColor[MAX_LIGHTS];
uniform vec2  uLightData[MAX_LIGHTS]; // x = intensity, y = radius
uniform int   uNumLights;

uniform vec3  uFogColor;
uniform float uFogDensity;
uniform float uTime;
uniform vec2  uResolution;

// ---------------------------------------------------------------- noise utils
float hash12(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}

float hash13(vec3 p) {
    p = fract(p * 0.1031);
    p += dot(p, p.zyx + 31.32);
    return fract((p.x + p.y) * p.z);
}

float vnoise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    float a = hash12(i);
    float b = hash12(i + vec2(1.0, 0.0));
    float c = hash12(i + vec2(0.0, 1.0));
    float d = hash12(i + vec2(1.0, 1.0));
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}

float fbm(vec2 p) {
    float v = 0.0;
    float a = 0.5;
    mat2 rot = mat2(0.80, 0.60, -0.60, 0.80);
    for (int i = 0; i < 5; ++i) {
        v += a * vnoise(p);
        p = rot * p * 2.03 + 11.7;
        a *= 0.5;
    }
    return v;
}

// ---------------------------------------------------------------- materials
vec3 wallpaper(vec2 uv, vec3 n) {
    float u = uv.x;
    float v = uv.y;

    vec3 base = vec3(0.64, 0.57, 0.36);
    // Slightly different dye lot per wall run.
    base *= 0.90 + 0.20 * hash12(floor(vec2(u * 0.12, v * 0.05)));

    // Narrow vertical stripes of the cheap hotel wallpaper.
    float stripe = smoothstep(0.46, 0.54, fract(u * 3.4));
    base *= mix(1.0, 0.86, stripe);

    // Faint floral / damask motif: a periodic lattice of soft blobs.
    vec2 g = fract(vec2(u * 1.7, v * 1.7)) - 0.5;
    float motif = smoothstep(0.34, 0.05, length(g * vec2(1.0, 1.3)));
    base = mix(base, base * vec3(0.86, 0.88, 0.80), motif * 0.35);

    // Damp, mould and nicotine stains.
    float st = fbm(vec2(u * 0.60, v * 0.42) + 3.1);
    float stain = smoothstep(0.52, 0.80, st);
    base = mix(base, vec3(0.34, 0.30, 0.20), stain * 0.55);

    float st2 = fbm(vec2(u * 0.18, v * 0.11) + 9.7);
    base *= 0.80 + 0.35 * st2;

    // Water running down from the ceiling.
    float streak = fbm(vec2(u * 2.8, v * 0.08));
    base = mix(base, base * vec3(0.62, 0.60, 0.48), smoothstep(0.58, 0.9, streak) * 0.5);

    // Grime and baseboard near the floor.
    float low = smoothstep(0.85, 0.0, v);
    base = mix(base, vec3(0.20, 0.17, 0.11), low * 0.55);
    float board = smoothstep(0.135, 0.115, v);
    base = mix(base, vec3(0.15, 0.12, 0.08), board);

    // Scuffs: thin horizontal scratches.
    float scuff = smoothstep(0.86, 1.0, vnoise(vec2(u * 9.0, v * 1.2)));
    base *= 1.0 - 0.25 * scuff * step(v, 0.9);

    // Bump-ish shading from the paper texture.
    float grain = vnoise(vec2(u * 28.0, v * 28.0)) - 0.5;
    base += grain * 0.035;
    return max(base, vec3(0.0));
}

vec3 carpet(vec2 uv) {
    float u = uv.x, v = uv.y;
    vec3 base = vec3(0.33, 0.29, 0.19);

    // Carpet tiles with slightly different wear.
    vec2 tile = floor(vec2(u, v) / 1.2);
    base *= 0.86 + 0.22 * hash12(tile);

    // Short fibre noise.
    float fibre = vnoise(vec2(u * 42.0, v * 42.0)) * 0.6 + vnoise(vec2(u * 110.0, v * 110.0)) * 0.4;
    base *= 0.80 + 0.40 * fibre;

    // Damp patches and old stains.
    float st = fbm(vec2(u * 0.33, v * 0.33) + 4.2);
    float wet = smoothstep(0.48, 0.72, st);
    base = mix(base, vec3(0.16, 0.15, 0.11), wet * 0.65);

    float st2 = fbm(vec2(u * 1.4, v * 1.4) + 21.0);
    base = mix(base, vec3(0.14, 0.10, 0.07), smoothstep(0.62, 0.85, st2) * 0.45);

    // Tile seams.
    vec2 f = abs(fract(vec2(u, v) / 1.2) - 0.5);
    float seam = smoothstep(0.48, 0.5, max(f.x, f.y));
    base *= 1.0 - 0.25 * seam;

    return max(base, vec3(0.0));
}

vec3 ceilingTile(vec2 uv) {
    float u = uv.x, v = uv.y;
    vec3 base = vec3(0.60, 0.58, 0.49);

    vec2 q = vec2(u, v) / 0.6;
    vec2 id = floor(q);
    vec2 f = fract(q);
    base *= 0.90 + 0.16 * hash12(id);

    // Acoustic tile pinholes.
    float holes = step(0.86, vnoise(vec2(u * 65.0, v * 65.0)));
    base *= 1.0 - holes * 0.22;

    // Suspended ceiling grid.
    vec2 g = abs(f - 0.5);
    float grid = smoothstep(0.465, 0.5, max(g.x, g.y));
    base = mix(base, vec3(0.22, 0.22, 0.20), grid);

    // Water damage.
    float st = fbm(vec2(u * 0.30, v * 0.30) + 17.0);
    float stain = smoothstep(0.53, 0.80, st);
    base = mix(base, vec3(0.32, 0.27, 0.16), stain * 0.60);

    float st2 = fbm(vec2(u * 0.9, v * 0.9) + 5.0);
    base = mix(base, vec3(0.26, 0.21, 0.12), smoothstep(0.66, 0.9, st2) * 0.35);

    return max(base, vec3(0.0));
}

void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCamPos - vWorld);
    float mat = vMat;

    vec3 albedo;
    float specPower = 8.0;
    float specAmount = 0.0;

    if (mat < 0.5) {
        albedo = wallpaper(vUV, N);
        specPower = 12.0;
        specAmount = 0.03;
    } else if (mat < 1.5) {
        albedo = carpet(vUV);
        specPower = 6.0;
        specAmount = 0.02;
    } else if (mat < 2.5) {
        albedo = ceilingTile(vUV);
        specPower = 10.0;
        specAmount = 0.01;
    } else if (mat < 3.5) {
        // Fluorescent diffuser: emissive, with a gentle electrical shimmer.
        float flick = 0.94 + 0.06 * sin(uTime * 43.0 + vUV.x * 9.0);
        float hot = 1.0 - 0.35 * abs(vUV.x - 0.5) - 0.35 * abs(vUV.y - 0.5);
        vec3 e = vec3(1.00, 0.96, 0.82) * (1.85 * flick * hot);
        FragColor = vec4(pow(e / (e + 1.0), vec3(1.0 / 2.2)), 1.0);
        return;
    } else {
        // Red EXIT sign.
        float glow = 0.8 + 0.2 * sin(uTime * 2.0);
        vec3 e = vec3(1.0, 0.10, 0.06) * (2.2 * glow);
        // A lighter bar makes it read as a sign at a distance.
        float bar = smoothstep(0.62, 0.58, abs(vUV.y - 0.5));
        e += vec3(1.0, 0.85, 0.7) * bar * 0.5;
        FragColor = vec4(pow(e / (e + 1.0), vec3(1.0 / 2.2)), 1.0);
        return;
    }

    // Ambient: cold sky bounce from above, warm dirty bounce from the carpet.
    vec3 ambient = albedo * mix(vec3(0.070, 0.073, 0.085), vec3(0.092, 0.082, 0.060),
                                clamp(N.y * 0.5 + 0.5, 0.0, 1.0));

    vec3 color = ambient;
    for (int i = 0; i < MAX_LIGHTS; ++i) {
        if (i >= uNumLights) break;
        vec3 Lv = uLightPos[i] - vWorld;
        float dist = length(Lv);
        if (dist < 0.0001) continue;
        vec3 L = Lv / dist;
        float radius = max(uLightData[i].y, 0.1);
        // Distance attenuation with a soft cut-off at the lamp radius.
        float att = 1.0 / (1.0 + 0.28 * dist + 0.090 * dist * dist);
        att *= smoothstep(radius * 1.25, radius * 0.35, dist);
        float ndl = max(dot(N, L), 0.0);
        // A little wrap keeps the walls from going pure black.
        ndl = max(ndl, 0.10);
        vec3 radiance = uLightColor[i] * uLightData[i].x * att;
        color += albedo * radiance * ndl;

        if (specAmount > 0.0) {
            vec3 H = normalize(L + V);
            float spec = pow(max(dot(N, H), 0.0), specPower) * specAmount;
            color += radiance * spec;
        }
    }

    // Exposure and filmic-ish tone curve.
    color *= 1.32;
    color = color / (color + vec3(0.85));

    // Exponential-squared fog, the classic liminal-space haze.
    float distCam = length(vWorld - uCamPos);
    float fog = 1.0 - exp(-pow(distCam * uFogDensity, 1.55));
    fog = clamp(fog, 0.0, 1.0);
    color = mix(color, uFogColor, fog);

    // Vignette.
    vec2 sc = gl_FragCoord.xy / uResolution;
    float vig = smoothstep(0.95, 0.25, length(sc - 0.5));
    color *= mix(0.62, 1.0, vig);

    // Very light grain, animated; no flashing.
    float grain = hash12(gl_FragCoord.xy + fract(uTime) * 917.0) - 0.5;
    color += grain * 0.012;

    color = pow(max(color, vec3(0.0)), vec3(1.0 / 2.2));
    FragColor = vec4(color, 1.0);
}