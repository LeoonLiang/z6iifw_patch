#![cfg(feature = "gui")]

use eframe::egui;
use rfd::FileDialog;
use std::{
    path::PathBuf,
    sync::mpsc::{self, Receiver},
    thread,
};
use zrv_converter::{
    convert_file, exposure_index_summary, probe_file, read_header_exposure_index, ColorProfile,
    ConvertOptions, DroppedFrameMode,
};

enum GuiMessage {
    Progress(usize, usize),
    Finished(Result<String, String>),
}

struct App {
    input: Option<PathBuf>,
    output: Option<PathBuf>,
    wav: Option<PathBuf>,
    profile: Option<PathBuf>,
    force: bool,
    dropped_frames: DroppedFrameMode,
    limit: String,
    status: String,
    ei_summary: String,
    progress: f32,
    receiver: Option<Receiver<GuiMessage>>,
}

impl Default for App {
    fn default() -> Self {
        Self {
            input: None,
            output: None,
            wav: None,
            profile: None,
            force: false,
            dropped_frames: DroppedFrameMode::default(),
            limit: String::new(),
            status: "请选择 ZRV 文件".into(),
            ei_summary: "曝光指数: 未记录".into(),
            progress: 0.0,
            receiver: None,
        }
    }
}

impl eframe::App for App {
    fn update(&mut self, ctx: &egui::Context, _frame: &mut eframe::Frame) {
        if let Some(rx) = &self.receiver {
            let mut finished = false;
            while let Ok(message) = rx.try_recv() {
                match message {
                    GuiMessage::Progress(done, total) => {
                        self.progress = if total == 0 {
                            0.0
                        } else {
                            done as f32 / total as f32
                        };
                        self.status = format!("转换中: {done}/{total}");
                    }
                    GuiMessage::Finished(result) => {
                        self.progress = if result.is_ok() { 1.0 } else { 0.0 };
                        self.status = result.unwrap_or_else(|e| format!("失败: {e}"));
                        finished = true;
                    }
                }
            }
            if finished {
                self.receiver = None;
            }
            ctx.request_repaint();
        }
        egui::CentralPanel::default().show(ctx, |ui| {
            ui.heading("ZRV v13 转 DNG");
            ui.separator();
            ui.horizontal(|ui| {
                ui.label("输入");
                if ui.button("选择 ZRV…").clicked() {
                    self.input = FileDialog::new().add_filter("ZRV", &["zrv"]).pick_file();
                    self.ei_summary = match &self.input {
                        Some(path) => match read_header_exposure_index(path) {
                            Ok(value) => exposure_index_summary(value.as_ref()),
                            Err(error) => format!("曝光指数解析失败: {error}"),
                        },
                        None => "曝光指数: 未记录".into(),
                    };
                }
                if let Some(p) = &self.input {
                    ui.label(p.display().to_string());
                }
            });
            ui.horizontal(|ui| {
                ui.label("EI 指数");
                ui.label(&self.ei_summary);
            });
            ui.horizontal(|ui| {
                ui.label("输出");
                if ui.button("选择 DNG 前缀…").clicked() {
                    self.output = FileDialog::new().set_file_name("frame.dng").save_file();
                }
                if let Some(p) = &self.output {
                    ui.label(p.display().to_string());
                }
            });
            ui.horizontal(|ui| {
                ui.label("音频 WAV");
                if ui.button("选择 WAV 输出…").clicked() {
                    self.wav = FileDialog::new()
                        .add_filter("WAV", &["wav"])
                        .set_file_name("audio.wav")
                        .save_file();
                }
                if let Some(path) = &self.wav {
                    ui.label(path.display().to_string());
                } else {
                    ui.label("不导出");
                }
                if self.wav.is_some() && ui.button("清除").clicked() {
                    self.wav = None;
                }
            });
            ui.horizontal(|ui| {
                ui.label("色彩配置");
                if ui.button("选择 JSON…").clicked() {
                    self.profile = FileDialog::new().add_filter("JSON", &["json"]).pick_file();
                }
                ui.label(
                    self.profile
                        .as_ref()
                        .map(|p| p.display().to_string())
                        .unwrap_or_else(|| "内置 LiveView 配置".into()),
                );
            });
            ui.horizontal(|ui| {
                ui.label("丢帧处理");
                ui.selectable_value(
                    &mut self.dropped_frames,
                    DroppedFrameMode::DuplicatePrevious,
                    "复制上一帧（默认）",
                );
                ui.selectable_value(&mut self.dropped_frames, DroppedFrameMode::Skip, "跳过");
            });
            ui.checkbox(&mut self.force, "覆盖已有 DNG");
            ui.horizontal(|ui| {
                ui.label("帧数限制");
                ui.text_edit_singleline(&mut self.limit);
            });
            ui.add(egui::ProgressBar::new(self.progress).show_percentage());
            if ui
                .add_enabled(
                    self.input.is_some() && self.receiver.is_none(),
                    egui::Button::new("仅分析丢帧 / 重复帧"),
                )
                .clicked()
            {
                let input = self.input.clone().unwrap();
                let (tx, rx) = mpsc::channel();
                self.receiver = Some(rx);
                self.status = "分析源文件中…".into();
                self.progress = 0.0;
                thread::spawn(move || {
                    let result = probe_file(&input)
                        .map(|report| report.completion_summary())
                        .map_err(|e| e.to_string());
                    let _ = tx.send(GuiMessage::Finished(result));
                });
            }
            let can_start =
                self.input.is_some() && self.output.is_some() && self.receiver.is_none();
            if ui
                .add_enabled(can_start, egui::Button::new("开始转换"))
                .clicked()
            {
                let input = self.input.clone().unwrap();
                let output = self.output.clone().unwrap();
                let wav = self.wav.clone();
                let profile = self.profile.clone();
                let force = self.force;
                let dropped_frames = self.dropped_frames;
                let limit = self.limit.parse::<usize>().ok().filter(|x| *x > 0);
                let (tx, rx) = mpsc::channel();
                self.receiver = Some(rx);
                self.status = "转换中…".into();
                self.progress = 0.0;
                thread::spawn(move || {
                    let profile = match profile {
                        Some(p) => ColorProfile::from_path(&p),
                        None => ColorProfile::liveview_default(),
                    };
                    let progress_tx = tx.clone();
                    let result = profile
                        .and_then(|p| {
                            convert_file(
                                &input,
                                &ConvertOptions {
                                    output,
                                    profile: Some(p),
                                    black_level: None,
                                    limit,
                                    force,
                                    export_wav: wav,
                                    dropped_frames,
                                },
                                |done, total| {
                                    let _ = progress_tx.send(GuiMessage::Progress(done, total));
                                },
                            )
                        })
                        .map(|r| r.completion_summary())
                        .map_err(|e| e.to_string());
                    let _ = tx.send(GuiMessage::Finished(result));
                });
            }
            ui.label(&self.status);
        });
    }
}

fn configure_fonts(ctx: &egui::Context) {
    let windows_fonts = std::env::var_os("WINDIR")
        .map(PathBuf::from)
        .unwrap_or_else(|| PathBuf::from(r"C:\Windows"))
        .join("Fonts");
    let candidates = [
        windows_fonts.join("msyh.ttc"),
        windows_fonts.join("simhei.ttf"),
        PathBuf::from("/System/Library/Fonts/Supplemental/Arial Unicode.ttf"),
        PathBuf::from("/System/Library/Fonts/STHeiti Light.ttc"),
        PathBuf::from("/System/Library/Fonts/Hiragino Sans GB.ttc"),
    ];
    let font_path = candidates.iter().find(|path| path.is_file());

    let Some(font_path) = font_path else {
        return;
    };
    let Ok(font_data) = std::fs::read(font_path) else {
        return;
    };

    let mut fonts = egui::FontDefinitions::default();
    fonts
        .font_data
        .insert("cjk".to_owned(), egui::FontData::from_owned(font_data));
    for family in [egui::FontFamily::Proportional, egui::FontFamily::Monospace] {
        fonts
            .families
            .get_mut(&family)
            .unwrap()
            .insert(0, "cjk".to_owned());
    }
    ctx.set_fonts(fonts);
}

fn main() -> eframe::Result<()> {
    eframe::run_native(
        "ZRV Converter",
        eframe::NativeOptions::default(),
        Box::new(|cc| {
            configure_fonts(&cc.egui_ctx);
            Ok(Box::new(App::default()))
        }),
    )
}
