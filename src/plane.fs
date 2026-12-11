#version 330 core

// Same linear HDR lighting as the terrain so the plane sits in the scene naturally

in vec3 vNormal;
in vec2 vUV;
in vec3 vWorldPos;
out vec4 FragColor;

uniform sampler2D albedoMap;
uniform int hasTexture;
uniform vec3 baseColorFactor;   // glTF: already linear
uniform vec3 sunDir;
uniform vec3 viewPos;
uniform vec3 upDir;             // planet "up" at the plane

vec3 toLinear(vec3 c) { return pow(c, vec3(2.2)); }

void main() {
    vec3 albedo = baseColorFactor.rgb;
    if (hasTexture == 1)
        albedo *= toLinear(texture(albedoMap, vUV).rgb); // textures are stored in sRGB

    vec3 N = normalize(vNormal);
    if (!gl_FrontFacing) N = -N; // handles thin, double-sided parts like wings
    vec3 V = normalize(viewPos - vWorldPos);

    vec3 sunColor  = vec3(1.0, 0.90, 0.75) * 2.6;
    vec3 skyAmb    = toLinear(vec3(0.45, 0.62, 0.90)) * 0.9;
    vec3 groundAmb = toLinear(vec3(0.40, 0.35, 0.25)) * 0.4;

    float NdotL = max(dot(N, sunDir), 0.0);
    float hemi = 0.5 + 0.5 * dot(N, upDir);

    vec3 color = albedo * sunColor * NdotL
               + albedo * mix(groundAmb, skyAmb, hemi);

    // Glossy paint highlight
    vec3 H = normalize(sunDir + V);
    color += sunColor * pow(max(dot(N, H), 0.0), 48.0) * 0.25 * NdotL;

    FragColor = vec4(color, 1.0);
}
