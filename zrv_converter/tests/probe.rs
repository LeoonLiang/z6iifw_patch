use serde_json::{json, Value};
use std::{
    fs,
    path::PathBuf,
    process::{Command, Output},
    sync::atomic::{AtomicUsize, Ordering},
};
use zrv_converter::probe_file;

const PAGE: usize = 4096;
static NEXT_FIXTURE: AtomicUsize = AtomicUsize::new(0);

struct Fixture {
    dir: PathBuf,
    input: PathBuf,
}

impl Fixture {
    fn new(values: &[Option<u16>]) -> Self {
        let dir = PathBuf::from(env!("CARGO_MANIFEST_DIR"))
            .join("target")
            .join(format!(
                "probe-test-{}-{}",
                std::process::id(),
                NEXT_FIXTURE.fetch_add(1, Ordering::Relaxed)
            ));
        fs::create_dir_all(&dir).unwrap();
        let input = dir.join("input.ZRV");
        let mut data = Vec::new();
        append_block(
            &mut data,
            [
                0x3153525a, 13, 0x01700062, 64, 1920, 1080, 2880, 12, 24, 1, 0x02010100, 1920,
                1080, 0, 0, 12,
            ],
            &[],
            true,
        );
        for (index, value) in values.iter().enumerate() {
            let payload = value.map(flat_frame).unwrap_or_default();
            let mut header = [0; 16];
            header[..4].copy_from_slice(&[0x3152465a, 64, payload.len() as u32, index as u32 + 1]);
            header[15] = if value.is_some() { 1 } else { 3 };
            if index == 2 && value.is_some() {
                header[8..14].copy_from_slice(&[0x3142575a, 1, 832, 512, 512, 832]);
            }
            append_block(&mut data, header, &payload, true);
        }
        if !values.is_empty() {
            assert!(values.len() <= 25);
            let mut audio = [0; 16];
            audio[..11].copy_from_slice(&[
                0x3156415a,
                64,
                PAGE as u32,
                0,
                values.len() as u32,
                0,
                0,
                1,
                48000,
                2,
                16,
            ]);
            let mut timing = Vec::new();
            for _ in values {
                timing.extend_from_slice(&[0, 0, 1].map(u32::to_le_bytes).concat());
            }
            append_block(&mut data, audio, &timing, true);
        }
        let mut footer = [0; 16];
        footer[..5].copy_from_slice(&[0x444e455a, 64, 1, values.len() as u32, values.len() as u32]);
        append_block(&mut data, footer, &[], false);
        fs::write(&input, data).unwrap();
        Self { dir, input }
    }

    fn command(&self) -> Command {
        let mut command = Command::new(env!("CARGO_BIN_EXE_zrv-converter"));
        command.arg(&self.input);
        command
    }

    fn convert(&self, prefix: &str, args: &[&str]) -> (Value, String) {
        let output = self
            .command()
            .arg("--output")
            .arg(self.dir.join(format!("{prefix}.dng")))
            .arg("--no-profile")
            .args(args)
            .output()
            .unwrap();
        report(output)
    }
}

impl Drop for Fixture {
    fn drop(&mut self) {
        fs::remove_dir_all(&self.dir).unwrap();
    }
}

fn append_block(data: &mut Vec<u8>, header: [u32; 16], payload: &[u8], padded: bool) {
    let start = data.len();
    data.extend_from_slice(&header.map(u32::to_le_bytes).concat());
    data.extend_from_slice(payload);
    if padded {
        data.resize(start + (64 + payload.len()).div_ceil(PAGE) * PAGE, 0);
    }
}

fn flat_frame(value: u16) -> Vec<u8> {
    assert!([512, 513].contains(&value));
    let mut payload = Vec::new();
    let mut byte = 0u8;
    let mut bits = 0;
    for y in 0..1080 {
        for x in 0..1920 {
            let (code, length) = if value == 513 && x < 2 && y < 2 {
                (0b111001, 6)
            } else {
                (0b11110, 5)
            };
            for bit in (0..length).rev() {
                byte = (byte << 1) | ((code >> bit) & 1);
                bits += 1;
                if bits == 8 {
                    payload.push(byte);
                    byte = 0;
                    bits = 0;
                }
            }
        }
    }
    if bits != 0 {
        payload.push(byte << (8 - bits));
    }
    payload
}

fn report(output: Output) -> (Value, String) {
    let stderr = String::from_utf8(output.stderr).unwrap();
    assert!(output.status.success(), "{stderr}");
    (serde_json::from_slice(&output.stdout).unwrap(), stderr)
}

#[test]
fn cli_probe_matches_reference_payload_statistics_without_output_files() {
    let fixture = Fixture::new(&[None, Some(512), Some(512), None, Some(513), Some(512), None]);
    let (report, stderr) = report(fixture.command().arg("--probe").output().unwrap());
    let probe = &report["probe"];
    assert_eq!(probe["records"], 7);
    assert_eq!(probe["valid_frames"], 4);
    assert_eq!(probe["missing_frames"], 3);
    assert_eq!(probe["missing_ordinals"], json!([1, 4, 7]));
    assert_eq!(probe["distinct_payloads"], 2);
    assert_eq!(probe["repeated_frames"], 2);
    assert_eq!(probe["contiguous_repeated_frames"], 1);
    assert_eq!(probe["repeated_payload_groups"], json!([[2, 3, 6]]));
    assert_eq!(probe["repeated_payload_intervals"], json!({"1": 1, "3": 1}));
    assert_eq!(probe["contiguous_run_lengths"], json!({"1": 2, "2": 1}));
    assert_eq!(probe["repeated_runs"], json!([[2, 3]]));
    assert!(stderr.contains("丢帧 3 / 7（42.86%）"));
    assert_eq!(fs::read_dir(&fixture.dir).unwrap().count(), 1);
}

#[test]
fn cli_conversion_counts_missing_frames_separately_from_repeats_and_fills() {
    let fixture = Fixture::new(&[None, Some(512), Some(512), None, Some(513), Some(512), None]);
    let (full, stderr) = fixture.convert("full", &[]);
    assert_eq!(full["frames"], 6);
    assert_eq!(full["duplicated_frames"], 2);
    assert_eq!(full["leading_missing_frames"], 1);
    assert_eq!(full["ordinals"], json!([2, 3, 4, 5, 6, 7]));
    assert_eq!(full["probe"], full["converted_probe"]);
    assert_eq!(full["converted_probe"]["missing_frames"], 3);
    assert_eq!(full["converted_probe"]["repeated_frames"], 2);
    assert!(stderr.contains("输出 6 帧（有效 4 帧，补帧 2 帧）"));
    assert!(stderr.contains("丢帧 3 / 7（42.86%），跳过 1 帧"));
    assert_ne!(full["output_sha256"][0], full["output_sha256"][1]);
    assert_eq!(full["output_sha256"][1], full["output_sha256"][2]);
    assert_eq!(full["output_sha256"][4], full["output_sha256"][5]);
    for output in full["outputs"].as_array().unwrap() {
        let dng = fs::read(output.as_str().unwrap()).unwrap();
        assert_eq!(&dng[..4], b"II\x2a\x00");
        assert!(dng.len() > 1920 * 1080 * 2);
    }

    let (limited, stderr) = fixture.convert("limited", &["--limit", "3"]);
    assert_eq!(limited["ordinals"], json!([2, 3, 4]));
    assert_eq!(limited["duplicated_frames"], 1);
    assert_eq!(limited["probe"]["missing_frames"], 3);
    assert_eq!(limited["converted_probe"]["records"], 4);
    assert_eq!(
        limited["converted_probe"]["missing_ordinals"],
        json!([1, 4])
    );
    assert_eq!(limited["converted_probe"]["repeated_frames"], 1);
    assert!(stderr.contains("丢帧 2 / 4（50.00%），跳过 1 帧"));

    let (skip, stderr) = fixture.convert("skip", &["--dropped-frames", "skip"]);
    assert_eq!(skip["ordinals"], json!([2, 3, 5, 6]));
    assert_eq!(skip["duplicated_frames"], 0);
    assert_eq!(skip["probe"], skip["converted_probe"]);
    assert!(stderr.contains("丢帧 3 / 7（42.86%），跳过 3 帧"));

    let (skip_limit, _) =
        fixture.convert("skip-limit", &["--dropped-frames", "skip", "--limit", "2"]);
    assert_eq!(skip_limit["converted_probe"]["records"], 3);
    assert_eq!(
        skip_limit["converted_probe"]["missing_ordinals"],
        json!([1])
    );
    assert_eq!(skip_limit["probe"]["missing_frames"], 3);
}

#[test]
fn cli_handles_empty_all_missing_and_no_missing_clips() {
    for values in [vec![], vec![None, None, None], vec![Some(512), Some(512)]] {
        let fixture = Fixture::new(&values);
        let probe = probe_file(&fixture.input).unwrap();
        let (converted, stderr) = fixture.convert("frame", &[]);
        assert_eq!(converted["probe"], converted["converted_probe"]);
        assert_eq!(converted["probe"]["records"], values.len());
        assert_eq!(
            converted["frames"],
            values.iter().filter(|v| v.is_some()).count()
        );
        assert_eq!(converted["duplicated_frames"], 0);
        assert_eq!(
            converted["probe"]["missing_percent"],
            if values == [None, None, None] {
                100.0
            } else {
                0.0
            }
        );
        assert_eq!(
            converted["probe"],
            serde_json::to_value(probe.probe).unwrap()
        );
        assert!(!stderr.contains("NaN"));
    }
}

#[test]
fn cli_probe_rejects_invalid_streams_and_output_flags() {
    let fixture = Fixture::new(&[None]);
    let conflict = fixture
        .command()
        .arg("--probe")
        .arg("--wav")
        .arg(fixture.dir.join("audio.wav"))
        .output()
        .unwrap();
    assert!(!conflict.status.success());
    assert!(!fixture.dir.join("audio.wav").exists());
    let mut data = fs::read(&fixture.input).unwrap();
    data.pop();
    fs::write(&fixture.input, &data).unwrap();
    assert!(probe_file(&fixture.input).is_err());
    let failed = fixture.command().arg("--probe").output().unwrap();
    assert!(!failed.status.success());
    assert!(failed.stdout.is_empty());
    data[4..8].copy_from_slice(&12u32.to_le_bytes());
    fs::write(&fixture.input, &data).unwrap();
    assert!(probe_file(&fixture.input).is_err());
}
