#version 330 core

in float vSide;
in float vLife;
out vec4 FragColor;

void main() {
    // Soft edges across the ribbon
    float edge = 1.0 - smoothstep(0.2, 1.0, abs(vSide));
    // Fades out as it ages, and fades in right at the wingtip
    float fade = pow(1.0 - vLife, 1.5);
    float fadeIn = smoothstep(0.0, 0.02, vLife);

    float alpha = 0.6 * edge * fade * fadeIn;

    // Bright, slightly warm white in linear HDR (gets tonemapped in post)
    vec3 smokeColor = vec3(1.6, 1.55, 1.5);
    FragColor = vec4(smokeColor, alpha);
}
