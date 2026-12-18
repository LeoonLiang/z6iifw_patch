use crate::{exposure_index_summary, Error, ExposureIndex, Frame, StreamSummary};
use serde::Serialize;
use sha2::{Digest, Sha256};
use std::{
    collections::{BTreeMap, HashMap},
    fs::File,
};

#[derive(Clone, Debug, Serialize)]
pub struct ProbeReport {
    pub input: String,
    pub stream: StreamSummary,
    pub exposure_index: Option<ExposureIndex>,
    pub probe: FrameProbe,
}

impl ProbeReport {
    pub fn completion_summary(&self) -> String {
        let probe = &self.probe;
        format!(
            "分析完成: 时间轴 {} 帧，有效 {} 帧\n\
             丢帧 {} / {}（{:.2}%）\n\
             不同 RAW 数据 {} 份，重复 {} 帧（相邻重复 {} 帧）\n\
             重复数据不等同于已确认丢帧。\n{}",
            probe.records,
            probe.valid_frames,
            probe.missing_frames,
            probe.records,
            probe.missing_percent,
            probe.distinct_payloads,
            probe.repeated_frames,
            probe.contiguous_repeated_frames,
            exposure_index_summary(self.exposure_index.as_ref()),
        )
    }
}

#[derive(Clone, Debug, Default, Serialize)]
pub struct FrameProbe {
    pub records: u32,
    pub valid_frames: usize,
    pub missing_frames: u32,
    pub missing_percent: f64,
    pub missing_ordinals: Vec<u32>,
    pub distinct_payloads: usize,
    pub repeated_frames: usize,
    pub contiguous_repeated_frames: usize,
    pub repeated_payload_intervals: BTreeMap<u32, usize>,
    pub repeated_payload_groups: Vec<Vec<u32>>,
    pub contiguous_run_lengths: BTreeMap<usize, usize>,
    pub repeated_runs: Vec<Vec<u32>>,
}

pub(super) fn frame_digests(
    file: &mut File,
    frames: &[Frame],
) -> Result<Vec<(u32, [u8; 32])>, Error> {
    let mut buf = vec![0u8; 64 * 1024];
    let mut digests = Vec::with_capacity(frames.len());
    for frame in frames {
        let mut hasher = Sha256::new();
        let mut offset = frame.offset;
        let mut remaining = frame.length;
        while remaining > 0 {
            let n = remaining.min(buf.len());
            crate::read_at(file, offset, &mut buf[..n])?;
            hasher.update(&buf[..n]);
            offset += n;
            remaining -= n;
        }
        digests.push((frame.ordinal, hasher.finalize().into()));
    }
    Ok(digests)
}

pub(super) fn probe_frames(frames: &[(u32, [u8; 32])], records: u32) -> FrameProbe {
    let mut probe = FrameProbe {
        records,
        ..FrameProbe::default()
    };
    let mut occurrences = Vec::<Vec<u32>>::new();
    let mut groups = HashMap::new();
    let mut runs = Vec::<Vec<u32>>::new();
    let mut previous = None;
    for &(ordinal, digest) in frames.iter().take_while(|(ordinal, _)| *ordinal <= records) {
        probe.valid_frames += 1;
        let index = *groups.entry(digest).or_insert_with(|| {
            occurrences.push(Vec::new());
            occurrences.len() - 1
        });
        occurrences[index].push(ordinal);
        if previous == Some((ordinal - 1, digest)) {
            runs.last_mut().unwrap().push(ordinal);
        } else {
            runs.push(vec![ordinal]);
        }
        previous = Some((ordinal, digest));
    }
    let mut valid = frames.iter().map(|(ordinal, _)| *ordinal).peekable();
    for ordinal in 1..=records {
        if valid.peek() == Some(&ordinal) {
            valid.next();
        } else {
            probe.missing_ordinals.push(ordinal);
        }
    }
    probe.missing_frames = probe.missing_ordinals.len() as u32;
    if records != 0 {
        probe.missing_percent = 100.0 * probe.missing_frames as f64 / records as f64;
    }
    probe.distinct_payloads = occurrences.len();
    probe.repeated_frames = probe.valid_frames - probe.distinct_payloads;
    for group in occurrences {
        if group.len() > 1 {
            for pair in group.windows(2) {
                *probe
                    .repeated_payload_intervals
                    .entry(pair[1] - pair[0])
                    .or_default() += 1;
            }
            probe.repeated_payload_groups.push(group);
        }
    }
    for run in runs {
        *probe.contiguous_run_lengths.entry(run.len()).or_default() += 1;
        probe.contiguous_repeated_frames += run.len() - 1;
        if run.len() > 1 {
            probe.repeated_runs.push(run);
        }
    }
    probe
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn repeats_match_reference_and_stop_at_missing_ordinals() {
        let frames = vec![
            (2, [1; 32]),
            (3, [1; 32]),
            (4, [1; 32]),
            (6, [1; 32]),
            (7, [2; 32]),
            (8, [2; 32]),
            (9, [1; 32]),
        ];
        let probe = probe_frames(&frames, 10);
        assert_eq!(probe.records, 10);
        assert_eq!(probe.valid_frames, 7);
        assert_eq!(probe.missing_frames, 3);
        assert_eq!(probe.missing_percent, 30.0);
        assert_eq!(probe.missing_ordinals, vec![1, 5, 10]);
        assert_eq!(probe.distinct_payloads, 2);
        assert_eq!(probe.repeated_frames, 5);
        assert_eq!(probe.contiguous_repeated_frames, 3);
        assert_eq!(
            probe.repeated_payload_groups,
            vec![vec![2, 3, 4, 6, 9], vec![7, 8]]
        );
        assert_eq!(
            probe.repeated_payload_intervals,
            BTreeMap::from([(1, 3), (2, 1), (3, 1)])
        );
        assert_eq!(
            probe.contiguous_run_lengths,
            BTreeMap::from([(1, 2), (2, 1), (3, 1)])
        );
        assert_eq!(probe.repeated_runs, vec![vec![2, 3, 4], vec![7, 8]]);

        let limited = probe_frames(&frames, 5);
        assert_eq!(limited.valid_frames, 3);
        assert_eq!(limited.missing_ordinals, vec![1, 5]);
        assert_eq!(limited.distinct_payloads, 1);
        assert_eq!(limited.repeated_frames, 2);
        assert_eq!(limited.repeated_runs, vec![vec![2, 3, 4]]);
    }

    #[test]
    fn empty_and_all_missing_streams_have_finite_statistics() {
        let empty = probe_frames(&[], 0);
        assert_eq!(empty.missing_percent, 0.0);
        assert_eq!(empty.valid_frames, 0);
        assert_eq!(empty.repeated_frames, 0);
        assert!(empty.contiguous_run_lengths.is_empty());
        let missing = probe_frames(&[], 3);
        assert_eq!(missing.missing_percent, 100.0);
        assert_eq!(missing.missing_ordinals, vec![1, 2, 3]);
        assert_eq!(missing.distinct_payloads, 0);
        assert!(missing.repeated_runs.is_empty());
    }
}
