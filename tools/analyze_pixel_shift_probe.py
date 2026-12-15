#!/usr/bin/env python3
"""Parse pixel-shift BodyVR/profile probe reports written as PSPxxx.BIN."""
import argparse
import struct
from pathlib import Path

MAGIC = 0x31505350
VERSION = 1
HEADER = 188
SAMPLE = 280
PROPERTIES = 13
PROPERTY_NAMES = {
    0x056d: "VR_MODE",
    0x1698: "VR_EFFECTIVE",
    0x057a: "SILENT",
    0x0506: "RAW_COMPRESSION",
    0x0507: "RAW_DEPTH",
    0x0008: "SELF_TIMER",
    0x0209: "RELEASE_MODE",
    0x020a: "CONTINUOUS_MODE",
    0x056f: "BRACKETING_TYPE",
    0x0570: "BRACKETING_COUNT",
    0x057d: "BRACKETING_PROGRAM",
    0x168c: "MODE_A",
    0x112c: "MODE_B",
}


def signed16(value):
    return value - 0x10000 if value & 0x8000 else value


def parse(data):
    if len(data) < HEADER:
        raise ValueError("file too short for header")
    (magic, version, size, sample_count, interval,
     vr_ready, vr_status, vr_factory, vr_read_only, vr_count,
     *rest) = struct.unpack_from("<10I", data, 0)
    if magic != MAGIC or version != VERSION:
        raise ValueError(f"unexpected magic/version: {magic:#x}/{version}")
    base_size = HEADER + sample_count * SAMPLE
    if size != len(data) or len(data) < base_size or (len(data) not in (base_size, base_size + 16, base_size + 32, base_size + 32 + 256)):
        raise ValueError(f"size mismatch: header={size} base={base_size} file={len(data)}")
    choices = list(struct.unpack_from("<4I", data, 40))
    write_result, close_result, volume, file_index = struct.unpack_from("<4I", data, 56)
    property_ids = list(struct.unpack_from(f"<{PROPERTIES}I", data, 72))
    addresses = list(struct.unpack_from("<12I", data, 124))
    reserved = list(struct.unpack_from("<4I", data, 172))
    has_move_status = len(data) >= base_size + 16
    if len(data) >= base_size + 32:
        has_move_status = True
        move_status = list(struct.unpack_from("<8I", data, base_size))
    elif has_move_status:
        move_status = list(struct.unpack_from("<4I", data, base_size)) + [0, 0, 0, 0]
    else:
        move_status = [0] * 8
    sequence_offset = base_size + 32
    has_sequence = len(data) >= sequence_offset + 256
    sequence_data = list(struct.unpack_from("<64I", data, sequence_offset)) if has_sequence else []
    samples = []
    for index in range(sample_count):
        offset = HEADER + index * SAMPLE
        (tick, status, d2_cache) = struct.unpack_from("<3I", data, offset)
        vr_state = list(struct.unpack_from("<8I", data, offset + 12))
        vr_queue = list(struct.unpack_from("<6I", data, offset + 44))
        vr_misc = list(struct.unpack_from("<8I", data, offset + 68))
        telemetry = data[offset + 100:offset + 100 + 0x2a]
        prop_offset = offset + 144
        values = [list(struct.unpack_from("<2I", data, prop_offset + 8 * i))
                  for i in range(PROPERTIES)]
        d2_settings = list(struct.unpack_from("<4I", data, offset + 248))
        d2_cache_words = list(struct.unpack_from("<4I", data, offset + 264))
        target = tuple(signed16(struct.unpack_from("<H", telemetry, 2 * i)[0]) for i in range(3))
        measured = tuple(signed16(struct.unpack_from("<H", telemetry, 0x24 + 2 * i)[0]) for i in range(3))
        samples.append(dict(
            index=index, tick=tick, vr_status=status, d2_cache=d2_cache,
            vr_state=vr_state, vr_queue=vr_queue, vr_misc=vr_misc,
            telemetry=telemetry, property_values=values,
            d2_settings=d2_settings, d2_cache_words=d2_cache_words,
            report=telemetry[0x22], target=target, measured=measured,
        ))
    return {
        "sample_count": sample_count, "sample_interval_ms": interval,
        "vr_queue_ready": vr_ready, "vr_choices": (vr_status, vr_factory, vr_read_only, vr_count, choices),
        "write_result": write_result, "close_result": close_result,
        "volume": chr(volume) if 32 <= volume < 127 else volume, "file_index": file_index,
        "property_ids": property_ids, "addresses": addresses,
        "reserved": reserved, "has_move_status": has_move_status,
        "move_status": move_status, "has_sequence": has_sequence,
        "sequence_data": sequence_data, "samples": samples,
    }


def print_report(report):
    print(f"samples={report['sample_count']} interval_ms={report['sample_interval_ms']} "
          f"vr_queue_ready={report['vr_queue_ready']}")
    status, factory, read_only, count, choices = report["vr_choices"]
    print(f"vr_choices status={status} factory={factory} read_only={read_only} count={count} values={choices}")
    print("volumes:", report["volume"], "file_index:", report["file_index"])
    names = [PROPERTY_NAMES.get(value, f"0x{value:04x}") for value in report["property_ids"]]
    print("addresses:", " ".join(f"0x{value:08x}" for value in report["addresses"]))
    print("saved_vr_context state28=%#x command78=%#x write_context8=%#x restore=%d" %
          tuple(report["reserved"]))
    if report["has_move_status"]:
        move = report["move_status"]
        print("move_status=" + " ".join(f"{value:#x}" for value in move))
    if report["has_sequence"]:
        seq = report["sequence_data"]
        print("sequence_status release=%s callbacks=%s move=%s settle=%s events=%s" % (
            [hex(x) for x in seq[0:4]], [hex(x) for x in seq[4:8]],
            [hex(x) for x in seq[8:12]], [hex(x) for x in seq[12:16]],
            [hex(x) for x in seq[16:20]]))
        print("sequence_extra baseline_read=%#x center_cmd=%#x d2_restore=%#x "
              "post_d2_read=%#x post_d2_report=%#x settings_set=%#x settings_restore=%#x" %
              tuple(seq[24:31]))
        if any(seq[31:57]):
            print("sequence_center_cmd cmd=%#x settle=%#x" % (seq[31], seq[32]))
            for shot in range(4):
                post_status = seq[53 + shot]
                post_report = seq[33 + shot]
                target_x = signed16(seq[37 + shot] & 0xffff)
                measured_x = signed16(seq[41 + shot] & 0xffff)
                target_y = signed16(seq[45 + shot] & 0xffff)
                measured_y = signed16(seq[49 + shot] & 0xffff)
                print(f"sequence_post_capture[{shot}] status={post_status:#x} report={post_report:#x} "
                      f"target=({target_x}, {target_y}) measured=({measured_x}, {measured_y})")
    previous = None
    for sample in report["samples"]:
        props = tuple(tuple(pair) for pair in sample["property_values"])
        if props != previous:
            text = " ".join(
                f"{name}={pair[0]}/{pair[1]}" for name, pair in zip(names, props)
            )
            print(f"props @{sample['index']}: {text}")
            previous = props
    for sample in report["samples"]:
        if sample["vr_status"] == 0:
            state = f"target={sample['target']} measured={sample['measured']} report={sample['report']:#x}"
        else:
            state = f"telemetry={sample['telemetry'].hex()}"
        print(f"[{sample['index']:02d}] tick={sample['tick']} vr=0x{sample['vr_status']:x} "
              f"d2=0x{sample['d2_cache']:x} {state} "
              f"misc={[hex(x) for x in sample['vr_misc']]}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=Path)
    args = parser.parse_args()
    report = parse(args.report.read_bytes())
    print_report(report)


if __name__ == "__main__":
    main()
