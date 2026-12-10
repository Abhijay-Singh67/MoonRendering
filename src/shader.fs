#version 330 core

in vec3 normal;
in vec3 fragPos;
in vec3 localPos;
out vec4 FragColor;

uniform sampler2D albedoMap;
uniform vec3 viewPos;
uniform float intensity;

const float PI = 3.14159265359;

vec2 sphereToUV(vec3 p) {
    vec3 n = normalize(p);
    float u = 0.5 + atan(n.z, n.x) / (2.0 * PI);
    float v = 0.5 + asin(clamp(n.y, -1.0, 1.0)) / PI;
    return vec2(u, v);
}

void main() {
    vec2 uv = sphereToUV(localPos);
    vec3 texColor = textureLod(albedoMap, uv, 0.0).rgb;

    vec3 sunDir = normalize(vec3(0.85, 0.35, 0.45));
    vec3 faceNormal = normalize(normal);

    vec3 ambient = 0.04 * texColor;
    float diff = max(dot(faceNormal, sunDir), 0.0);
    vec3 diffuse = diff * texColor * 1.15;

    vec3 color = pow((ambient + diffuse) * intensity, vec3(0.92));
    FragColor = vec4(color, 1.0);
}