// WargusHD 4.x surface pass shader (WGSL -> GLSL ES 3.00 via naga)

struct SurfaceOut {
    @location(0) albedo: vec4<f32>,
    @location(1) normal_height: vec4<f32>,
    @location(2) material: vec4<f32>,
};

@fragment
fn fs_main(@location(0) uv: vec2<f32>, @location(1) flip_x: f32) -> SurfaceOut {
    var out: SurfaceOut;
    // Placeholder pass-through; populated by relight pipeline
    out.albedo = vec4<f32>(0.0, 0.0, 0.0, 1.0);
    out.normal_height = vec4<f32>(0.5, 0.5, 1.0, 0.0);
    out.material = vec4<f32>(0.0, 1.0, 0.0, 0.0);
    return out;
}
