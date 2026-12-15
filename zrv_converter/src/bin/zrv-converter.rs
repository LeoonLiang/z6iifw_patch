use clap::Parser;
use std::path::PathBuf;
use zrv_converter::{
    convert_file, export_wav_file, probe_file, ColorProfile, ConvertOptions, DroppedFrameMode,
};

#[derive(Parser)]
#[command(about = "Convert ZRV v13 RAW video to DNG frames")]
struct Args {
    input: PathBuf,
    #[arg(short, long)]
    output: Option<PathBuf>,
    #[arg(long)]
    wav: Option<PathBuf>,
    #[arg(long, conflicts_with_all = ["output", "wav"], help = "Analyze all source frames without writing DNG or WAV files")]
    probe: bool,
    #[arg(long)]
    color_profile: Option<PathBuf>,
    #[arg(long)]
    no_profile: bool,
    #[arg(long)]
    black_level: Option<u32>,
    #[arg(long, default_value_t = 0)]
    limit: usize,
    #[arg(long)]
    force: bool,
    #[arg(long, value_enum, default_value = "duplicate-previous")]
    dropped_frames: DroppedFrameMode,
}

fn main() -> Result<(), Box<dyn std::error::Error>> {
    let args = Args::parse();
    if args.probe {
        let report = probe_file(&args.input)?;
        eprintln!("{}", report.completion_summary());
        println!("{}", serde_json::to_string_pretty(&report)?);
        return Ok(());
    }
    if args.output.is_none() && args.wav.is_none() {
        return Err("provide --output and/or --wav, or use --probe".into());
    }
    if args.output.is_none() {
        let wav = args.wav.as_ref().unwrap();
        let report = export_wav_file(&args.input, wav, args.force)?;
        println!("{}", serde_json::to_string_pretty(&report)?);
        return Ok(());
    }
    let output = args.output.unwrap();
    let profile = if args.no_profile {
        None
    } else if let Some(path) = args.color_profile {
        Some(ColorProfile::from_path(&path)?)
    } else {
        Some(ColorProfile::liveview_default()?)
    };
    let options = ConvertOptions {
        output,
        profile,
        black_level: args.black_level,
        limit: if args.limit == 0 {
            None
        } else {
            Some(args.limit)
        },
        force: args.force,
        export_wav: args.wav,
        dropped_frames: args.dropped_frames,
    };
    let report = convert_file(&args.input, &options, |done, total| {
        eprintln!("{done}/{total}")
    })?;
    eprintln!("{}", report.completion_summary());
    println!("{}", serde_json::to_string_pretty(&report)?);
    Ok(())
}
