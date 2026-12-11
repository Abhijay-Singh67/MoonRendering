#version 330 core

in vec2 uv;
out vec4 FragColor;

uniform sampler2D sceneTex;   // linear HDR scene colour
uniform sampler2D depthTex;   // scene depth
uniform mat4 invProjection;
uniform mat4 invView;
uniform vec3 cameraPos;
uniform vec3 sunDir;

uniform float exposure;
uniform float saturation;
uniform float contrast;
uniform float vignetteStrength;
uniform float fogDensity;

vec3 toLinear(vec3 c) { return pow(c, vec3(2.2)); }

// Sky gradient measured against the planet's "up" at the camera, with a sun glow
vec3 skyColor(vec3 rayDir, vec3 up, bool drawSunDisc) {
    float h = dot(rayDir, up);
    vec3 zenith  = toLinear(vec3(0.18, 0.44, 0.88));
    vec3 horizon = toLinear(vec3(0.72, 0.86, 0.97));
    vec3 sky = mix(horizon, zenith, pow(clamp(h, 0.0, 1.0), 0.45));

    float s = max(dot(rayDir, sunDir), 0.0);
    vec3 glowColor = toLinear(vec3(1.0, 0.85, 0.60));
    sky += glowColor * (pow(s, 8.0) * 0.35 + pow(s, 64.0) * 0.6);
    if (drawSunDisc)
        sky += vec3(1.0, 0.95, 0.85) * smoothstep(0.9993, 0.9997, s) * 8.0;
    return sky * 1.2;
}

// ACES filmic tonemapping (Narkowicz fit): rich colours, soft highlight roll-off
vec3 aces(vec3 x) {
    return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

void main() {
    vec4 scene = texture(sceneTex, uv);
    vec3 color = scene.rgb;
    float depth = texture(depthTex, uv).r;

    // Rebuild the view-space and world-space position of this pixel
    vec4 clip = vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
    vec4 viewP = invProjection * clip;
    viewP /= viewP.w;
    vec3 worldP = (invView * vec4(viewP.xyz, 1.0)).xyz;
    vec3 rayDir = normalize(worldP - cameraPos);
    vec3 up = normalize(cameraPos); // planet centre is at the origin

    if (depth >= 0.99999) {
        // No solid surface here: sky, with any smoke (scene alpha) composited on top
        color = skyColor(rayDir, up, true) * (1.0 - scene.a) + scene.rgb;
    } else {
        // Aerial perspective: distant terrain fades into the sky colour in that direction
        float dist = length(viewP.xyz);
        float fog = 1.0 - exp(-dist * fogDensity);
        color = mix(color, skyColor(rayDir, up, false), fog * 0.85);
    }

    // Tonemap and convert to display gamma
    color *= exposure;
    color = aces(color);
    color = pow(color, vec3(1.0 / 2.2));

    // Grading: saturation, contrast, cool shadows / warm highlights
    float luma = dot(color, vec3(0.2126, 0.7152, 0.0722));
    color = mix(vec3(luma), color, saturation);
    color = (color - 0.5) * contrast + 0.5;
    color += mix(vec3(-0.01, 0.0, 0.03), vec3(0.03, 0.015, -0.02), smoothstep(0.0, 1.0, luma));

    // Vignette
    float d = length(uv - 0.5);
    color *= mix(1.0, smoothstep(0.85, 0.25, d), vignetteStrength);

    // Tiny dither to stop banding in the sky gradient
    float n = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
    color += (n - 0.5) / 255.0;

    FragColor = vec4(clamp(color, 0.0, 1.0), 1.0);
}