use serde::{Deserialize, Serialize};
use sha2::{Digest, Sha256};
use std::{
    fs,
    io::{self, Read, Seek, SeekFrom, Write},
    path::{Path, PathBuf},
};
use thiserror::Error;

mod probe;
pub use probe::{FrameProbe, ProbeReport};

pub const ZRV_MAGIC: u32 = 0x3153_525a;
const FRAME_MAGIC: u32 = 0x3152_465a;
const END_MAGIC: u32 = 0x444e_455a;
const AUDIO_MAGIC: u32 = 0x3156_415a;
const MXIC_MAGIC: u32 = 0x3144_584d;
const TARGET: u32 = 0x0170_0062;
const PAGE: usize = 4096;
const WB_MAGIC: u32 = 0x3142_575a;
const WB_VERSION: u32 = 1;
const EI_MAGIC: u32 = 0x3149_455a;
const EI_VERSION: u32 = 1;
const EI_HEADER_WORD: usize = 28;
const EI_GROUP_100: [u32; 7] = [100, 125, 160, 200, 250, 320, 400];
const EI_GROUP_800: [u32; 7] = [800, 1000, 1250, 1600, 2000, 2500, 3200];
const EI_GAINS_Q12: [u32; 7] = [4096, 5161, 6502, 8192, 10321, 13004, 16384];

#[derive(Debug, Error)]
pub enum Error {
    #[error("I/O error: {0}")]
    Io(#[from] io::Error),
    #[error("JSON error: {0}")]
    Json(#[from] serde_json::Error),
    #[error("invalid ZRV: {0}")]
    Invalid(String),
    #[error("unsupported ZRV: {0}")]
    Unsupported(String),
}

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct Rational(pub i32, pub i32);

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct ColorProfile {
    pub name: Option<String>,
    pub color_matrix: Vec<Rational>,
    pub black_level: Option<u32>,
    pub white_level: Option<u32>,
    pub as_shot_neutral: Option<Vec<Rational>>,
    pub calibration_illuminant: Option<u32>,
    pub white_balance_reference_gains: Option<[u32; 4]>,
}

impl ColorProfile {
    pub fn from_path(path: &Path) -> Result<Self, Error> {
        Ok(serde_json::from_slice(&fs::read(path)?)?)
    }
    pub fn liveview_default() -> Result<Self, Error> {
        Ok(serde_json::from_str(include_str!(
            "../README.profile.json"
        ))?)
    }
}

#[derive(Clone, Debug, Serialize, Deserialize, PartialEq)]
pub struct ExposureIndex {
    pub ei: u32,
    pub base_iso: u32,
    pub offset_thirds: u32,
    pub exposure_offset_ev: f64,
    pub preview_gain_q12: u32,
}

pub fn exposure_index_summary(value: Option<&ExposureIndex>) -> String {
    match value {
        Some(ei) => format!(
            "曝光指数: EI {}（基础 ISO {}，RAW 欠曝 +{:.2} EV，预览增益 {:.3}×）",
            ei.ei,
            ei.base_iso,
            ei.exposure_offset_ev,
            ei.preview_gain_q12 as f64 / 4096.0
        ),
        None => "曝光指数: 未记录".into(),
    }
}

#[derive(Clone, Debug, Serialize)]
pub struct ZrvHeaderInfo {
    pub source: [u32; 3],
    pub width: u32,
    pub height: u32,
    pub crop: [u32; 2],
    pub code_bits: u32,
    pub effective_bits: u32,
    pub fps_numerator: u32,
    pub fps_denominator: u32,
    pub cfa: String,
}

#[derive(Clone, Debug, Serialize)]
pub struct ZrvPreview {
    pub info: ZrvHeaderInfo,
    pub ordinal: u32,
    pub width: usize,
    pub height: usize,
    pub rgba: Vec<u8>,
}

fn header_info_from_words(h: &[u32]) -> ZrvHeaderInfo {
    let bits = if h[15] == 0 { 12 } else { h[15] };
    ZrvHeaderInfo {
        source: [h[4], h[5], h[6]],
        width: h[11],
        height: h[12],
        crop: [h[13], h[14]],
        code_bits: h[7],
        effective_bits: bits,
        fps_numerator: h[8],
        fps_denominator: h[9],
        cfa: "RGGB".into(),
    }
}

pub fn read_header_info(input: &Path) -> Result<ZrvHeaderInfo, Error> {
    let mut file = fs::File::open(input)?;
    let file_len = file.metadata()?.len() as usize;
    let header = read_header_page(&mut file, file_len)?;
    let h = zrv_header(&header)?;
    Ok(header_info_from_words(&h))
}

fn preview_frame_location(
    file: &mut fs::File,
    file_len: usize,
    width: usize,
    height: usize,
) -> Result<(u32, usize, usize), Error> {
    let max_payload = width * height * 19 / 8;
    let mut offset = PAGE;
    let mut block_header = [0u8; 64];
    while offset + 64 <= file_len {
        read_at(file, offset, &mut block_header)?;
        let b = words(&block_header, 0, 16)?;
        if b[1] != 64 {
            return Err(Error::Invalid(format!("invalid block header at {offset}")));
        }
        if b[0] == MXIC_MAGIC {
            if b[2] as usize != PAGE || offset + PAGE > file_len {
                return Err(Error::Invalid("invalid MXIC block".into()));
            }
            offset += b[2] as usize;
            continue;
        }
        if b[0] == END_MAGIC {
            break;
        }
        if b[0] == AUDIO_MAGIC {
            let size = align_page(64 + 12 * b[4] as usize + 4 * b[6] as usize);
            if !(1..=25).contains(&b[4]) || b[2] as usize != size || offset + size > file_len {
                return Err(Error::Invalid("invalid audio timing block".into()));
            }
            offset += size;
            continue;
        }
        if b[0] != FRAME_MAGIC
            || b[2] as usize > max_payload
            || !(b[15] == 1 || b[15] == 3)
        {
            return Err(Error::Invalid(format!("invalid frame record at {offset}")));
        }
        let span = align_page(64 + b[2] as usize);
        if offset + span > file_len {
            break;
        }
        if b[15] == 1 && b[2] != 0 {
            return Ok((b[3], offset + 64, b[2] as usize));
        }
        offset += span;
    }
    Err(Error::Invalid("ZRV contains no complete frame".into()))
}

pub fn preview_first_frame(input: &Path, max_dim: usize) -> Result<ZrvPreview, Error> {
    let mut file = fs::File::open(input)?;
    let file_len = file.metadata()?.len() as usize;
    let header = read_header_page(&mut file, file_len)?;
    let h = zrv_header(&header)?;
    let info = header_info_from_words(&h);
    let width = info.width as usize;
    let height = info.height as usize;
    let (ordinal, offset, length) = preview_frame_location(&mut file, file_len, width, height)?;
    let mut payload = vec![0u8; length];
    read_at(&mut file, offset, &mut payload)?;
    let raw = decode_nef(&payload, width, height, 512, 4)?;
    let profile = ColorProfile::liveview_default().ok();
    let (black, white) = dng_levels(profile.as_ref(), None, info.effective_bits);
    let black = black.unwrap_or(0);
    let target = max_dim.max(16) as f32;
    let scale = (width.max(height) as f32 / target).max(1.0);
    let out_w = ((width as f32 / scale).round() as usize).max(1);
    let out_h = ((height as f32 / scale).round() as usize).max(1);
    let mut rgba = vec![0u8; out_w * out_h * 4];
    let span = (white.max(black + 1) - black) as f32;
    let tone = |v: u16| -> u8 {
        let x = ((v as f32 - black as f32) / span).clamp(0.0, 1.0);
        (x.sqrt() * 255.0).round() as u8
    };
    for oy in 0..out_h {
        let sy = (((oy as f32 + 0.5) * height as f32 / out_h as f32) as usize)
            .min(height.saturating_sub(1))
            & !1usize;
        let y = sy.min(height.saturating_sub(2));
        for ox in 0..out_w {
            let sx = (((ox as f32 + 0.5) * width as f32 / out_w as f32) as usize)
                .min(width.saturating_sub(1))
                & !1usize;
            let x = sx.min(width.saturating_sub(2));
            let r = raw[y * width + x];
            let g1 = raw[y * width + x + 1];
            let g2 = raw[(y + 1) * width + x];
            let b = raw[(y + 1) * width + x + 1];
            let g = ((g1 as u32 + g2 as u32) / 2) as u16;
            let i = (oy * out_w + ox) * 4;
            rgba[i] = tone(r);
            rgba[i + 1] = tone(g);
            rgba[i + 2] = tone(b);
            rgba[i + 3] = 255;
        }
    }
    Ok(ZrvPreview {
        info,
        ordinal,
        width: out_w,
        height: out_h,
        rgba,
    })
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Serialize, clap::ValueEnum)]
#[serde(rename_all = "kebab-case")]
pub enum DroppedFrameMode {
    Skip,
    #[default]
    DuplicatePrevious,
}

#[derive(Clone, Debug)]
pub struct ConvertOptions {
    pub output: PathBuf,
    pub profile: Option<ColorProfile>,
    pub black_level: Option<u32>,
    pub limit: Option<usize>,
    pub force: bool,
    pub export_wav: Option<PathBuf>,
    pub dropped_frames: DroppedFrameMode,
}

#[derive(Clone, Debug, Serialize)]
pub struct ConvertReport {
    pub input: String,
    pub input_sha256: String,
    pub source: [u32; 3],
    pub code_bits: u32,
    pub effective_bits: u32,
    pub frame: [u32; 2],
    pub crop: [u32; 2],
    pub fps_numerator: u32,
    pub frame_step: u32,
    pub cfa: String,
    pub dng_bits: u32,
    pub zrv_version: u32,
    pub frames: usize,
    pub dropped_frames: DroppedFrameMode,
    pub duplicated_frames: usize,
    pub leading_missing_frames: u32,
    pub ordinals: Vec<u32>,
    pub color_matrix: String,
    pub black_level: Option<u32>,
    pub white_level: u32,
    pub outputs: Vec<String>,
    pub output_sha256: Vec<String>,
    pub exposure_index: Option<ExposureIndex>,
    pub stream: StreamSummary,
    pub probe: FrameProbe,
    pub converted_probe: FrameProbe,
    pub wav: Option<WavReport>,
}

impl ConvertReport {
    pub fn completion_summary(&self) -> String {
        let probe = &self.converted_probe;
        format!(
            "完成: 输出 {} 帧（有效 {} 帧，补帧 {} 帧）{}\n\
             本次转换范围: 前 {} 个时间轴位置，丢帧 {} / {}（{:.2}%），跳过 {} 帧\n\
             源数据重复: {} 帧（相邻重复 {} 帧，不含补帧；不计入确认丢帧）\n\
             源文件全片: 丢帧 {} / {}（{:.2}%）\n{}",
            self.frames,
            self.frames - self.duplicated_frames,
            self.duplicated_frames,
            if self.wav.is_some() {
                "，WAV 已导出"
            } else {
                ""
            },
            probe.records,
            probe.missing_frames,
            probe.records,
            probe.missing_percent,
            probe.missing_frames as usize - self.duplicated_frames,
            probe.repeated_frames,
            probe.contiguous_repeated_frames,
            self.probe.missing_frames,
            self.probe.records,
            self.probe.missing_percent,
            exposure_index_summary(self.exposure_index.as_ref()),
        )
    }
}

#[derive(Clone, Debug, Default, Serialize)]
pub struct StreamSummary {
    pub records: u32,
    pub missing_frames: u32,
    pub timed_frames: u32,
    pub write_total_ms: u64,
    pub write_max_ms: u32,
    pub end_reason: Option<u32>,
    pub white_balance_initial: Option<[u32; 4]>,
    pub white_balance_updates: Vec<WhiteBalanceUpdate>,
    pub exposure_index: Option<ExposureIndex>,
    pub pcm_samples: u64,
    pub pcm_partial_groups: u32,
}

#[derive(Clone, Debug, Serialize)]
pub struct WhiteBalanceUpdate {
    pub ordinal: u32,
    pub gains: [u32; 4],
}
#[derive(Clone, Debug, Serialize)]
pub struct WavReport {
    pub output: String,
    pub sample_frames: u64,
}

pub fn sha256_hex(data: &[u8]) -> String {
    let mut hasher = Sha256::new();
    hasher.update(data);
    format!("{:x}", hasher.finalize())
}

fn read_at(file: &mut fs::File, offset: usize, buf: &mut [u8]) -> Result<(), Error> {
    file.seek(SeekFrom::Start(offset as u64))?;
    file.read_exact(buf)?;
    Ok(())
}
fn read_header_page(file: &mut fs::File, file_len: usize) -> Result<Vec<u8>, Error> {
    if file_len < PAGE {
        return Err(Error::Invalid("ZRV too short".into()));
    }
    let mut data = vec![0u8; PAGE];
    read_at(file, 0, &mut data)?;
    Ok(data)
}
fn sha256_file(path: &Path) -> Result<String, Error> {
    let mut file = fs::File::open(path)?;
    let mut buf = [0u8; 64 * 1024];
    let mut hasher = Sha256::new();
    loop {
        let n = file.read(&mut buf)?;
        if n == 0 {
            break;
        }
        hasher.update(&buf[..n]);
    }
    Ok(format!("{:x}", hasher.finalize()))
}
fn u32_at(data: &[u8], off: usize) -> Result<u32, Error> {
    let bytes = data
        .get(off..off + 4)
        .ok_or_else(|| Error::Invalid(format!("truncated u32 at {off}")))?;
    Ok(u32::from_le_bytes(bytes.try_into().unwrap()))
}
fn words(data: &[u8], off: usize, count: usize) -> Result<Vec<u32>, Error> {
    (0..count).map(|i| u32_at(data, off + i * 4)).collect()
}
fn align_page(n: usize) -> usize {
    (n + PAGE - 1) & !(PAGE - 1)
}

struct BitReader<'a> {
    data: &'a [u8],
    pos: usize,
}
impl<'a> BitReader<'a> {
    fn new(data: &'a [u8]) -> Self {
        Self { data, pos: 0 }
    }
    fn read(&mut self, n: usize) -> Result<u32, Error> {
        if self.pos + n > self.data.len() * 8 {
            return Err(Error::Invalid("truncated F0 bitstream".into()));
        }
        let mut v = 0;
        for _ in 0..n {
            v = (v << 1) | ((self.data[self.pos / 8] >> (7 - self.pos % 8)) & 1) as u32;
            self.pos += 1;
        }
        Ok(v)
    }
    fn peek8(&mut self) -> Result<u8, Error> {
        let p = self.pos;
        let available = (self.data.len() * 8).saturating_sub(p).min(8);
        let v = self.read(available)? << (8 - available);
        self.pos = p;
        Ok(v as u8)
    }
}

const NEF12_CODES: [u16; 15] = [
    0x3c00, 0x3800, 0x3000, 0x2000, 0x1000, 0, 0x1800, 0x2800, 0x3400, 0x3a00, 0x3e00, 0x3f00,
    0x3f80, 0, 0,
];
const NEF12_LENGTHS: [u8; 15] = [5, 5, 4, 3, 3, 2, 3, 3, 4, 5, 6, 7, 7, 0, 0];
const NEF14_CODES: [u16; 15] = [
    0x3e00, 0x3f00, 0x3d00, 0x3800, 0x3000, 0x2000, 0x1000, 0, 0x1800, 0x2800, 0x3400, 0x3a00,
    0x3c00, 0x3f80, 0x3fc0,
];
const NEF14_LENGTHS: [u8; 15] = [6, 7, 6, 5, 4, 3, 3, 2, 3, 3, 4, 5, 6, 8, 8];

fn prefix_table(version: u32) -> [(u8, u8); 256] {
    let (codes, lengths) = if version >= 4 {
        (&NEF12_CODES, &NEF12_LENGTHS)
    } else {
        (&NEF14_CODES, &NEF14_LENGTHS)
    };
    let mut table = [(0, 0); 256];
    for cat in 0..15 {
        let len = lengths[cat];
        if len == 0 {
            continue;
        }
        let code = codes[cat] >> (14 - len);
        for p in (code << (8 - len))..((code + 1) << (8 - len)) {
            table[p as usize] = (len, cat as u8);
        }
    }
    table
}

pub fn decode_nef(
    stream: &[u8],
    width: usize,
    height: usize,
    seed: i32,
    version: u32,
) -> Result<Vec<u16>, Error> {
    let table = prefix_table(version);
    let mut bits = BitReader::new(stream);
    let mut vertical = [[seed; 2]; 2];
    let mut raw = vec![0u16; width * height];
    for y in 0..height {
        let mut horizontal = [0i32; 2];
        for x in 0..width {
            let (len, cat) = table[bits.peek8()? as usize];
            if len == 0 {
                return Err(Error::Invalid(format!(
                    "invalid F0 prefix at sample {}",
                    y * width + x
                )));
            }
            bits.read(len as usize)?;
            let payload = bits.read(cat as usize)? as i32;
            let difference = if cat > 0 && payload & (1 << (cat - 1)) == 0 {
                payload - ((1 << cat) - 1)
            } else {
                payload
            };
            let predictor = if x < 2 {
                vertical[y & 1][x]
            } else {
                horizontal[x & 1]
            };
            let value = predictor + difference;
            if x < 2 {
                vertical[y & 1][x] = value;
            }
            horizontal[x & 1] = value;
            if !(0..=65535).contains(&value) {
                return Err(Error::Invalid("decoded sample outside u16 range".into()));
            }
            raw[y * width + x] = value as u16;
        }
    }
    Ok(raw)
}

fn read_wb(w: &[u32]) -> Result<[u32; 4], Error> {
    if w.len() != 6
        || w[0] != WB_MAGIC
        || w[1] != WB_VERSION
        || w[2..].iter().any(|v| *v < 16 || *v > 4096)
    {
        return Err(Error::Invalid("invalid ZWB1 white-balance metadata".into()));
    }
    Ok([w[2], w[3], w[4], w[5]])
}
fn read_exposure_index(data: &[u8]) -> Result<Option<ExposureIndex>, Error> {
    if data.len() < (EI_HEADER_WORD + 6) * 4 {
        return Ok(None);
    }
    let w = words(data, EI_HEADER_WORD * 4, 6)?;
    if w[0] == 0 {
        if w[1..].iter().any(|v| *v != 0) {
            return Err(Error::Invalid(
                "invalid ZEI1 exposure-index metadata".into(),
            ));
        }
        return Ok(None);
    }
    if w[0] != EI_MAGIC || w[1] != EI_VERSION {
        return Err(Error::Invalid(
            "invalid ZEI1 exposure-index metadata".into(),
        ));
    }
    let ei = w[2];
    let base_iso = w[3];
    let offset_thirds = w[4];
    let gain = w[5];
    let group = match base_iso {
        100 => &EI_GROUP_100,
        800 => &EI_GROUP_800,
        _ => {
            return Err(Error::Invalid(
                "invalid ZEI1 exposure-index metadata".into(),
            ))
        }
    };
    let index = group
        .iter()
        .position(|value| *value == ei)
        .ok_or_else(|| Error::Invalid("invalid ZEI1 exposure-index metadata".into()))?;
    if offset_thirds as usize != index || gain != EI_GAINS_Q12[index] {
        return Err(Error::Invalid(
            "invalid ZEI1 exposure-index metadata".into(),
        ));
    }
    Ok(Some(ExposureIndex {
        ei,
        base_iso,
        offset_thirds,
        exposure_offset_ev: offset_thirds as f64 / 3.0,
        preview_gain_q12: gain,
    }))
}

pub fn read_header_exposure_index(input: &Path) -> Result<Option<ExposureIndex>, Error> {
    let mut file = fs::File::open(input)?;
    let mut data = vec![0u8; PAGE];
    let mut filled = 0;
    while filled < data.len() {
        let n = file.read(&mut data[filled..])?;
        if n == 0 {
            break;
        }
        filled += n;
    }
    if filled < PAGE {
        return Err(Error::Invalid("ZRV too short".into()));
    }
    zrv_header(&data)?;
    read_exposure_index(&data)
}

fn gcd(mut a: i64, mut b: i64) -> i64 {
    while b != 0 {
        (a, b) = (b, a % b);
    }
    a.abs()
}
pub fn wb_neutral(gains: [u32; 4], profile: Option<&ColorProfile>) -> Result<Vec<Rational>, Error> {
    let [r, gr, gb, b] = gains;
    let green = (gr + gb) as i64;
    let base = vec![(green, 2 * r as i64), (1, 1), (green, 2 * b as i64)];
    let Some(p) = profile else {
        return Ok(base
            .into_iter()
            .map(|(a, b)| Rational(a as i32, b as i32))
            .collect());
    };
    let Some(reference) = p.white_balance_reference_gains else {
        return Ok(base
            .into_iter()
            .map(|(a, b)| Rational(a as i32, b as i32))
            .collect());
    };
    if gains
        .iter()
        .chain(reference.iter())
        .any(|v| *v < 16 || *v > 4096)
    {
        return Err(Error::Invalid(
            "white-balance gain outside calibrated range".into(),
        ));
    }
    let refn = wb_neutral(reference, None)?;
    let target = p
        .as_shot_neutral
        .as_ref()
        .ok_or_else(|| Error::Invalid("profile lacks as_shot_neutral".into()))?;
    let mut result = Vec::with_capacity(3);
    for (i, (value, ref_value)) in base.iter().zip(refn.iter()).enumerate() {
        let n = target[i].0 as i64 * value.0 * ref_value.1 as i64;
        let d = target[i].1 as i64 * value.1 * ref_value.0 as i64;
        let g = gcd(n, d);
        result.push(Rational((n / g) as i32, (d / g) as i32));
    }
    result[1] = Rational(1, 1);
    Ok(result)
}

#[derive(Clone)]
struct Frame {
    ordinal: u32,
    offset: usize,
    length: usize,
    wb: Option<[u32; 4]>,
}
impl Frame {
    fn read_payload(&self, file: &mut fs::File) -> Result<Vec<u8>, Error> {
        let mut payload = vec![0u8; self.length];
        read_at(file, self.offset, &mut payload)?;
        Ok(payload)
    }
}
#[derive(Clone)]
struct AudioBlock {
    offset: usize,
    samples: u32,
    lead: u32,
    duration: u64,
}

fn parse_stream(
    file: &mut fs::File,
    file_len: usize,
    header: &[u8],
    summary: &mut StreamSummary,
    audio: &mut Vec<AudioBlock>,
) -> Result<Vec<Frame>, Error> {
    let initial = words(header, 22 * 4, 6)?;
    let mut current = if initial[0] == WB_MAGIC {
        Some(read_wb(&initial)?)
    } else {
        None
    };
    if (initial[0] != 0 && initial[0] != WB_MAGIC)
        || (initial[0] == 0 && initial[1..].iter().any(|v| *v != 0))
    {
        return Err(Error::Invalid("invalid ZWB1 header".into()));
    }
    summary.white_balance_initial = current;
    summary.exposure_index = read_exposure_index(header)?;
    let width = u32_at(header, 44)? as usize;
    let height = u32_at(header, 48)? as usize;
    let max_payload = width * height * 19 / 8;
    let fps_n = u32_at(header, 32)?;
    let fps_d = u32_at(header, 36)?;
    if fps_n == 0 || fps_d == 0 {
        return Err(Error::Invalid("invalid frame rate".into()));
    }
    let samples_at = |frame: u32| frame as u64 * 48000 * fps_d as u64 / fps_n as u64;
    let mut offset = PAGE;
    let mut frames = Vec::new();
    let mut block_header = [0u8; 64];
    while offset + 64 <= file_len {
        read_at(file, offset, &mut block_header)?;
        let b = words(&block_header, 0, 16)?;
        if b[1] != 64 {
            return Err(Error::Invalid(format!("invalid block header at {offset}")));
        }
        if b[0] == MXIC_MAGIC {
            if b[2] as usize != PAGE || offset + PAGE > file_len {
                return Err(Error::Invalid("invalid MXIC block".into()));
            }
            offset += b[2] as usize;
            continue;
        }
        if b[0] == END_MAGIC {
            if offset + 64 != file_len
                || !(1..=8).contains(&b[2])
                || b[3] != b[4]
                || b[3] != summary.records
                || b[3] != summary.timed_frames
                || b[11] != summary.write_total_ms as u32
                || b[12] != summary.write_max_ms
            {
                return Err(Error::Invalid("invalid v13 footer".into()));
            }
            summary.end_reason = Some(b[2]);
            return Ok(frames);
        }
        if b[0] == AUDIO_MAGIC {
            let count = b[4];
            let lead = b[5];
            let pcm = b[6];
            let status = b[7];
            let duration = samples_at(b[3] + count) - samples_at(b[3]);
            let size = align_page(64 + 12 * count as usize + 4 * pcm as usize);
            if !(1..=25).contains(&count)
                || b[2] as usize != size
                || b[3] != summary.timed_frames
                || b[3] + count > summary.records
                || status > 4
                || (b[8], b[9], b[10]) != (48000, 2, 16)
                || lead + pcm > duration as u32
                || (status == 0 && pcm as u64 != duration)
            {
                return Err(Error::Invalid("invalid audio timing block".into()));
            }
            if offset + size > file_len {
                break;
            }
            let mut timing = vec![0u8; 12 * count as usize];
            read_at(file, offset + 64, &mut timing)?;
            for i in 0..count as usize {
                let elapsed = u32_at(&timing, i * 12 + 4)?;
                let queued = u32_at(&timing, i * 12 + 8)?;
                if !(1..=3).contains(&queued) {
                    return Err(Error::Invalid("invalid audio queue depth".into()));
                }
                summary.write_total_ms += elapsed as u64;
                summary.write_max_ms = summary.write_max_ms.max(elapsed);
            }
            summary.timed_frames += count;
            summary.pcm_samples += pcm as u64;
            summary.pcm_partial_groups += (status != 0) as u32;
            audio.push(AudioBlock {
                offset: offset + 64 + 12 * count as usize,
                samples: pcm,
                lead,
                duration: duration as u64,
            });
            offset += size;
            continue;
        }
        let encoding = b[15];
        if b[0] != FRAME_MAGIC
            || b[3] != summary.records + 1
            || !(encoding == 1 || encoding == 3)
            || (b[2] == 0) != (encoding == 3)
            || b[2] as usize > max_payload
        {
            return Err(Error::Invalid(format!("invalid frame record at {offset}")));
        }
        let frame_wb = if b[8] == 0 {
            if b[9..14].iter().any(|v| *v != 0) {
                return Err(Error::Invalid("invalid reserved frame metadata".into()));
            }
            None
        } else if b[8] == WB_MAGIC {
            let w = read_wb(&b[8..14])?;
            current = Some(w);
            summary.white_balance_updates.push(WhiteBalanceUpdate {
                ordinal: b[3],
                gains: w,
            });
            Some(w)
        } else {
            return Err(Error::Invalid("invalid frame ZWB1 metadata".into()));
        };
        let span = align_page(64 + b[2] as usize);
        if offset + span > file_len {
            break;
        }
        summary.records += 1;
        if encoding == 1 {
            frames.push(Frame {
                ordinal: b[3],
                offset: offset + 64,
                length: b[2] as usize,
                wb: frame_wb.or(current),
            });
        } else {
            summary.missing_frames += 1;
        }
        offset += span;
    }
    Err(Error::Invalid("ZRV ended without a valid footer".into()))
}

fn dng_levels(
    profile: Option<&ColorProfile>,
    override_black: Option<u32>,
    bits: u32,
) -> (Option<u32>, u32) {
    let white = if bits == 10 || profile.is_none() {
        (1 << bits) - 1
    } else {
        profile.unwrap().white_level.unwrap_or(4095)
    };
    let black = override_black.or_else(|| {
        profile
            .and_then(|p| p.black_level)
            .map(|v| v >> (12 - bits))
    });
    (black, white)
}
fn pack_u16(v: &mut Vec<u8>, values: &[u16]) {
    for x in values {
        v.extend_from_slice(&x.to_le_bytes());
    }
}
fn pack_u32(v: &mut Vec<u8>, values: &[u32]) {
    for x in values {
        v.extend_from_slice(&x.to_le_bytes());
    }
}
fn rational_bytes(values: &[Rational], signed: bool) -> Vec<u8> {
    let mut v = Vec::new();
    for r in values {
        if signed {
            v.extend_from_slice(&r.0.to_le_bytes());
        } else {
            v.extend_from_slice(&(r.0.max(0) as u32).to_le_bytes());
        }
        if signed {
            v.extend_from_slice(&r.1.to_le_bytes());
        } else {
            v.extend_from_slice(&(r.1.max(0) as u32).to_le_bytes());
        }
    }
    v
}
fn write_dng(
    path: &Path,
    raw: &[u16],
    width: usize,
    height: usize,
    profile: Option<&ColorProfile>,
    black: Option<u32>,
    white: u32,
    bits: u32,
    neutral: Option<Vec<Rational>>,
    baseline_exposure: Option<Rational>,
    frame_rate: Option<Rational>,
    force: bool,
) -> Result<(), Error> {
    if path.exists() && !force {
        return Err(Error::Invalid(format!(
            "{} exists; use force",
            path.display()
        )));
    }
    if width % 2 != 0 || height % 2 != 0 {
        return Err(Error::Invalid("Bayer dimensions must be even".into()));
    }
    let matrix = profile.map(|p| p.color_matrix.clone()).unwrap_or_else(|| {
        vec![
            Rational(1, 1),
            Rational(0, 1),
            Rational(0, 1),
            Rational(0, 1),
            Rational(1, 1),
            Rational(0, 1),
            Rational(0, 1),
            Rational(0, 1),
            Rational(1, 1),
        ]
    });
    if matrix.len() != 9 {
        return Err(Error::Invalid(
            "color matrix must contain nine rationals".into(),
        ));
    }
    let black = black.or_else(|| profile.and_then(|p| p.black_level));
    if black.is_some_and(|v| v >= white) {
        return Err(Error::Invalid(
            "black level must be below white level".into(),
        ));
    }
    let mut entries: Vec<(u16, u16, u32, Vec<u8>)> = Vec::new();
    let ascii = |s: String| {
        let mut v = s.into_bytes();
        v.push(0);
        v
    };
    let mut e = |tag, kind, count, value: Vec<u8>| entries.push((tag, kind, count, value));
    e(254, 4, 1, 0u32.to_le_bytes().to_vec());
    e(256, 4, 1, (width as u32).to_le_bytes().to_vec());
    e(257, 4, 1, (height as u32).to_le_bytes().to_vec());
    e(258, 3, 1, 16u16.to_le_bytes().to_vec());
    e(259, 3, 1, 1u16.to_le_bytes().to_vec());
    e(262, 3, 1, 32803u16.to_le_bytes().to_vec());
    let make_ascii = |s: String| ascii(s);
    let make_vendor = make_ascii("NIKON CORPORATION".into());
    e(271, 2, make_vendor.len() as u32, make_vendor);
    let model = format!("NIKON Z 6_2 (RAW{bits} probe)");
    e(272, 2, model.len() as u32 + 1, make_ascii(model));
    e(273, 4, 1, 0u32.to_le_bytes().to_vec());
    e(274, 3, 1, 1u16.to_le_bytes().to_vec());
    e(277, 3, 1, 1u16.to_le_bytes().to_vec());
    e(278, 4, 1, (height as u32).to_le_bytes().to_vec());
    e(279, 4, 1, ((raw.len() * 2) as u32).to_le_bytes().to_vec());
    e(284, 3, 1, 1u16.to_le_bytes().to_vec());
    e(33421, 3, 2, {
        let mut v = Vec::new();
        pack_u16(&mut v, &[2, 2]);
        v
    });
    e(33422, 1, 4, vec![0, 1, 1, 2]);
    e(50706, 1, 4, vec![1, 4, 0, 0]);
    e(50707, 1, 4, vec![1, 1, 0, 0]);
    let desc = format!("NIKON Z 6_2 RAW{bits}");
    e(50708, 2, desc.len() as u32 + 1, make_ascii(desc));
    e(50710, 1, 3, vec![0, 1, 2]);
    e(50711, 3, 1, 1u16.to_le_bytes().to_vec());
    e(50717, 4, 1, white.to_le_bytes().to_vec());
    e(50721, 10, 9, rational_bytes(&matrix, true));
    e(
        50778,
        3,
        1,
        (profile.and_then(|p| p.calibration_illuminant).unwrap_or(21) as u16)
            .to_le_bytes()
            .to_vec(),
    );
    e(50829, 4, 4, {
        let mut v = Vec::new();
        pack_u32(&mut v, &[0, 0, height as u32, width as u32]);
        v
    });
    e(50718, 5, 2, rational_bytes(
        &[Rational(1, 1), Rational(1, 1)],
        false,
    ));
    e(50719, 4, 2, {
        let mut v = Vec::new();
        pack_u32(&mut v, &[0, 0]);
        v
    });
    e(50720, 4, 2, {
        let mut v = Vec::new();
        pack_u32(&mut v, &[width as u32, height as u32]);
        v
    });
    if let Some(v) = black {
        e(50714, 4, 1, v.to_le_bytes().to_vec());
    }
    if let Some(v) = neutral {
        e(50728, 5, 3, rational_bytes(&v, false));
    }
    if let Some(v) = baseline_exposure {
        e(50730, 10, 1, rational_bytes(&[v], true));
    }
    if let Some(v) = frame_rate {
        if v.0 <= 0 || v.1 <= 0 {
            return Err(Error::Invalid("frame rate must be positive".into()));
        }
        e(51044, 10, 1, rational_bytes(&[v], true));
    }
    entries.sort_by_key(|x| x.0);
    let type_size = |k: u16| match k {
        1 | 2 => 1,
        3 => 2,
        4 => 4,
        5 | 10 => 8,
        _ => 0,
    };
    let extra_base = 8 + 2 + entries.len() * 12 + 4;
    let mut external = Vec::new();
    let mut prepared = Vec::new();
    for (tag, kind, mut count, value) in entries {
        if kind == 2 {
            count = value.len() as u32;
        }
        let sz = type_size(kind) * count as usize;
        if sz != value.len() {
            return Err(Error::Invalid(format!("bad TIFF field size for tag {tag}")));
        }
        let stored = if sz <= 4 {
            let mut x = value;
            x.resize(4, 0);
            x
        } else {
            let off = (extra_base + external.len()) as u32;
            external.extend_from_slice(&value);
            while external.len() % 4 != 0 {
                external.push(0);
            }
            off.to_le_bytes().to_vec()
        };
        prepared.push((tag, kind, count, stored));
    }
    let mut prefix = Vec::new();
    prefix.extend_from_slice(b"II");
    prefix.extend_from_slice(&42u16.to_le_bytes());
    prefix.extend_from_slice(&8u32.to_le_bytes());
    prefix.extend_from_slice(&(prepared.len() as u16).to_le_bytes());
    for (tag, kind, count, stored) in &prepared {
        prefix.extend_from_slice(&tag.to_le_bytes());
        prefix.extend_from_slice(&kind.to_le_bytes());
        prefix.extend_from_slice(&count.to_le_bytes());
        prefix.extend_from_slice(stored);
    }
    prefix.extend_from_slice(&0u32.to_le_bytes());
    prefix.extend_from_slice(&external);
    let pixel_offset = (prefix.len() + 63) & !63;
    while prefix.len() < pixel_offset {
        prefix.push(0);
    }
    let mut p = 8 + 2;
    for (tag, _, _, _) in &prepared {
        if *tag == 273 {
            prefix[p + 8..p + 12].copy_from_slice(&(pixel_offset as u32).to_le_bytes());
        }
        p += 12;
    }
    let mut pixels = Vec::with_capacity(raw.len() * 2);
    pack_u16(&mut pixels, raw);
    if let Some(parent) = path.parent() {
        fs::create_dir_all(parent)?;
    }
    let mut out = fs::File::create(path)?;
    out.write_all(&prefix)?;
    out.write_all(&pixels)?;
    Ok(())
}

pub fn export_wav_file(input: &Path, output: &Path, force: bool) -> Result<WavReport, Error> {
    let mut file = fs::File::open(input)?;
    let file_len = file.metadata()?.len() as usize;
    if file_len < PAGE {
        return Err(Error::Unsupported(
            "WAV export requires a Z62 v13 ZRV".into(),
        ));
    }
    let header = read_header_page(&mut file, file_len)?;
    if u32_at(&header, 0)? != ZRV_MAGIC
        || u32_at(&header, 4)? != 13
        || u32_at(&header, 8)? != TARGET
        || u32_at(&header, 12)? != 64
    {
        return Err(Error::Unsupported(
            "WAV export requires a Z62 v13 ZRV".into(),
        ));
    }
    let mut summary = StreamSummary::default();
    let mut audio = Vec::new();
    let _ = parse_stream(&mut file, file_len, &header, &mut summary, &mut audio)?;
    export_wav_bytes(
        &mut file,
        file_len,
        output,
        force,
        &audio,
        summary.records,
        u32_at(&header, 32)?,
        u32_at(&header, 36)?,
    )
}

fn output_frames(
    frames: &[Frame],
    records: u32,
    mode: DroppedFrameMode,
    limit: Option<usize>,
) -> Vec<(u32, usize)> {
    let mut plan = Vec::new();
    for (index, frame) in frames.iter().enumerate() {
        let end = if mode == DroppedFrameMode::DuplicatePrevious {
            frames
                .get(index + 1)
                .map(|next| next.ordinal - 1)
                .unwrap_or(records)
        } else {
            frame.ordinal
        };
        for ordinal in frame.ordinal..=end {
            if plan.len() == limit.unwrap_or(usize::MAX) {
                return plan;
            }
            plan.push((ordinal, index));
        }
    }
    plan
}

fn zrv_header(data: &[u8]) -> Result<Vec<u32>, Error> {
    if data.len() < PAGE {
        return Err(Error::Invalid("ZRV too short".into()));
    }
    let h = words(data, 0, 16)?;
    if h[0] != ZRV_MAGIC || h[1] != 13 || h[2] != TARGET || h[3] != 64 {
        return Err(Error::Unsupported("expected ZRV v13 for Z62 C 1.70".into()));
    }
    let [src_w, src_h, src_stride, code_bits] = [h[4], h[5], h[6], h[7]];
    let [fps_n, frame_step, cfa] = [h[8], h[9], h[10]];
    let [width, height, crop_x, crop_y] = [h[11], h[12], h[13], h[14]];
    let bits = if h[15] == 0 { 12 } else { h[15] };
    if code_bits != 12 || ![10, 12].contains(&bits) || width % 2 != 0 || height % 2 != 0 {
        return Err(Error::Unsupported(
            "unsupported geometry or effective bit depth".into(),
        ));
    }
    let fhd = width == 1920 && height == 1080 && src_w <= 2100 && src_h <= 1200;
    let uhd = (3800..=3840).contains(&width)
        && (2136..=2160).contains(&height)
        && src_w <= 4096
        && src_h <= 2304;
    let opengate = width == 2022
        && height == 1346
        && src_w == 2022
        && src_h == 1346
        && crop_x == 0
        && crop_y == 0;
    if h[2] != TARGET
        || !(fhd || uhd || opengate)
        || cfa != 0x02010100
        || (src_w | src_h | crop_x | crop_y) & 1 != 0
        || src_stride < src_w * 3 / 2
        || src_stride > 8192
        || fps_n == 0
        || frame_step == 0
    {
        return Err(Error::Unsupported("unsupported Z62 v13 header".into()));
    }
    Ok(h)
}

pub fn probe_file(input: &Path) -> Result<ProbeReport, Error> {
    let mut file = fs::File::open(input)?;
    let file_len = file.metadata()?.len() as usize;
    let header = read_header_page(&mut file, file_len)?;
    zrv_header(&header)?;
    let mut stream = StreamSummary::default();
    let frames = parse_stream(&mut file, file_len, &header, &mut stream, &mut Vec::new())?;
    let digests = probe::frame_digests(&mut file, &frames)?;
    let probe = probe::probe_frames(&digests, stream.records);
    let exposure_index = stream.exposure_index.clone();
    Ok(ProbeReport {
        input: input.display().to_string(),
        stream,
        exposure_index,
        probe,
    })
}

pub fn convert_file(
    input: &Path,
    options: &ConvertOptions,
    mut progress: impl FnMut(usize, usize),
) -> Result<ConvertReport, Error> {
    let mut file = fs::File::open(input)?;
    let file_len = file.metadata()?.len() as usize;
    let header = read_header_page(&mut file, file_len)?;
    let h = zrv_header(&header)?;
    let [src_w, src_h, src_stride, code_bits] = [h[4], h[5], h[6], h[7]];
    let [fps_n, frame_step] = [h[8], h[9]];
    let [width, height, crop_x, crop_y] = [h[11], h[12], h[13], h[14]];
    let bits = if h[15] == 0 { 12 } else { h[15] };
    let (profile_black, white) = dng_levels(options.profile.as_ref(), options.black_level, bits);
    let mut summary = StreamSummary::default();
    let mut audio_blocks = Vec::new();
    let frames = parse_stream(
        &mut file,
        file_len,
        &header,
        &mut summary,
        &mut audio_blocks,
    )?;
    let digests = probe::frame_digests(&mut file, &frames)?;
    let probe = probe::probe_frames(&digests, summary.records);
    let plan = output_frames(
        &frames,
        summary.records,
        options.dropped_frames,
        options.limit,
    );
    let total = plan.len();
    let converted_records = if options.limit.is_some_and(|limit| total == limit) {
        plan.last().map(|(ordinal, _)| *ordinal).unwrap_or(0)
    } else {
        summary.records
    };
    let converted_probe = probe::probe_frames(&digests, converted_records);
    let leading_missing_frames = frames
        .first()
        .map(|f| f.ordinal - 1)
        .unwrap_or(summary.records);
    let baseline_exposure = summary
        .exposure_index
        .as_ref()
        .map(|ei| Rational(ei.offset_thirds as i32, 3));
    let mut duplicated_frames = 0;
    let mut outputs = Vec::new();
    let mut ordinals = Vec::new();
    let mut cached_index = None;
    let mut raw = Vec::new();
    for (i, (ordinal, index)) in plan.into_iter().enumerate() {
        let f = &frames[index];
        if cached_index != Some(index) {
            let payload = f.read_payload(&mut file)?;
            raw = decode_nef(&payload, width as usize, height as usize, 512, 4)?;
            cached_index = Some(index);
        }
        duplicated_frames += usize::from(ordinal != f.ordinal);
        if raw.iter().any(|x| *x as u32 > white) {
            return Err(Error::Invalid(format!(
                "frame {} exceeds white level",
                f.ordinal
            )));
        }
        let path = options.output.with_file_name(format!(
            "{}-{:04}{}",
            options
                .output
                .file_stem()
                .and_then(|s| s.to_str())
                .unwrap_or("frame"),
            ordinal,
            options
                .output
                .extension()
                .and_then(|s| s.to_str())
                .map(|s| format!(".{s}"))
                .unwrap_or_default()
        ));
        let neutral = match f.wb {
            Some(g) => Some(wb_neutral(g, options.profile.as_ref())?),
            None => None,
        };
        let frame_rate = Rational(fps_n as i32, frame_step as i32);
        write_dng(
            &path,
            &raw,
            width as usize,
            height as usize,
            options.profile.as_ref(),
            profile_black,
            white,
            bits,
            neutral,
            baseline_exposure.clone(),
            Some(frame_rate),
            options.force,
        )?;
        outputs.push(path);
        ordinals.push(ordinal);
        progress(i + 1, total);
    }
    let wav = if let Some(p) = &options.export_wav {
        Some(export_wav_bytes(
            &mut file,
            file_len,
            p,
            options.force,
            &audio_blocks,
            summary.records,
            fps_n,
            frame_step,
        )?)
    } else {
        None
    };
    let exposure_index = summary.exposure_index.clone();
    Ok(ConvertReport {
        input: input.display().to_string(),
        input_sha256: sha256_file(input)?,
        source: [src_w, src_h, src_stride],
        code_bits,
        effective_bits: bits,
        frame: [width, height],
        crop: [crop_x, crop_y],
        fps_numerator: fps_n,
        frame_step,
        cfa: "RGGB".into(),
        dng_bits: 16,
        zrv_version: 13,
        frames: outputs.len(),
        dropped_frames: options.dropped_frames,
        duplicated_frames,
        leading_missing_frames,
        ordinals,
        color_matrix: options
            .profile
            .as_ref()
            .and_then(|p| p.name.clone())
            .unwrap_or_else(|| "identity (not calibrated)".into()),
        black_level: profile_black,
        white_level: white,
        output_sha256: outputs
            .iter()
            .map(|p| sha256_hex(&fs::read(p).unwrap_or_default()))
            .collect(),
        outputs: outputs.iter().map(|p| p.display().to_string()).collect(),
        exposure_index,
        stream: summary,
        probe,
        converted_probe,
        wav,
    })
}

fn export_wav_bytes(
    file: &mut fs::File,
    file_len: usize,
    path: &Path,
    force: bool,
    audio: &[AudioBlock],
    records: u32,
    fps_n: u32,
    fps_d: u32,
) -> Result<WavReport, Error> {
    if path.exists() && !force {
        return Err(Error::Invalid(format!(
            "{} exists; use force",
            path.display()
        )));
    }
    if audio.is_empty() {
        return Err(Error::Invalid(
            "ZRV contains no complete PCM payloads".into(),
        ));
    }
    let duration = records as u64 * 48000 * fps_d as u64 / fps_n as u64;
    if duration * 4 + 36 >= u32::MAX as u64 {
        return Err(Error::Invalid("audio exceeds WAV size limit".into()));
    }
    let bytes = duration * 4;
    let mut out = fs::File::create(path)?;
    out.write_all(b"RIFF")?;
    out.write_all(&(36 + bytes as u32).to_le_bytes())?;
    out.write_all(b"WAVEfmt ")?;
    out.write_all(&16u32.to_le_bytes())?;
    out.write_all(&1u16.to_le_bytes())?;
    out.write_all(&2u16.to_le_bytes())?;
    out.write_all(&48000u32.to_le_bytes())?;
    out.write_all(&192000u32.to_le_bytes())?;
    out.write_all(&4u16.to_le_bytes())?;
    out.write_all(&16u16.to_le_bytes())?;
    out.write_all(b"data")?;
    out.write_all(&(bytes as u32).to_le_bytes())?;
    let mut position = 0u64;
    for block in audio {
        let silence = block.lead as u64 * 4;
        if silence > position {
            write_silence(&mut out, silence - position)?;
            position = silence;
        }
        let pcm_bytes = block.samples as usize * 4;
        block
            .offset
            .checked_add(pcm_bytes)
            .filter(|end| *end <= file_len)
            .ok_or_else(|| Error::Invalid("truncated PCM data".into()))?;
        let mut pcm = vec![0u8; pcm_bytes];
        read_at(file, block.offset, &mut pcm)?;
        out.write_all(&pcm)?;
        position += block.samples as u64 * 4;
        let target = (block.lead as u64 + block.duration) * 4;
        if target > position {
            write_silence(&mut out, target - position)?;
            position = target;
        }
    }
    if bytes > position {
        write_silence(&mut out, bytes - position)?;
    }
    Ok(WavReport {
        output: path.display().to_string(),
        sample_frames: duration,
    })
}
fn write_silence(out: &mut fs::File, mut bytes: u64) -> Result<(), Error> {
    let zeros = [0u8; 65536];
    while bytes > 0 {
        let n = bytes.min(zeros.len() as u64) as usize;
        out.write_all(&zeros[..n])?;
        bytes -= n as u64;
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    fn encode_f0(raw: &[u16], width: usize, height: usize, seed: i32) -> Vec<u8> {
        let mut bits = Vec::new();
        let mut vertical = [[seed; 2]; 2];
        for y in 0..height {
            let mut horizontal = [0i32; 2];
            for x in 0..width {
                let value = raw[y * width + x] as i32;
                let predictor = if x < 2 {
                    vertical[y & 1][x]
                } else {
                    horizontal[x & 1]
                };
                let diff = value - predictor;
                let category = if diff > 0 {
                    32 - diff.leading_zeros()
                } else if diff < 0 {
                    32 - (-diff).leading_zeros()
                } else {
                    0
                } as usize;
                let payload = if diff < 0 {
                    diff + ((1i32 << category) - 1)
                } else {
                    diff
                } as u32;
                let code = NEF12_CODES[category] >> (14 - NEF12_LENGTHS[category]);
                for i in (0..NEF12_LENGTHS[category]).rev() {
                    bits.push(((code >> i) & 1) as u8);
                }
                for i in (0..category).rev() {
                    bits.push(((payload >> i) & 1) as u8);
                }
                if x < 2 {
                    vertical[y & 1][x] = value;
                }
                horizontal[x & 1] = value;
            }
        }
        while bits.len() % 8 != 0 {
            bits.push(0);
        }
        bits.chunks(8)
            .map(|chunk| chunk.iter().fold(0u8, |v, b| (v << 1) | *b))
            .collect()
    }

    #[test]
    fn opengate_header_is_supported() {
        let mut data = vec![0u8; PAGE];
        let header = [
            ZRV_MAGIC, 13, TARGET, 64, 2022, 1346, 3040, 12, 24, 1, 0x02010100, 2022, 1346, 0, 0,
            12,
        ];
        for (i, value) in header.iter().enumerate() {
            data[i * 4..i * 4 + 4].copy_from_slice(&value.to_le_bytes());
        }
        assert_eq!(zrv_header(&data).unwrap()[11], 2022);
    }

    #[test]
    fn dropped_frame_conversion() {
        let dir = std::env::temp_dir().join(format!("zrv-gap-{}", std::process::id()));
        fs::create_dir_all(&dir).unwrap();
        let mut data = vec![0u8; PAGE];
        let header = [
            ZRV_MAGIC, 13, TARGET, 64, 1920, 1080, 2880, 12, 24, 1, 0x02010100, 1920, 1080, 0, 0,
            12,
        ];
        for (i, value) in header.iter().enumerate() {
            data[i * 4..i * 4 + 4].copy_from_slice(&value.to_le_bytes());
        }
        let mut block = |words: [u32; 16], payload: &[u8], padded: bool| {
            let start = data.len();
            for value in words {
                data.extend_from_slice(&value.to_le_bytes());
            }
            data.extend_from_slice(payload);
            if padded {
                data.resize(start + align_page(64 + payload.len()), 0);
            }
        };
        for ordinal in 1..=5 {
            let payload = if ordinal == 2 || ordinal == 4 {
                encode_f0(&vec![512 + ordinal as u16; 1920 * 1080], 1920, 1080, 512)
            } else {
                Vec::new()
            };
            let mut words = [0; 16];
            words[0] = FRAME_MAGIC;
            words[1] = 64;
            words[2] = payload.len() as u32;
            words[3] = ordinal;
            words[15] = if payload.is_empty() { 3 } else { 1 };
            block(words, &payload, true);
        }
        let mut audio = [0; 16];
        audio[0] = AUDIO_MAGIC;
        audio[1] = 64;
        audio[2] = PAGE as u32;
        audio[4] = 5;
        audio[7] = 1;
        audio[8] = 48000;
        audio[9] = 2;
        audio[10] = 16;
        let mut timing = vec![0u8; 60];
        for i in 0..5 {
            timing[i * 12 + 8..i * 12 + 12].copy_from_slice(&1u32.to_le_bytes());
        }
        block(audio, &timing, true);
        let mut footer = [0; 16];
        footer[0] = END_MAGIC;
        footer[1] = 64;
        footer[2] = 1;
        footer[3] = 5;
        footer[4] = 5;
        block(footer, &[], false);
        let input = dir.join("input.zrv");
        fs::write(&input, data).unwrap();
        let mut options = ConvertOptions {
            output: dir.join("frame.dng"),
            profile: None,
            black_level: None,
            limit: None,
            force: false,
            export_wav: Some(dir.join("audio.wav")),
            dropped_frames: DroppedFrameMode::default(),
        };
        let report = convert_file(&input, &options, |_, _| {}).unwrap();
        assert_eq!(report.ordinals, vec![2, 3, 4, 5]);
        assert_eq!(report.duplicated_frames, 2);
        assert_eq!(report.leading_missing_frames, 1);
        assert_eq!(report.output_sha256[0], report.output_sha256[1]);
        assert_eq!(report.output_sha256[2], report.output_sha256[3]);
        assert_ne!(report.output_sha256[0], report.output_sha256[2]);
        assert_eq!(report.wav.unwrap().sample_frames, 10000);
        options.output = dir.join("skip.dng");
        options.export_wav = None;
        options.dropped_frames = DroppedFrameMode::Skip;
        assert_eq!(
            convert_file(&input, &options, |_, _| {}).unwrap().ordinals,
            vec![2, 4]
        );
        options.output = dir.join("limit.dng");
        options.limit = Some(2);
        options.dropped_frames = DroppedFrameMode::default();
        assert_eq!(
            convert_file(&input, &options, |_, _| {}).unwrap().ordinals,
            vec![2, 3]
        );
        fs::remove_dir_all(dir).unwrap();
    }

    #[test]
    fn f0_round_trip() {
        let width = 16;
        let height = 16;
        let mut raw = vec![0u16; width * height];
        for y in 0..height {
            for x in 0..width {
                raw[y * width + x] = (((x * 43 + y * 71 + x * y * 3) % 1024) + 1) as u16;
            }
        }
        let stream = encode_f0(&raw, width, height, 512);
        assert_eq!(decode_nef(&stream, width, height, 512, 4).unwrap(), raw);
    }

    #[test]
    fn dng_has_correct_rggb_levels_and_pixels() {
        let temp = std::env::temp_dir().join(format!("zrv-converter-{}.dng", std::process::id()));
        let _ = fs::remove_file(&temp);
        let pixels = vec![1u16, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16];
        write_dng(&temp, &pixels, 4, 4, None, Some(15), 1023, 10, None, Some(Rational(6, 3)), Some(Rational(30000, 1001)), false).unwrap();
        let data = fs::read(&temp).unwrap();
        let ifd = u32::from_le_bytes(data[4..8].try_into().unwrap()) as usize;
        let count = u16::from_le_bytes(data[ifd..ifd + 2].try_into().unwrap()) as usize;
        let mut tags = std::collections::HashMap::new();
        for i in 0..count {
            let p = ifd + 2 + i * 12;
            let tag = u16::from_le_bytes(data[p..p + 2].try_into().unwrap());
            let kind = u16::from_le_bytes(data[p + 2..p + 4].try_into().unwrap());
            let n = u32::from_le_bytes(data[p + 4..p + 8].try_into().unwrap());
            let v = u32::from_le_bytes(data[p + 8..p + 12].try_into().unwrap());
            tags.insert(tag, (kind, n, v, p));
        }
        assert_eq!(tags[&50717].2, 1023);
        assert_eq!(tags[&50714].2, 15);
        let baseline = tags[&50730];
        assert_eq!((baseline.0, baseline.1), (10, 1));
        let numerator = i32::from_le_bytes(data[baseline.2 as usize..baseline.2 as usize + 4].try_into().unwrap());
        let denominator = i32::from_le_bytes(data[baseline.2 as usize + 4..baseline.2 as usize + 8].try_into().unwrap());
        assert_eq!((numerator, denominator), (6, 3));
        assert!(!tags.contains_key(&50830) && !tags.contains_key(&50831));
        assert_eq!(tags[&50719].0, 4);
        assert_eq!(tags[&50719].1, 2);
        let origin_offset = tags[&50719].2 as usize;
        assert_eq!(
            (
                u32::from_le_bytes(data[origin_offset..origin_offset + 4].try_into().unwrap()),
                u32::from_le_bytes(data[origin_offset + 4..origin_offset + 8].try_into().unwrap())
            ),
            (0, 0)
        );
        let crop_offset = tags[&50720].2 as usize;
        assert_eq!(
            (
                u32::from_le_bytes(data[crop_offset..crop_offset + 4].try_into().unwrap()),
                u32::from_le_bytes(data[crop_offset + 4..crop_offset + 8].try_into().unwrap())
            ),
            (4, 4)
        );
        let scale_offset = tags[&50718].2 as usize;
        assert_eq!(
            (
                u32::from_le_bytes(data[scale_offset..scale_offset + 4].try_into().unwrap()),
                u32::from_le_bytes(data[scale_offset + 4..scale_offset + 8].try_into().unwrap()),
                u32::from_le_bytes(data[scale_offset + 8..scale_offset + 12].try_into().unwrap()),
                u32::from_le_bytes(data[scale_offset + 12..scale_offset + 16].try_into().unwrap())
            ),
            (1, 1, 1, 1)
        );
        let fps = tags[&51044];
        assert_eq!((fps.0, fps.1), (10, 1));
        let fps_offset = fps.2 as usize;
        assert_eq!(
            (
                i32::from_le_bytes(data[fps_offset..fps_offset + 4].try_into().unwrap()),
                i32::from_le_bytes(data[fps_offset + 4..fps_offset + 8].try_into().unwrap())
            ),
            (30000, 1001)
        );
        let off = tags[&273].2 as usize;
        assert_eq!(
            u16::from_le_bytes(data[off..off + 2].try_into().unwrap()),
            1
        );
        assert!(data.windows(4).any(|v| v == [0, 1, 1, 2]));
        fs::remove_file(temp).unwrap();
    }

    #[test]
    fn parses_exposure_index_metadata() {
        let write_ei = |data: &mut [u8], record: [u32; 6]| {
            for (i, value) in record.iter().enumerate() {
                data[EI_HEADER_WORD * 4 + i * 4..EI_HEADER_WORD * 4 + i * 4 + 4]
                    .copy_from_slice(&value.to_le_bytes());
            }
        };
        let mut data = vec![0u8; PAGE];
        assert!(read_exposure_index(&data).unwrap().is_none());
        write_ei(&mut data, [EI_MAGIC, EI_VERSION, 400, 100, 6, 16384]);
        assert_eq!(
            read_exposure_index(&data).unwrap(),
            Some(ExposureIndex {
                ei: 400,
                base_iso: 100,
                offset_thirds: 6,
                exposure_offset_ev: 2.0,
                preview_gain_q12: 16384,
            })
        );
        write_ei(&mut data, [EI_MAGIC, EI_VERSION, 1600, 800, 3, 8192]);
        let parsed = read_exposure_index(&data).unwrap().unwrap();
        assert_eq!((parsed.ei, parsed.base_iso, parsed.offset_thirds), (1600, 800, 3));
        write_ei(&mut data, [EI_MAGIC, EI_VERSION, 1600, 100, 3, 8192]);
        assert!(read_exposure_index(&data).is_err());
    }

    #[test]
    fn liveview_white_balance_is_scaled_to_reference() {
        let profile = ColorProfile::liveview_default().unwrap();
        let neutral = wb_neutral([832, 512, 512, 832], Some(&profile)).unwrap();
        assert!((neutral[0].0 as f64 / neutral[0].1 as f64 - 0.618).abs() < 0.001);
        assert_eq!((neutral[1].0, neutral[1].1), (1, 1));
    }
}
