#version 330 core

layout (location = 0) in vec3 aPos;   // already in world space
layout (location = 1) in float aSide; // -1 or +1 across the ribbon
layout (location = 2) in float aLife; // 0 = just emitted, 1 = about to vanish

uniform mat4 view;
uniform mat4 projection;

out float vSide;
out float vLife;

void main() {
    vSide = aSide;
    vLife = aLife;
    gl_Position = projection * view * vec4(aPos, 1.0);
}
