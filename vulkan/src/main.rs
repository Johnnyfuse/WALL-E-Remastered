//! Off-screen Vulkan benchmark. No game data or window is required.
mod cull;
mod gpu;
mod scene;
use std::error::Error;
use std::{env, fmt::Write, fs, path::PathBuf};
type Result<T> = std::result::Result<T, Box<dyn Error>>;

fn p99(v: &[f64]) -> f64 {
    let mut sorted = v.to_vec();
    sorted.sort_by(f64::total_cmp);
    sorted[(sorted.len() * 99).div_ceil(100) - 1]
}
fn average(v: &[f64]) -> f64 {
    v.iter().sum::<f64>() / v.len() as f64
}
fn escape(s: &str) -> String {
    s.replace('&', "&amp;")
        .replace('<', "&lt;")
        .replace('>', "&gt;")
}
fn run() -> Result<()> {
    let mut height = 1440_u32;
    let mut n = 240_u32;
    let mut output = None;
    let mut reference = false;
    let mut args = env::args_os().skip(1);
    while let Some(arg) = args.next() {
        let mut value = || args.next().ok_or("missing value for command-line option");
        match arg.to_str() {
            Some("--reference") => reference = true,
            Some("--height") => height = value()?.to_string_lossy().parse()?,
            Some("--frames") => n = value()?.to_string_lossy().parse()?,
            Some("--out") => output = Some(PathBuf::from(value()?)),
            _ => {
                let usage = "Usage: VulkanLab [--reference] --height 720|1080|1440|2160 \
                             --frames 60..1200 --out NEW_DIRECTORY";
                return Err(usage.into());
            }
        }
    }
    if ![720, 1080, 1440, 2160].contains(&height) || !(60..=1200).contains(&n) {
        return Err("Unsupported resolution or frame count".into());
    }
    let width = height * 16 / 9;
    let root = output.unwrap_or_else(|| PathBuf::from(format!("Vulkan-{}", std::process::id())));
    fs::create_dir(&root)?;
    let engine = pollster::block_on(gpu::Engine::new(width, height))?;
    println!("{} | Vulkan | {width}x{height}", engine.adapter);
    let mut html = include_str!("report.html")
        .replace("@GPU@", &escape(&engine.adapter))
        .replace("@SIZE@", &format!("{width} × {height}"))
        .replace(
            "@MODE@",
            if reference {
                "Все объекты"
            } else {
                "Отсечение групп"
            },
        )
        .replace("@COUNT@", &n.to_string());
    let mut csv = String::from("scene,frame,wall_ms,gpu_ms\n");
    for (index, scene) in scene::SCENES.iter().enumerate() {
        let tag = scene.slug;
        let file = format!("{tag}.png");
        let sample = engine.measure(scene, n, &root.join(&file), reference)?;
        let avg = average(&sample.ms);
        let tail = p99(&sample.ms);
        let stalls = sample.ms.iter().filter(|t| **t > 1000. / 30.).count();
        let gpu = if sample.gpu_ms.is_empty() {
            "—".to_owned()
        } else {
            format!("{:.2}", average(&sample.gpu_ms))
        };
        let mut path = String::new();
        for (i, dt) in sample.ms.iter().enumerate() {
            let stamp = sample
                .gpu_ms
                .get(i)
                .map(|v| format!("{v:.5}"))
                .unwrap_or_default();
            writeln!(csv, "{tag},{i},{dt:.5},{stamp}")?;
            write!(
                path,
                "{:.2},{:.2} ",
                i as f64 * 600. / (n - 1) as f64,
                100. - (dt * 3.).min(100.)
            )?;
        }
        println!("{tag} | instances={} | mean={avg:.2}ms | gpu={gpu}ms | p99={tail:.2}ms | >33ms={stalls}",sample.instances);
        writeln!(
            html,
            r#"<article><a href="{file}"><img src="{file}" alt="{}"></a>
            <section><small>0{}　 /　 {} объектов · {} источников · {} частиц</small><h2>{}</h2>
            <div class="metrics"><span>Среднее<b>{avg:.2} мс</b></span><span>GPU<b>{gpu} мс</b></span>
            <span>P99<b>{tail:.2} мс</b></span><span>Дольше 33,3 мс<b>{stalls}</b></span></div>
            <svg viewBox="0 0 600 102" role="img" aria-label="Время кадра"><path d="M0 50H600" stroke="orange" stroke-dasharray="5 6"/><polyline points="{path}" stroke="turquoise" stroke-width="1.8" fill="none"/></svg></section></article>"#,
            scene.title,
            index + 1,
            sample.instances,
            scene.lights,
            scene.particles,
            scene.title
        )?;
    }
    html.push_str("</main></body></html>");
    fs::write(root.join("frames.csv"), csv)?;
    fs::write(root.join("index.html"), html)?;
    println!("Report: {}", root.display());
    Ok(())
}
fn main() {
    if let Err(e) = run() {
        eprintln!("{e}");
        std::process::exit(1)
    }
}
#[test]
fn percentile() {
    assert_eq!(p99(&(1..=100).map(f64::from).collect::<Vec<_>>()), 99.);
}
#[test]
fn html_escape() {
    assert_eq!(escape("<a & b>"), "&lt;a &amp; b&gt;");
}
