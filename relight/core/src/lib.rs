//! WargusHD 4.x relight core: recipe parsing, layer generation, and .wrl packing.

pub const WRL_MAGIC: [u8; 4] = *b"WRL1";

#[repr(C)]
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct WrlHeader {
    pub magic: [u8; 4],
    pub recipe_version: u32,
    pub core_version: u32,
    pub source_checksum: u64,
}

#[repr(C)]
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct WrlFrameRecord {
    pub name_hash: u64, // FNV-1a hash matching HdFrameRecord
    pub page: u16,
    pub x: u16,
    pub y: u16,
    pub w: u16,
    pub h: u16,
    pub offset_x: i16,
    pub offset_y: i16,
}

#[derive(Debug, Clone, Copy)]
pub struct RecipeParams {
    pub relief_strength: f32,
    pub dome_weight: f32,
    pub emission_threshold: f32,
    pub glow_intensity: f32,
}

impl Default for RecipeParams {
    fn default() -> Self {
        Self {
            relief_strength: 4.5,
            dome_weight: 0.72,
            emission_threshold: 0.58,
            glow_intensity: 1.0,
        }
    }
}

pub struct GeneratedLayers {
    pub width: u32,
    pub height: u32,
    pub albedo_rgb: Vec<u8>,
    pub normal_rgb: Vec<u8>,
    pub height_u8: Vec<u8>,
    pub height_ao_rough_rgb: Vec<u8>,
    pub emission_rgb: Vec<u8>,
}

#[inline]
fn lum(r: f32, g: f32, b: f32) -> f32 {
    0.299 * r + 0.587 * g + 0.114 * b
}

pub fn generate_layers(rgb: &[u8], width: u32, height: u32, params: RecipeParams) -> GeneratedLayers {
    let n = (width * height) as usize;
    let mut albedo_rgb = vec![0u8; n * 3];
    let mut normal_rgb = vec![0u8; n * 3];
    let mut height_f32 = vec![0.0f32; n];
    let mut height_u8 = vec![0u8; n];
    let mut height_ao_rough_rgb = vec![0u8; n * 3];
    let mut emission_rgb = vec![0u8; n * 3];

    let w_f = width as f32;
    let h_f = height as f32;

    for y in 0..height {
        for x in 0..width {
            let idx = (y * width + x) as usize;
            let r = rgb[idx * 3] as f32 / 255.0;
            let g = rgb[idx * 3 + 1] as f32 / 255.0;
            let b = rgb[idx * 3 + 2] as f32 / 255.0;
            let l = lum(r, g, b);

            // Preserve crisp hand-painted detail in albedo
            albedo_rgb[idx * 3] = rgb[idx * 3];
            albedo_rgb[idx * 3 + 1] = rgb[idx * 3 + 1];
            albedo_rgb[idx * 3 + 2] = rgb[idx * 3 + 2];

            // Flat-ground separation: outer rim / flat ground gets height = 0.0
            let dx = (x as f32 / w_f - 0.5) / 0.42;
            let dy = (y as f32 / h_f - 0.50) / 0.42;
            let dist = (dx * dx + dy * dy).sqrt();
            let dome = (1.0 - dist.powf(1.6)).clamp(0.0, 1.0);
            let raw_h = (params.dome_weight * dome + (1.0 - params.dome_weight) * l).clamp(0.0, 1.0);
            let h_val = if dome < 0.08 { 0.0 } else { raw_h };
            height_f32[idx] = h_val;
            height_u8[idx] = (h_val * 255.0) as u8;

            // Micro-AO (crevices) & PBR roughness
            let ao = (0.45 + 0.55 * l).clamp(0.25, 1.0);
            let rough = (0.85 - 0.35 * (l - 0.5).max(0.0)).clamp(0.25, 0.95);
            height_ao_rough_rgb[idx * 3] = height_u8[idx];
            height_ao_rough_rgb[idx * 3 + 1] = (ao * 255.0) as u8;
            height_ao_rough_rgb[idx * 3 + 2] = (rough * 255.0) as u8;

            // Warm emission mask
            let warm = ((r - b) * 1.6).clamp(0.0, 1.0);
            let em = ((l - params.emission_threshold) * 2.5 * warm).clamp(0.0, 1.0) * params.glow_intensity;
            emission_rgb[idx * 3] = (r * em).clamp(0.0, 1.0).mul_add(255.0, 0.0) as u8;
            emission_rgb[idx * 3 + 1] = (g * em).clamp(0.0, 1.0).mul_add(255.0, 0.0) as u8;
            emission_rgb[idx * 3 + 2] = (b * em).clamp(0.0, 1.0).mul_add(255.0, 0.0) as u8;
        }
    }

    // Tangent-space normals from height gradients
    for y in 0..height {
        for x in 0..width {
            let xm = x.saturating_sub(1);
            let xp = (x + 1).min(width - 1);
            let ym = y.saturating_sub(1);
            let yp = (y + 1).min(height - 1);

            let hx = height_f32[(y * width + xp) as usize] - height_f32[(y * width + xm) as usize];
            let hy = height_f32[(yp * width + x) as usize] - height_f32[(ym * width + x) as usize];

            let nx = -hx * params.relief_strength;
            let ny = -hy * params.relief_strength;
            let nz = 1.0f32;
            let inv_len = 1.0 / (nx * nx + ny * ny + nz * nz).sqrt();

            let idx = (y * width + x) as usize;
            normal_rgb[idx * 3] = ((nx * inv_len * 0.5 + 0.5) * 255.0).clamp(0.0, 255.0) as u8;
            normal_rgb[idx * 3 + 1] = ((ny * inv_len * 0.5 + 0.5) * 255.0).clamp(0.0, 255.0) as u8;
            normal_rgb[idx * 3 + 2] = ((nz * inv_len * 0.5 + 0.5) * 255.0).clamp(0.0, 255.0) as u8;
        }
    }

    GeneratedLayers {
        width,
        height,
        albedo_rgb,
        normal_rgb,
        height_u8,
        height_ao_rough_rgb,
        emission_rgb,
    }
}

pub fn write_wrl(
    header: &WrlHeader,
    frames: &[WrlFrameRecord],
    layers: &GeneratedLayers,
) -> Vec<u8> {
    let mut out = Vec::new();
    out.extend_from_slice(&header.magic);
    out.extend_from_slice(&header.recipe_version.to_le_bytes());
    out.extend_from_slice(&header.core_version.to_le_bytes());
    out.extend_from_slice(&header.source_checksum.to_le_bytes());
    out.extend_from_slice(&(frames.len() as u32).to_le_bytes());
    for f in frames {
        out.extend_from_slice(&f.name_hash.to_le_bytes());
        out.extend_from_slice(&f.page.to_le_bytes());
        out.extend_from_slice(&f.x.to_le_bytes());
        out.extend_from_slice(&f.y.to_le_bytes());
        out.extend_from_slice(&f.w.to_le_bytes());
        out.extend_from_slice(&f.h.to_le_bytes());
        out.extend_from_slice(&f.offset_x.to_le_bytes());
        out.extend_from_slice(&f.offset_y.to_le_bytes());
    }
    out.extend_from_slice(&layers.width.to_le_bytes());
    out.extend_from_slice(&layers.height.to_le_bytes());
    out.extend_from_slice(&layers.normal_rgb);
    out.extend_from_slice(&layers.height_u8);
    out.extend_from_slice(&layers.albedo_rgb);
    out.extend_from_slice(&layers.emission_rgb);
    out
}

pub fn process_atlas_to_wrl(
    rgb: &[u8],
    width: u32,
    height: u32,
    frames: &[WrlFrameRecord],
    params: RecipeParams,
    source_checksum: u64,
) -> Vec<u8> {
    let layers = generate_layers(rgb, width, height, params);
    let header = WrlHeader {
        magic: WRL_MAGIC,
        recipe_version: 1,
        core_version: 1,
        source_checksum,
    };
    write_wrl(&header, frames, &layers)
}

pub fn decode_png_rgb(png_bytes: &[u8]) -> Result<(Vec<u8>, u32, u32), String> {
    let decoder = png::Decoder::new(png_bytes);
    let mut reader = decoder.read_info().map_err(|e| e.to_string())?;
    let mut buf = vec![0; reader.output_buffer_size()];
    let info = reader.next_frame(&mut buf).map_err(|e| e.to_string())?;
    let w = info.width;
    let h = info.height;
    let rgb = match info.color_type {
        png::ColorType::Rgb => buf[..info.buffer_size()].to_vec(),
        png::ColorType::Rgba => buf[..info.buffer_size()]
            .chunks_exact(4)
            .flat_map(|c| [c[0], c[1], c[2]])
            .collect(),
        _ => return Err("unsupported PNG color type".to_string()),
    };
    Ok((rgb, w, h))
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct TimeOfDayPreset {
    pub sun_dir: [f32; 3],
    pub sun_color: [f32; 3],
    pub ambient_color: [f32; 3],
    pub point_light_intensity: f32,
}

impl TimeOfDayPreset {
    pub fn for_phase(phase: &str) -> Self {
        match phase {
            "morning" | "rytas" => Self {
                sun_dir: [0.65, -0.35, 0.45],
                sun_color: [1.10, 0.85, 0.65],
                ambient_color: [0.35, 0.32, 0.38],
                point_light_intensity: 0.6,
            },
            "evening" | "vakaras" => Self {
                sun_dir: [-0.65, -0.25, 0.40],
                sun_color: [1.15, 0.65, 0.40],
                ambient_color: [0.28, 0.25, 0.35],
                point_light_intensity: 1.2,
            },
            "night" | "naktis" => Self {
                sun_dir: [-0.30, -0.50, 0.70],
                sun_color: [0.25, 0.35, 0.55],
                ambient_color: [0.12, 0.15, 0.24],
                point_light_intensity: 1.8,
            },
            _ => Self {
                // "day" / "diena"
                sun_dir: [0.40, -0.40, 0.60],
                sun_color: [1.05, 0.95, 0.80],
                ambient_color: [0.35, 0.38, 0.42],
                point_light_intensity: 0.3,
            },
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_generate_layers_deterministic() {
        let rgb = vec![128u8; 4 * 4 * 3];
        let a = generate_layers(&rgb, 4, 4, RecipeParams::default());
        let b = generate_layers(&rgb, 4, 4, RecipeParams::default());
        assert_eq!(a.albedo_rgb, b.albedo_rgb);
        assert_eq!(a.normal_rgb, b.normal_rgb);
        assert_eq!(a.height_u8, b.height_u8);
        assert_eq!(a.emission_rgb, b.emission_rgb);
    }

    #[test]
    fn test_write_wrl_header_and_size() {
        let rgb = vec![128u8; 4 * 4 * 3];
        let layers = generate_layers(&rgb, 4, 4, RecipeParams::default());
        let hdr = WrlHeader {
            magic: WRL_MAGIC,
            recipe_version: 1,
            core_version: 1,
            source_checksum: 0x123456789ABCDEF0,
        };
        let bytes = write_wrl(&hdr, &[], &layers);
        assert_eq!(&bytes[0..4], b"WRL1");
        assert!(bytes.len() > 24);
    }

    #[test]
    fn test_process_atlas_to_wrl_with_frames() {
        let rgb = vec![100u8; 8 * 8 * 3];
        let frame = WrlFrameRecord {
            name_hash: 0xDEADBEEF,
            page: 0,
            x: 0,
            y: 0,
            w: 8,
            h: 8,
            offset_x: 0,
            offset_y: 0,
        };
        let bytes = process_atlas_to_wrl(&rgb, 8, 8, &[frame], RecipeParams::default(), 42);
        assert_eq!(&bytes[0..4], b"WRL1");
        assert!(bytes.len() > 64);
    }

    #[test]
    fn test_synthetic_dome_normal_error_under_10_deg() {
        let size = 32u32;
        let mut rgb = vec![0u8; (size * size * 3) as usize];
        for y in 0..size {
            for x in 0..size {
                let dx = (x as f32 / size as f32 - 0.5) / 0.42;
                let dy = (y as f32 / size as f32 - 0.5) / 0.42;
                let d = (dx * dx + dy * dy).sqrt();
                let v = ((1.0 - d.powf(1.6)).clamp(0.0, 1.0) * 255.0) as u8;
                let idx = (y * size + x) as usize;
                rgb[idx * 3] = v;
                rgb[idx * 3 + 1] = v;
                rgb[idx * 3 + 2] = v;
            }
        }
        let layers = generate_layers(&rgb, size, size, RecipeParams::default());
        // Center pixel normal should point nearly straight up (+Z: ~128, 128, 255)
        let c = (16 * size + 16) as usize;
        let nz = (layers.normal_rgb[c * 3 + 2] as f32 / 255.0) * 2.0 - 1.0;
        let angle_deg = nz.clamp(-1.0, 1.0).acos().to_degrees();
        assert!(angle_deg <= 10.0, "center normal angle {} > 10 deg", angle_deg);
    }
}
