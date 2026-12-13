use glam::{Mat4, Vec3};

pub struct Scene {
    pub slug: &'static str,
    pub title: &'static str,
    pub grid: i32,
    pub lights: u32,
    pub particles: u32,
    pub night: bool,
}
pub const SCENES: [Scene; 4] = [
    Scene {
        slug: "freight",
        title: "Грузовой терминал",
        grid: 96,
        lights: 4,
        particles: 0,
        night: false,
    },
    Scene {
        slug: "power",
        title: "Ночная смена",
        grid: 40,
        lights: 96,
        particles: 0,
        night: true,
    },
    Scene {
        slug: "foundry",
        title: "Литейный цех",
        grid: 40,
        lights: 16,
        particles: 65536,
        night: true,
    },
    Scene {
        slug: "combined",
        title: "Пиковая нагрузка",
        grid: 192,
        lights: 96,
        particles: 131072,
        night: true,
    },
];

pub fn cube() -> Vec<[f32; 6]> {
    let mut v = Vec::new();
    for face in 0..6 {
        let axis = face / 2;
        let sign = if face % 2 == 0 { 1. } else { -1. };
        let mut n = [0.; 3];
        n[axis] = sign;
        for (a, b) in [
            (-1., -1.),
            (1., -1.),
            (1., 1.),
            (-1., -1.),
            (1., 1.),
            (-1., 1.),
        ] {
            let mut pos = n;
            pos[(axis + 1) % 3] = a * sign;
            pos[(axis + 2) % 3] = b;
            v.push([pos[0], pos[1], pos[2], n[0], n[1], n[2]]);
        }
    }
    v
}
impl Scene {
    pub fn boxes(&self) -> Vec<[f32; 10]> {
        let mut out = vec![[0., -0.2, 0., 200., 0.2, 200., 0.19, 0.23, 0.28, -1.]];
        let mut seed = 18731u32;
        let mut rand = || {
            seed = seed.wrapping_mul(1664525).wrapping_add(1013904223);
            (seed >> 8) as f32 / 16777216.
        };
        for i in -self.grid / 2..self.grid / 2 {
            for j in -self.grid / 2..self.grid / 2 {
                let x = (i as f32 + 0.5) * 2.9;
                let z = (j as f32 + 0.5) * 2.9;
                if x.abs() < 3. || j % 8 == 0 {
                    continue;
                }
                let layers = 1 + (rand() * if self.grid > 50 { 8. } else { 4. }) as i32;
                for k in 0..layers {
                    let h = k as f32 * 1.32;
                    let color = match (rand() * 5.) as u32 {
                        0 => [0.78, 0.24, 0.045],
                        1 => [0.08, 0.28, 0.34],
                        2 => [0.71, 0.56, 0.28],
                        _ => [0.26, 0.32, 0.36],
                    };
                    let dx = x + 0.24 * (rand() - 0.5);
                    out.push([
                        dx,
                        h + 0.65,
                        z,
                        1.24,
                        0.61,
                        1.18,
                        color[0],
                        color[1],
                        color[2],
                        0.,
                    ]);
                    for side in [-0.94, 0.94] {
                        out.push([
                            dx + side,
                            h + 0.65,
                            z,
                            0.06,
                            0.66,
                            1.22,
                            0.066,
                            0.076,
                            0.09,
                            0.,
                        ]);
                    }
                    if k + 1 == layers && rand() > 0.4 {
                        out.push([dx, h + 1.35, z, 0.71, 0.06, 0.07, 1., 0.36, 0.04, 3.]);
                    }
                }
            }
        }
        for side in [-1., 1.] {
            for i in -10..=2 {
                let z = i as f32 * 5.;
                out.push([side * 3., 1.65, z, 0.045, 1.65, 0.045, 0.08, 0.09, 0.12, 0.]);
                out.push([side * 2.65, 3.3, z, 0.4, 0.06, 0.07, 0.19, 0.77, 1., 5.]);
            }
        }
        out
    }
    pub fn globals(&self, frame: u32, aspect: f32) -> [f32; 424] {
        let t = frame as f32 / 60.;
        let high = self.grid > 50 && !self.night;
        let eye = Vec3::new(
            if high { 10. } else { 0.8 } * t.sin(),
            if high { 22. } else { 3.6 },
            15. - t.sin() * 5.,
        );
        let target = Vec3::new(
            0.,
            if high { 3. } else { 1.5 },
            if high { -20. } else { -10. },
        );
        let camera =
            Mat4::perspective_rh(1.1, aspect, 0.1, 340.) * Mat4::look_at_rh(eye, target, Vec3::Y);
        let sun = Vec3::new(-0.65, 0.8, -0.38).normalize();
        let shadow = Mat4::orthographic_rh(-50., 50., -50., 50., 0.1, 220.)
            * Mat4::look_at_rh(target + sun * 100., target, Vec3::Y);
        let mut data = [0.; 424];
        data[..16].copy_from_slice(&camera.to_cols_array());
        data[16..32].copy_from_slice(&shadow.to_cols_array());
        data[32..36].copy_from_slice(&[eye.x, eye.y, eye.z, t]);
        data[36..40].copy_from_slice(&[
            self.lights as f32,
            if self.night { 1. } else { 0. },
            aspect,
            0.,
        ]);
        for k in 0..self.lights as usize {
            let phase = k as f32 * 2.4 + t;
            let side = if k % 2 == 0 { -1. } else { 1. };
            let z = 10. - (k / 2) as f32 * 52. / (self.lights as f32 / 2.);
            data[40 + k * 4..44 + k * 4].copy_from_slice(&[
                side * (2.4 + 0.8 * phase.cos()),
                2. + phase.sin(),
                z,
                if (k / 4) % 2 == 0 { 1. } else { 0. },
            ]);
        }
        data
    }
}

#[test]
fn deterministic() {
    assert_eq!(cube().len(), 36);
    for scene in SCENES {
        assert_eq!(scene.boxes(), scene.boxes());
        assert!(scene.globals(60, 1.6).iter().all(|v| v.is_finite()));
    }
}
