"""Decode Nikon 14-bit lossless-compressed NEF strips through a small C helper."""
import ctypes
import hashlib
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np


def _library():
    source = Path(__file__).with_name("nef_lossless.c")
    digest = hashlib.sha256(source.read_bytes()).hexdigest()[:16]
    suffix = ".dylib" if sys.platform == "darwin" else ".so"
    target = Path(tempfile.gettempdir()) / f"z62_nef_lossless_{digest}{suffix}"
    if not target.exists():
        command = ["cc", "-O3", "-shared", "-fPIC", "-o", str(target), str(source)]
        subprocess.run(command, check=True)
    library = ctypes.CDLL(str(target))
    library.z62_decode_nef_lossless.argtypes = [
        ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p,
        ctypes.c_uint, ctypes.c_uint, ctypes.POINTER(ctypes.c_uint16),
    ]
    library.z62_decode_nef_lossless.restype = ctypes.c_int
    return library


def decode_lossless(stream, width, height, seeds):
    """Decode one strip into a (height, width) uint16 array."""
    if len(seeds) != 4 or any(not 0 <= int(value) < 16384 for value in seeds):
        raise ValueError("invalid lossless predictor seeds")
    source = np.ascontiguousarray(np.frombuffer(stream, dtype=np.uint8))
    output = np.empty((height, width), dtype=np.uint16)
    seed_array = (ctypes.c_uint16 * 4)(*(int(value) for value in seeds))
    status = _library().z62_decode_nef_lossless(
        source.ctypes.data_as(ctypes.c_void_p), source.size,
        output.ctypes.data_as(ctypes.c_void_p), width, height, seed_array,
    )
    if status:
        messages = {
            1: "invalid arguments",
            2: "truncated lossless stream",
            3: "invalid Huffman code",
            4: "decoded sample outside 14-bit range",
        }
        raise ValueError(f"lossless decode failed: {messages.get(status, status)}")
    return output


def parse_predictor(raw):
    """Return the four 2x2 phase seeds from MakerNote tag 0x96."""
    if len(raw) < 10 or raw[:2] != b"\x46\x30":
        raise ValueError("unsupported MakerNote predictor block")
    return tuple(int.from_bytes(raw[2 + 2 * i:4 + 2 * i], "little") for i in range(4))
