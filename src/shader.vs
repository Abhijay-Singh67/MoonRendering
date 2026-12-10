#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;

out vec3 fragPos;
out vec3 normal;
out vec3 localPos;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main(){
    localPos = aPos;
    vec4 worldPos = model * vec4(aPos,1.0f);
    fragPos = worldPos.xyz;
    normal = aNormal;
    gl_Position = projection * view * vec4(aPos, 1.0);
}
