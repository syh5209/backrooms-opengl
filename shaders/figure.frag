#version 330 core
in vec2 vUV;
out vec4 FragColor;

uniform float uAlpha;

void main() {
    vec2 p = vUV;
    float a = 0.0;

    // Tapered torso.
    float shoulderY = 0.74;
    float bodyW = mix(0.17, 0.115, clamp(p.y / shoulderY, 0.0, 1.0));
    if (p.y < shoulderY) {
        float dx = abs(p.x - 0.5);
        a = smoothstep(bodyW + 0.012, bodyW - 0.012, dx);
        a *= smoothstep(0.0, 0.03, p.y);
    }

    // Long, slightly bowed arms.
    float armX = 0.5 + 0.155 + 0.012 * sin(p.y * 4.0);
    float arm = smoothstep(0.030, 0.012, abs(p.x - armX));
    arm *= smoothstep(0.10, 0.20, p.y) * smoothstep(0.66, 0.54, p.y);
    a = max(a, arm * 0.9);

    // Head.
    vec2 hp = (p - vec2(0.5, 0.845)) * vec2(1.35, 1.0);
    a = max(a, smoothstep(0.085, 0.070, length(hp)));

    // Neck.
    a = max(a, smoothstep(0.040, 0.022, abs(p.x - 0.5)) *
                 smoothstep(0.74, 0.78, p.y) * smoothstep(0.86, 0.80, p.y));

    // Two very faint pale points where the eyes would be.
    vec3 col = vec3(0.015, 0.014, 0.013);
    float e1 = smoothstep(0.011, 0.004, length(p - vec2(0.475, 0.850)));
    float e2 = smoothstep(0.011, 0.004, length(p - vec2(0.525, 0.850)));
    col = mix(col, vec3(0.55, 0.52, 0.42), max(e1, e2) * 0.55);

    float alpha = a * uAlpha;
    if (alpha < 0.01) discard;
    FragColor = vec4(col, alpha);
}