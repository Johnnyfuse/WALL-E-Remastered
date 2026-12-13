use crate::scene::{cube, Scene};
use std::path::Path;
use std::time::Instant;
use wgpu::{self as w, util::DeviceExt};

type Result<T> = std::result::Result<T, Box<dyn std::error::Error>>;
const DEPTH: w::TextureFormat = w::TextureFormat::Depth32Float;
const COLOR: w::TextureFormat = w::TextureFormat::Rgba8UnormSrgb;
pub struct Engine {
    pub adapter: String,
    pub size: w::Extent3d,
    device: w::Device,
    queue: w::Queue,
    uniform: w::Buffer,
    mesh: w::Buffer,
    globals: w::BindGroup,
    lighting: w::BindGroup,
    shadow: w::TextureView,
    color: w::Texture,
    output: w::TextureView,
    depth: w::TextureView,
    caster: w::RenderPipeline,
    solid: w::RenderPipeline,
    dust: w::RenderPipeline,
    queries: Option<w::QuerySet>,
}
pub struct Sample {
    pub ms: Vec<f64>,
    pub gpu_ms: Vec<f64>,
    pub instances: u32,
}

fn binding(
    binding: u32,
    ty: w::BindingType,
    visibility: w::ShaderStages,
) -> w::BindGroupLayoutEntry {
    w::BindGroupLayoutEntry {
        binding,
        visibility,
        ty,
        count: None,
    }
}
impl Engine {
    pub async fn new(width: u32, height: u32) -> Result<Self> {
        let instance = w::Instance::new(&w::InstanceDescriptor {
            backends: w::Backends::VULKAN,
            ..Default::default()
        });
        let a = instance
            .request_adapter(&w::RequestAdapterOptions {
                power_preference: w::PowerPreference::HighPerformance,
                ..Default::default()
            })
            .await
            .ok_or("No Vulkan adapter")?;
        let info = a.get_info();
        if info.backend != w::Backend::Vulkan || info.device_type == w::DeviceType::Cpu {
            return Err("No hardware Vulkan adapter".into());
        }
        let required_features = a.features() & w::Features::TIMESTAMP_QUERY;
        let (device, queue) = a
            .request_device(
                &w::DeviceDescriptor {
                    required_features,
                    ..Default::default()
                },
                None,
            )
            .await?;
        let queries = required_features
            .contains(w::Features::TIMESTAMP_QUERY)
            .then(|| {
                device.create_query_set(&w::QuerySetDescriptor {
                    label: None,
                    ty: w::QueryType::Timestamp,
                    count: 2,
                })
            });
        let size = w::Extent3d {
            width,
            height,
            depth_or_array_layers: 1,
        };
        let tex = |size, format, usage| {
            device.create_texture(&w::TextureDescriptor {
                label: None,
                size,
                mip_level_count: 1,
                sample_count: 1,
                dimension: w::TextureDimension::D2,
                format,
                usage,
                view_formats: &[],
            })
        };
        let render = w::TextureUsages::RENDER_ATTACHMENT;
        let color = tex(size, COLOR, render | w::TextureUsages::COPY_SRC);
        let output = color.create_view(&Default::default());
        let depth = tex(size, DEPTH, render).create_view(&Default::default());
        let shadow = tex(
            w::Extent3d {
                width: 2048,
                height: 2048,
                depth_or_array_layers: 1,
            },
            DEPTH,
            render | w::TextureUsages::TEXTURE_BINDING,
        )
        .create_view(&Default::default());
        let sampler = device.create_sampler(&w::SamplerDescriptor {
            compare: Some(w::CompareFunction::LessEqual),
            mag_filter: w::FilterMode::Linear,
            min_filter: w::FilterMode::Linear,
            ..Default::default()
        });
        let uniform = device.create_buffer(&w::BufferDescriptor {
            label: None,
            size: 424 * 4,
            usage: w::BufferUsages::UNIFORM | w::BufferUsages::COPY_DST,
            mapped_at_creation: false,
        });
        let mesh = device.create_buffer_init(&w::util::BufferInitDescriptor {
            label: None,
            contents: bytemuck::cast_slice(&cube()),
            usage: w::BufferUsages::VERTEX,
        });
        let base = device.create_bind_group_layout(&w::BindGroupLayoutDescriptor {
            label: None,
            entries: &[binding(
                0,
                w::BindingType::Buffer {
                    ty: w::BufferBindingType::Uniform,
                    has_dynamic_offset: false,
                    min_binding_size: None,
                },
                w::ShaderStages::VERTEX_FRAGMENT,
            )],
        });
        let shade = device.create_bind_group_layout(&w::BindGroupLayoutDescriptor {
            label: None,
            entries: &[
                binding(
                    0,
                    w::BindingType::Texture {
                        sample_type: w::TextureSampleType::Depth,
                        view_dimension: w::TextureViewDimension::D2,
                        multisampled: false,
                    },
                    w::ShaderStages::FRAGMENT,
                ),
                binding(
                    1,
                    w::BindingType::Sampler(w::SamplerBindingType::Comparison),
                    w::ShaderStages::FRAGMENT,
                ),
            ],
        });
        let globals = device.create_bind_group(&w::BindGroupDescriptor {
            label: None,
            layout: &base,
            entries: &[w::BindGroupEntry {
                binding: 0,
                resource: uniform.as_entire_binding(),
            }],
        });
        let lighting = device.create_bind_group(&w::BindGroupDescriptor {
            label: None,
            layout: &shade,
            entries: &[
                w::BindGroupEntry {
                    binding: 0,
                    resource: w::BindingResource::TextureView(&shadow),
                },
                w::BindGroupEntry {
                    binding: 1,
                    resource: w::BindingResource::Sampler(&sampler),
                },
            ],
        });
        let shader = device.create_shader_module(w::ShaderModuleDescriptor {
            label: Some("Yard"),
            source: w::ShaderSource::Wgsl(include_str!("yard.wgsl").into()),
        });
        let buffers = [
            w::VertexBufferLayout {
                array_stride: 24,
                step_mode: w::VertexStepMode::Vertex,
                attributes: &w::vertex_attr_array![0=>Float32x3,1=>Float32x3],
            },
            w::VertexBufferLayout {
                array_stride: 40,
                step_mode: w::VertexStepMode::Instance,
                attributes: &w::vertex_attr_array![2=>Float32x3,3=>Float32x3,4=>Float32x4],
            },
        ];
        let pipeline = |vs: &str, fs: Option<&str>, sparks: bool| {
            let layouts = [&base, &shade];
            let layout = device.create_pipeline_layout(&w::PipelineLayoutDescriptor {
                label: None,
                bind_group_layouts: if vs == "mesh" {
                    &layouts
                } else {
                    &layouts[..1]
                },
                push_constant_ranges: &[],
            });
            let blend = w::BlendComponent {
                src_factor: w::BlendFactor::One,
                dst_factor: w::BlendFactor::One,
                operation: w::BlendOperation::Add,
            };
            let targets = [Some(w::ColorTargetState {
                format: COLOR,
                blend: sparks.then_some(w::BlendState {
                    color: blend,
                    alpha: blend,
                }),
                write_mask: w::ColorWrites::ALL,
            })];
            device.create_render_pipeline(&w::RenderPipelineDescriptor {
                label: Some(vs),
                layout: Some(&layout),
                vertex: w::VertexState {
                    module: &shader,
                    entry_point: Some(vs),
                    buffers: if sparks { &[] } else { &buffers },
                    compilation_options: Default::default(),
                },
                fragment: fs.map(|name| w::FragmentState {
                    module: &shader,
                    entry_point: Some(name),
                    targets: &targets,
                    compilation_options: Default::default(),
                }),
                primitive: w::PrimitiveState {
                    cull_mode: (!sparks).then_some(w::Face::Back),
                    ..Default::default()
                },
                depth_stencil: Some(w::DepthStencilState {
                    format: DEPTH,
                    depth_write_enabled: !sparks,
                    depth_compare: w::CompareFunction::Less,
                    stencil: Default::default(),
                    bias: Default::default(),
                }),
                multisample: Default::default(),
                multiview: None,
                cache: None,
            })
        };
        let caster = pipeline("caster", None, false);
        let solid = pipeline("mesh", Some("shade"), false);
        let dust = pipeline("dust", Some("spark"), true);
        Ok(Self {
            adapter: info.name,
            device,
            queue,
            size,
            color,
            output,
            depth,
            shadow,
            mesh,
            globals,
            lighting,
            uniform,
            caster,
            solid,
            dust,
            queries,
        })
    }
    fn buffer(&self, size: u64, usage: w::BufferUsages) -> w::Buffer {
        self.device.create_buffer(&w::BufferDescriptor {
            label: None,
            size,
            usage,
            mapped_at_creation: false,
        })
    }
    fn read(&self, buffer: &w::Buffer) -> Result<Vec<u8>> {
        let (tx, rx) = std::sync::mpsc::channel();
        buffer.slice(..).map_async(w::MapMode::Read, move |r| {
            let _ = tx.send(r);
        });
        self.device.poll(w::Maintain::Wait);
        rx.recv()??;
        let bytes = buffer.slice(..).get_mapped_range().to_vec();
        buffer.unmap();
        Ok(bytes)
    }
    pub fn measure(&self, scene: &Scene, n: u32, path: &Path, reference: bool) -> Result<Sample> {
        let boxes = scene.boxes();
        let instances = boxes.len() as u32;
        let groups = crate::cull::clusters(&boxes);
        let geometry = self
            .device
            .create_buffer_init(&w::util::BufferInitDescriptor {
                label: None,
                contents: bytemuck::cast_slice(&boxes),
                usage: w::BufferUsages::VERTEX,
            });
        let timing = self.queries.as_ref().map(|_| {
            self.buffer(
                n as u64 * 256,
                w::BufferUsages::QUERY_RESOLVE | w::BufferUsages::COPY_SRC,
            )
        });
        let mut ms = vec![];
        const WARM: u32 = 24;
        for frame in 0..n + WARM {
            let start = Instant::now();
            let data = scene.globals(frame, self.size.width as f32 / self.size.height as f32);
            self.queue
                .write_buffer(&self.uniform, 0, bytemuck::cast_slice(&data));
            let mut e = self.device.create_command_encoder(&Default::default());
            for first in [true, false] {
                let night = scene.night;
                let sky = if night {
                    w::Color {
                        r: 0.025,
                        g: 0.065,
                        b: 0.135,
                        a: 1.,
                    }
                } else {
                    w::Color {
                        r: 0.75,
                        g: 0.52,
                        b: 0.32,
                        a: 1.,
                    }
                };
                let targets = [Some(w::RenderPassColorAttachment {
                    view: &self.output,
                    resolve_target: None,
                    ops: w::Operations {
                        load: w::LoadOp::Clear(sky),
                        store: w::StoreOp::Store,
                    },
                })];
                let mut pass = e.begin_render_pass(&w::RenderPassDescriptor {
                    label: None,
                    color_attachments: if first { &[] } else { &targets },
                    depth_stencil_attachment: Some(w::RenderPassDepthStencilAttachment {
                        view: if first { &self.shadow } else { &self.depth },
                        depth_ops: Some(w::Operations {
                            load: w::LoadOp::Clear(1.),
                            store: if first {
                                w::StoreOp::Store
                            } else {
                                w::StoreOp::Discard
                            },
                        }),
                        stencil_ops: None,
                    }),
                    timestamp_writes: self.queries.as_ref().map(|q| w::RenderPassTimestampWrites {
                        query_set: q,
                        beginning_of_pass_write_index: first.then_some(0),
                        end_of_pass_write_index: (!first).then_some(1),
                    }),
                    occlusion_query_set: None,
                });
                pass.set_pipeline(if first { &self.caster } else { &self.solid });
                pass.set_bind_group(0, &self.globals, &[]);
                if !first {
                    pass.set_bind_group(1, &self.lighting, &[]);
                }
                pass.set_vertex_buffer(0, self.mesh.slice(..));
                pass.set_vertex_buffer(1, geometry.slice(..));
                if reference {
                    pass.draw(0..36, 0..instances);
                } else {
                    // Light and eye have different frusta. Keep off-camera casters.
                    let vp = if first { &data[16..32] } else { &data[..16] };
                    for span in crate::cull::ranges(&groups, vp) {
                        pass.draw(0..36, span);
                    }
                }
                if !first && scene.particles > 0 {
                    pass.set_pipeline(&self.dust);
                    pass.set_bind_group(0, &self.globals, &[]);
                    pass.draw(0..6, 0..scene.particles);
                }
            }
            if frame >= WARM {
                if let (Some(q), Some(b)) = (&self.queries, &timing) {
                    e.resolve_query_set(q, 0..2, b, (frame - WARM) as u64 * 256);
                }
            }
            let index = self.queue.submit([e.finish()]);
            self.device.poll(w::Maintain::WaitForSubmissionIndex(index));
            if frame >= WARM {
                ms.push(start.elapsed().as_secs_f64() * 1000.);
            }
        }
        let mut gpu_ms = Vec::new();
        let mut e = self.device.create_command_encoder(&Default::default());
        let read = w::BufferUsages::MAP_READ | w::BufferUsages::COPY_DST;
        let query_copy = timing.as_ref().map(|t| {
            let b = self.buffer(t.size(), read);
            e.copy_buffer_to_buffer(t, 0, &b, 0, b.size());
            b
        });
        let pitch = (self.size.width * 4).div_ceil(256) * 256;
        let pixels = self.buffer((pitch * self.size.height) as u64, read);
        e.copy_texture_to_buffer(
            self.color.as_image_copy(),
            w::TexelCopyBufferInfo {
                buffer: &pixels,
                layout: w::TexelCopyBufferLayout {
                    offset: 0,
                    bytes_per_row: Some(pitch),
                    rows_per_image: None,
                },
            },
            self.size,
        );
        self.queue.submit([e.finish()]);
        if let Some(t) = query_copy {
            for row in self.read(&t)?.chunks_exact(256) {
                let a = u64::from_le_bytes(row[..8].try_into()?);
                let b = u64::from_le_bytes(row[8..16].try_into()?);
                gpu_ms.push(
                    b.saturating_sub(a) as f64 * self.queue.get_timestamp_period() as f64 / 1e6,
                );
            }
        }
        let bytes = self.read(&pixels)?;
        let rgba: Vec<u8> = bytes
            .chunks_exact(pitch as usize)
            .flat_map(|r| r[..self.size.width as usize * 4].iter().copied())
            .collect();
        if rgba.chunks_exact(4).all(|p| p == &rgba[..4]) {
            return Err("Empty render target".into());
        }
        let mut enc = png::Encoder::new(
            std::io::BufWriter::new(std::fs::File::create(path)?),
            self.size.width,
            self.size.height,
        );
        enc.set_color(png::ColorType::Rgba);
        enc.set_depth(png::BitDepth::Eight);
        let mut writer = enc.write_header()?;
        writer.write_image_data(&rgba)?;
        writer.finish()?;
        Ok(Sample {
            instances,
            ms,
            gpu_ms,
        })
    }
}
