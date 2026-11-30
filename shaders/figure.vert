#version 330 core
layout(location = 0) in vec2 aUV;

uniform vec3  uCenter;
uniform vec3  uRight;
uniform vec3  uUp;
uniform vec2  uSize;
uniform mat4  uView;
uniform mat4  uProj;

out vec2 vUV;

void main() {
    vUV = aUV;
    vec3 p = uCenter + uRight * (aUV.x - 0.5) * uSize.x + uUp * (aUV.y - 0.0) * uSize.y;
    gl_Position = uProj * uView * vec4(p, 1.0);
}