#version 330 core

// Outputs LINEAR HDR colour. Tonemapping, gamma and grading happen in post.fs.

in vec3 normal;
in vec3 fragPos;
in vec3 localPos;
out vec4 FragColor;

uniform sampler2D albedoMap;
uniform vec3 viewPos;
uniform float intensity;

uniform float baseRadius;
uniform float displacementScale;
uniform mat4 model;
uniform vec3 sunDir;

// Cheap 3D value noise, used to break up flat colour areas
float hash(vec3 p) {
    p = fract(p * 0.3183099 + 0.1);
    p *= 17.0;
    return fract(p.x * p.y * p.z * (p.x + p.y + p.z));
}

float valueNoise(vec3 x) {
    vec3 i = floor(x);
    vec3 f = fract(x);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(mix(hash(i + vec3(0,0,0)), hash(i + vec3(1,0,0)), f.x),
                   mix(hash(i + vec3(0,1,0)), hash(i + vec3(1,1,0)), f.x), f.y),
               mix(mix(hash(i + vec3(0,0,1)), hash(i + vec3(1,0,1)), f.x),
                   mix(hash(i + vec3(0,1,1)), hash(i + vec3(1,1,1)), f.x), f.y), f.z);
}

// Colours below are picked in normal (sRGB) colour-picker values, then converted
vec3 toLinear(vec3 c) { return pow(c, vec3(2.2)); }

void main() {
    // 0 = sea level, 1 = highest peak
    float height = (length(localPos) - baseRadius) / max(displacementScale, 0.0001);

    vec3 N  = normalize(normal);
    vec3 up = normalize(mat3(model) * localPos);
    vec3 V  = normalize(viewPos - fragPos);
    float slope = 1.0 - clamp(dot(N, up), 0.0, 1.0);

    // Variation so meadows, forests and rock are not single flat colours
    float large = valueNoise(localPos * 0.015);
    float fine  = valueNoise(localPos * 0.12);
    float variation = large * 0.7 + fine * 0.3;

    // --- Palette ---
    vec3 water  = toLinear(vec3(0.04, 0.42, 0.72));
    vec3 sand   = toLinear(vec3(0.95, 0.86, 0.62));
    vec3 lush   = toLinear(vec3(0.32, 0.68, 0.20));
    vec3 dry    = toLinear(vec3(0.66, 0.72, 0.26));
    vec3 forest = toLinear(vec3(0.10, 0.40, 0.15));
    vec3 rockA  = toLinear(vec3(0.58, 0.47, 0.38)); // warm brown
    vec3 rockB  = toLinear(vec3(0.45, 0.43, 0.46)); // cool grey
    vec3 snow   = toLinear(vec3(0.97, 0.98, 1.00));

    vec3 grass = mix(lush, dry, smoothstep(0.45, 0.80, variation));
    vec3 rock  = mix(rockA, rockB, fine);

    vec3 land = mix(sand, grass, smoothstep(0.003, 0.02, height));
    land = mix(land, forest, smoothstep(0.06, 0.20, height) * smoothstep(0.35, 0.60, large)); // forest patches
    land = mix(land, rock, smoothstep(0.25, 0.45, height));
    land = mix(land, rock, smoothstep(0.08, 0.20, slope));          // cliffs are bare rock
    float snowAmt = smoothstep(0.50, 0.65, height + (fine - 0.5) * 0.08)
                  * (1.0 - smoothstep(0.20, 0.35, slope));           // snow slides off cliffs
    land = mix(land, snow, snowAmt);

    float isWater = 1.0 - step(0.0, height);
    vec3 albedo = mix(land, water, isWater);

    // --- Lighting (linear HDR) ---
    vec3 sunColor = vec3(1.0, 0.90, 0.75) * 2.6;                     // warm sun
    float dayside = smoothstep(-0.3, 0.2, dot(up, sunDir));          // sky light fades on the night side
    vec3 skyAmb    = toLinear(vec3(0.45, 0.62, 0.90)) * 0.9 * max(dayside, 0.25); // cool shadows
    vec3 groundAmb = toLinear(vec3(0.40, 0.35, 0.25)) * 0.4 * max(dayside, 0.25);

    float NdotL = max(dot(N, sunDir), 0.0);
    float hemi = 0.5 + 0.5 * dot(N, up);

    vec3 color = albedo * sunColor * NdotL
               + albedo * mix(groundAmb, skyAmb, hemi);

    // Water reflects the sky at grazing angles, plus a sun glint
    if (isWater > 0.5) {
        float fresnel = 0.02 + 0.98 * pow(1.0 - max(dot(N, V), 0.0), 5.0);
        vec3 skyReflection = toLinear(vec3(0.60, 0.78, 0.96)) * 1.2 * max(dayside, 0.25);
        color = mix(color, skyReflection, fresnel);
        vec3 H = normalize(sunDir + V);
        color += sunColor * pow(max(dot(N, H), 0.0), 128.0) * NdotL * 2.0;
    }

    FragColor = vec4(color * intensity, 1.0);
}