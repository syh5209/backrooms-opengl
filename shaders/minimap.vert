#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aColor;

uniform vec2  uCenter;
uniform float uWorldHalf;
uniform vec2  uOffset;
uniform vec2  uHalf;

out vec4 vColor;

void main() {
    vec2 p = (aPos - uCenter) / uWorldHalf;
    gl_Position = vec4(uOffset + p * uHalf, 0.0, 1.0);
    vColor = aColor;
}