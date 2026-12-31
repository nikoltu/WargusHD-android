#version 330 core
// ============================================================================
// Warcraft II 2.5D Dynamic Ground Cast Shadow Pass (GLSL 330)
// ============================================================================
// Render this pass ON THE TERRAIN BEFORE drawing the building sprite.
// Projects the building silhouette + height map along the sun/moon vector so
// tall towers cast longer shadows than low walls, rotating smoothly all day.
// ============================================================================

in vec2 v_uv; // Expanded quad UV covering terrain around building footprint

out vec4 FragColor;

uniform sampler2D u_albedoMap;        // Uses Alpha channel for silhouette
uniform sampler2D u_heightAoRoughMap; // Uses R channel for building height

uniform vec3  u_sunDir;               // Normalized direction TOWARD sun/moon
uniform vec3  u_shadowColor;          // Deep cool blue/indigo tint depending on time of day
uniform float u_shadowOpacity;        // e.g. 0.55 at noon, 0.72 at evening, 0.45 at night
uniform float u_shadowLengthScale;    // Global scale factor (e.g. 0.18)

void main() {
    // Shadow direction on ground is opposite to sun XY direction
    vec2 shadowDir = -normalize(u_sunDir.xy + vec2(1e-5));
    // Lower sun altitude (smaller z) => longer shadow
    float sunStretch = clamp(1.0 / max(u_sunDir.z, 0.25), 0.7, 3.2) * u_shadowLengthScale;

    const int STEPS = 10;
    float shadowMask = 0.0;

    // Extrude silhouette along shadowDir weighted by sampled height
    for (int i = 1; i <= STEPS; ++i) {
        float t = float(i) / float(STEPS);
        vec2 sampleUV = v_uv - shadowDir * (t * sunStretch);

        if (sampleUV.x < 0.0 || sampleUV.x > 1.0 || sampleUV.y < 0.0 || sampleUV.y > 1.0) {
            continue;
        }

        float alpha = texture(u_albedoMap, sampleUV).a;
        float h = texture(u_heightAoRoughMap, sampleUV).r;

        // Only raised 3D structures (h >= 0.06) cast shadows; flat ground decals (h == 0) never do.
        if (alpha > 0.1 && h >= max(0.06, t * 0.85)) {
            float penumbraFade = 1.0 - t * 0.45; // Softer farther from base
            shadowMask = max(shadowMask, alpha * penumbraFade);
        }
    }

    // Output premultiplied/standard alpha shadow to blend over terrain (GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA)
    FragColor = vec4(u_shadowColor, shadowMask * u_shadowOpacity);
}
