// ============================================================================
// Warcraft II 2.5D Photorealistic Sprite Shader (WGSL / WebGPU / wgpu / Bevy)
// ============================================================================

struct PointLight {
    pos_uv_h : vec3<f32>,   // (uv.x, uv.y, height_z)
    radius   : f32,         // UV falloff radius
    color    : vec3<f32>,   // Linear RGB * intensity
    _pad     : f32,
};

struct LightingUniforms {
    sun_dir           : vec3<f32>,
    emissive_strength : f32,
    sun_color         : vec3<f32>,
    time              : f32,
    ambient_color     : vec3<f32>,
    num_point_lights  : u32,
    shadow_tint       : vec3<f32>,
    _pad0             : f32,
    team_color        : vec3<f32>,
    _pad1             : f32,
    point_lights      : array<PointLight, 4>,
};

@group(0) @binding(0) var<uniform> u : LightingUniforms;
@group(1) @binding(0) var samp               : sampler;
@group(1) @binding(1) var albedo_tex         : texture_2d<f32>;
@group(1) @binding(2) var normal_tex         : texture_2d<f32>;
@group(1) @binding(3) var height_ao_rough_tex: texture_2d<f32>;
@group(1) @binding(4) var emissive_tex       : texture_2d<f32>;
@group(1) @binding(5) var team_mask_tex      : texture_2d<f32>;

struct VertexOutput {
    @builtin(position) clip_pos : vec4<f32>,
    @location(0) uv             : vec2<f32>,
};

fn aces_tonemap(x: vec3<f32>) -> vec3<f32> {
    let a = 2.51;
    let b = 0.03;
    let c = 2.43;
    let d = 0.59;
    let e = 0.14;
    return clamp((x * (a * x + b)) / (x * (c * x + d) + e), vec3<f32>(0.0), vec3<f32>(1.0));
}

fn compute_self_shadow(uv: vec2<f32>, start_h: f32, light_dir: vec3<f32>) -> f32 {
    let steps = 12;
    let max_ray_uv = 0.085;
    let inv_z = 1.0 / max(light_dir.z, 0.22);
    let step_uv = normalize(light_dir.xy + vec2<f32>(1e-5)) * (max_ray_uv / f32(steps));
    let step_h = (1.0 / f32(steps)) * (1.0 / inv_z) * 0.45;

    var shadow = 0.0;
    var ray_h = start_h + 0.03;

    for (var i = 1; i <= steps; i = i + 1) {
        let sample_uv = uv + step_uv * f32(i);
        if (sample_uv.x < 0.0 || sample_uv.x > 1.0 || sample_uv.y < 0.0 || sample_uv.y > 1.0) {
            break;
        }
        let sample_a = textureSampleLevel(albedo_tex, samp, sample_uv, 0.0).a;
        let sample_h = textureSampleLevel(height_ao_rough_tex, samp, sample_uv, 0.0).r * sample_a;
        ray_h = ray_h + step_h;

        if (sample_h > ray_h) {
            let depth_diff = clamp((sample_h - ray_h) * 4.5, 0.0, 1.0);
            let dist_fade = 1.0 - f32(i) / f32(steps + 1);
            shadow = max(shadow, depth_diff * dist_fade);
        }
    }
    return 1.0 - shadow * 0.78;
}

@fragment
fn fs_main(in: VertexOutput) -> @location(0) vec4<f32> {
    let albedo_sample = textureSample(albedo_tex, samp, in.uv);
    if (albedo_sample.a < 0.01) {
        discard;
    }

    var albedo = pow(albedo_sample.rgb, vec3<f32>(2.2));

    let team_mask = textureSample(team_mask_tex, samp, in.uv).r;
    if (team_mask > 0.001) {
        let lum = dot(albedo, vec3<f32>(0.299, 0.587, 0.114));
        let team_linear = pow(u.team_color, vec3<f32>(2.2)) * (lum * 1.85);
        albedo = mix(albedo, team_linear, team_mask);
    }

    let normal = normalize(textureSample(normal_tex, samp, in.uv).rgb * 2.0 - 1.0);
    let har = textureSample(height_ao_rough_tex, samp, in.uv).rgb;
    let height    = har.r;
    let ao        = mix(0.35, 1.0, har.g);
    let roughness = clamp(har.b, 0.08, 1.0);

    let L = normalize(u.sun_dir);
    let V = normalize(vec3<f32>(0.0, 0.35, 0.93));

    let ndotl = dot(normal, L);
    let wrapped_diff = clamp((ndotl + 0.15) / 1.15, 0.0, 1.0);
    let self_shadow = compute_self_shadow(in.uv, height, L);

    let H = normalize(L + V);
    let ndoth = max(dot(normal, H), 0.0);
    let spec_pow = mix(64.0, 4.0, roughness * roughness);
    let specular = u.sun_color * pow(ndoth, spec_pow) * ((1.0 - roughness) * 0.35) * self_shadow * max(ndotl, 0.0);

    let ambient = u.ambient_color * ao;
    let direct = u.sun_color * wrapped_diff * self_shadow;
    let shadow_col = mix(u.shadow_tint, vec3<f32>(1.0), self_shadow);

    var color = albedo * (ambient + direct) * shadow_col + specular;

    let flicker = 0.94 + 0.06 * sin(u.time * 9.5) * cos(u.time * 5.3);
    for (var i: u32 = 0u; i < 4u; i = i + 1u) {
        if (i >= u.num_point_lights) { break; }
        let pl = u.point_lights[i];
        let to_light = pl.pos_uv_h - vec3<f32>(in.uv, height * 0.25);
        let dist = length(to_light.xy);
        let atten_lin = clamp(1.0 - dist / max(pl.radius, 0.001), 0.0, 1.0);
        let atten = atten_lin * atten_lin;
        let p_ndotl = clamp((dot(normal, normalize(to_light)) + 0.35) / 1.35, 0.0, 1.0);
        color = color + albedo * pl.color * p_ndotl * atten * u.emissive_strength * flicker;
    }

    let emissive = pow(textureSample(emissive_tex, samp, in.uv).rgb, vec3<f32>(2.2));
    color = color + emissive * u.emissive_strength * flicker * 1.6;

    color = aces_tonemap(color);
    color = pow(color, vec3<f32>(1.0 / 2.2));
    return vec4<f32>(color, albedo_sample.a);
}
