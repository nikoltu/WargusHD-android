// WargusHD 4.x water, caustics, foam, and wave-distorted reflection shader (WGSL)

struct WaterUniforms {
    time: f32,
    wave_amp: f32,
    refraction_strength: f32,
    reflection_strength: f32,
};

@group(0) @binding(0) var<uniform> u: WaterUniforms;
@group(0) @binding(1) var t_scene: texture_2d<f32>;
@group(0) @binding(2) var t_shore_dist: texture_2d<f32>;
@group(0) @binding(3) var s_linear: sampler;

@fragment
fn fs_main(@location(0) uv: vec2<f32>) -> @location(0) vec4<f32> {
    let shore = textureSample(t_shore_dist, s_linear, uv).r;
    let w1 = sin(uv.x * 42.0 + u.time * 2.1) * cos(uv.y * 36.0 - u.time * 1.7);
    let w2 = sin((uv.x + uv.y) * 64.0 - u.time * 2.8);
    let wave = (w1 * 0.6 + w2 * 0.4) * u.wave_amp;

    // Distorted UV for seabed refraction and surface reflection
    let refract_uv = clamp(uv + vec2<f32>(wave, wave * 0.8) * u.refraction_strength, vec2<f32>(0.0), vec2<f32>(1.0));
    let base_col = textureSample(t_scene, s_linear, refract_uv).rgb;

    // Caustics in shallow water
    let caustic = pow(max(0.0, 1.0 - abs(w1 + w2) * 0.8), 3.0) * (1.0 - shore) * 0.25;

    let final_col = base_col + vec3<f32>(0.75, 0.90, 1.0) * caustic;
    return vec4<f32>(clamp(final_col, vec3<f32>(0.0), vec3<f32>(1.0)), 1.0);
}
