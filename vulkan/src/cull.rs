use glam::{Mat4, Vec3, Vec4};
use std::ops::Range;

// Instances are in spatial order. Keep adjacent visible clusters in one draw
// without changing primitive order or copying any instance data each frame.
pub struct Cluster {
    center: Vec3,
    extent: Vec3,
    span: Range<u32>,
}

pub fn clusters(boxes: &[[f32; 10]]) -> Vec<Cluster> {
    const SIZE: usize = 96;
    boxes
        .chunks(SIZE)
        .enumerate()
        .map(|(i, batch)| {
            let mut lo = Vec3::splat(f32::INFINITY);
            let mut hi = -lo;
            for b in batch {
                let c = Vec3::from_slice(b);
                let h = Vec3::from_slice(&b[3..]);
                lo = lo.min(c - h);
                hi = hi.max(c + h);
            }
            Cluster {
                center: (lo + hi) * 0.5,
                extent: (hi - lo) * 0.5 + Vec3::splat(0.002),
                span: (i * SIZE) as u32..(i * SIZE + batch.len()) as u32,
            }
        })
        .collect()
}
fn planes(m: Mat4) -> [Vec4; 6] {
    let (x, y, z, w) = (m.row(0), m.row(1), m.row(2), m.row(3));
    [w + x, w - x, w + y, w - y, z, w - z] // Vulkan clip depth is [0,w].
}
pub fn ranges(groups: &[Cluster], matrix: &[f32]) -> Vec<Range<u32>> {
    let frustum = planes(Mat4::from_cols_slice(matrix));
    let mut runs: Vec<Range<u32>> = Vec::new();
    for g in groups {
        if frustum.iter().any(|p| {
            let n = p.truncate();
            n.dot(g.center) + p.w + n.abs().dot(g.extent) < 0.
        }) {
            continue;
        }
        if let Some(r) = runs.last_mut() {
            if r.end == g.span.start {
                r.end = g.span.end;
                continue;
            }
        }
        runs.push(g.span.clone());
    }
    runs
}
#[test]
fn boundaries() {
    let mut b = vec![[0.; 10]; 300];
    for v in &mut b {
        v[2] = 0.5;
    }
    for v in &mut b[96..192] {
        v[2] = -2.;
    }
    for v in &mut b[192..288] {
        v[0] = 1.25;
        v[3] = 0.3;
    }
    assert_eq!(
        ranges(&clusters(&b), &Mat4::IDENTITY.to_cols_array()),
        vec![0..96, 192..300]
    );
}
