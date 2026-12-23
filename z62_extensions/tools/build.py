#!/usr/bin/env python3
"""Build one Z6II SD module with a selectable feature configuration."""
import argparse
import hashlib
import json
from pathlib import Path

from module import build as build_native

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'plugins/extensions.c'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--portrait', action='store_true',
                        help='rotate the LCD shooting and supported menu UI')
    parser.add_argument('--portrait-no-hooks', action='store_true',
                        help='load the portrait code but do not install its graphics/navigation hooks (diagnostic)')
    parser.add_argument('--portrait-draw-hook', action='store_true',
                        help='install only the portrait draw hook; skip navigation, touch and menu hooks (diagnostic)')
    parser.add_argument('--portrait-nav-hook', action='store_true',
                        help='install draw and navigation hooks only (diagnostic)')
    parser.add_argument('--portrait-touch-hook', action='store_true',
                        help='install draw, navigation and touch hooks only (diagnostic)')
    parser.add_argument('--portrait-live-hook', action='store_true',
                        help='install draw, navigation and LIVE_UPDATE hooks only (diagnostic)')
    parser.add_argument('--portrait-live-probe-hook', action='store_true',
                        help='install draw, navigation and a pass-through LIVE_UPDATE probe without UI work (diagnostic)')
    parser.add_argument('--portrait-live-invalidate-probe-hook', action='store_true',
                        help='add one GUI invalidation on output/orientation changes to the pass-through LIVE_UPDATE probe (diagnostic)')
    parser.add_argument('--portrait-touch-slot-hook', action='store_true',
                        help='install draw, navigation and TOUCH_SLOT hooks only (diagnostic)')
    parser.add_argument('--portrait-page-hook', action='store_true',
                        help='install draw, navigation, TOUCH_SLOT and shooting-page key hooks only (diagnostic)')
    parser.add_argument('--portrait-menu-refresh-hook', action='store_true',
                        help='install draw, navigation, touch and menu orientation refresh hooks; excludes LIVE_UPDATE (diagnostic)')
    parser.add_argument('--evf', action='store_true',
                        help='enable the experimental EVF portrait path; implies --portrait')
    parser.add_argument('--movie', action='store_true',
                        help='enable the experimental normal-movie duration extension')
    parser.add_argument('--video-rotation', action='store_true',
                        help='write the latched camera orientation into MOV/MP4 track metadata')
    parser.add_argument('--waveform', action='store_true',
                        help='photo and movie LCD histogram/waveform menu toggle and video framing guide (1:1, 4:3, 2:1, 2.35:1, 3:1)')
    parser.add_argument('--raw12-video', action='store_true',
                        help='continuous RAW video: async NEF encode to ZRV v13 with audio and ten-slot cropped preview capture')
    parser.add_argument('--raw12-video-write-chunk', type=int, choices=(1048576, 2097152, 4194304), default=2097152,
                        help='maximum bytes per RAW-video file write call (default: 2097152)')
    parser.add_argument('--raw12-video-mxic-test', action='store_true',
                        help='record MXIC snapshots with each RAW-video card-write timing')
    parser.add_argument('--raw12-video-hplus-table', action='store_true',
                        help='read-only snapshot of candidate H+ mode-table index 1 and its pointed config block; does not apply MXIC settings')
    parser.add_argument('--raw12-video-source-trace', action='store_true',
                        help='write the in-memory RAW source timing and sample trace to a separate RST file')
    parser.add_argument('--raw12-video-write-bench', action='store_true',
                        help='after closing each ZRV, benchmark 256 KiB and 2 MiB card writes and store results only in RST')
    parser.add_argument('--raw12-video-direct-write', action='store_true',
                        help='write ZRV via direct locked file API 0x104739c9 instead of file service 0x105c17e5')
    parser.add_argument('--raw12-video-coalesce-gaps', action='store_true',
                        help='prepend missing-frame gap pages into the next frame write so gaps and frame share one file-service call')
    parser.add_argument('--raw12-video-10bit', action='store_true',
                        help='TEST: right-shift RAW video samples to 10 bits with fast byte masking before NEF compression')
    parser.add_argument('--raw12-video-mxic-window', action='store_true',
                        help='TEST: Z7II-style clear/restore of 0x20012618 around NVMe submits during RAW-video writes')
    parser.add_argument('--raw12-video-class-pool', dest='raw12_video_class_pool',
                        action='store_true', default=True,
                        help='allocate RAW input/output slots from native class pools with generic-pool fallback (default)')
    parser.add_argument('--raw12-video-generic-pool', dest='raw12_video_class_pool',
                        action='store_false',
                        help='allocate RAW input/output slots from the generic pool instead of native class pools')
    parser.add_argument('--raw12-video-large-slots', dest='raw12_video_large_slots',
                        action='store_true', default=True,
                        help='carve UHD input/output slots from large native class-pool arenas (default)')
    parser.add_argument('--raw12-video-no-large-slots', dest='raw12_video_large_slots',
                        action='store_false',
                        help='disable large-slot arena carving for UHD RAW video')
    parser.add_argument('--raw12-video-hash-accept', dest='raw12_video_hash_accept',
                        action='store_true', default=True,
                        help='accept RAW frames whose source/copy sample hash differs when source_valid/source_unchanged pass (default; diagnostics still recorded)')
    parser.add_argument('--raw12-video-hash-strict', dest='raw12_video_hash_accept',
                        action='store_false',
                        help='drop RAW frames on source/copy sample hash mismatch (old strict behavior)')
    parser.add_argument('--raw12-video-no-preview-ring', action='store_true',
                        help='TEST: disable preview-ring gating/capture (QEMU full-system allocation tests only)')
    parser.add_argument('--raw12-video-standby-test', action='store_true',
                        help='TEST: start a 3 s RAW clip in movie standby without pressing REC')
    parser.add_argument('--raw12-standby-probe', action='store_true',
                        help='read-only 20 s probe of MIPU notifications/geometry/preview ring to SBPxxx.BIN')
    parser.add_argument('--raw12-hook-priority', type=int, default=0,
                        help='override RAW worker task priority (0 keeps template priority)')
    parser.add_argument('--raw12-hook-core', type=int, choices=(1, 2), default=1,
                        help='RAW capture worker task core mask (default 1)')
    parser.add_argument('--raw12-video-wide-dma', action='store_true',
                        help='use wide contiguous pixel-spans for the RAW raster copy with validation and safe fallback')
    parser.add_argument('--raw12-video-advance2', action='store_true',
                        help='accept RAW frames when the preview frontend advances up to two slots during capture if the source samples stay unchanged')
    parser.add_argument('--raw12-video-pool-probe', action='store_true',
                        help='diagnostic: in 3840x2160 video mode write P4Kxxx.BIN with generic/class pool availability and do not record')
    parser.add_argument('--opengate', action='store_true',
                        help='experimental OpenGate 1080p24 RAW menu option: patch stock 3x3 readout to 2022x1346 (requires --raw12-video)')
    parser.add_argument('--opengate-mov', action='store_true',
                        help='experimental OpenGate MOV path: patch stock AVC/pool/codec geometry for 2016x1344 H.264 (requires --opengate)')
    parser.add_argument('--raw12-card-priority', type=int, default=0,
                        help='override RAW card writer task priority (0 keeps template priority)')
    parser.add_argument('--raw12-card-core', type=int, choices=(1, 2), default=1,
                        help='RAW card writer task core mask (default 1)')
    parser.add_argument('--raw12-video-queue-trace', action='store_true',
                        help='record ready/writing slot counts immediately before and after every ZRV frame write')
    parser.add_argument('--nef-dump', action='store_true',
                        help='dump the original NEF job presets and codec tables after a still capture')
    parser.add_argument('--write-bench', action='store_true',
                        help='compare 256 KiB, 1 MiB and 4 MiB writes with volume and cache timing; no RAW capture')
    parser.add_argument('--write-bench-4k24', action='store_true',
                        help='4K24 frame-span write benchmark: 2/4/8 MiB and full 12,443,648-byte frame writes on A (CFB) first')
    parser.add_argument('--write-latency-bench', action='store_true',
                        help='write-latency benchmark: 256 KiB-8 MiB bursts, 29.97 fps paced 2 MiB, per-call histograms')
    parser.add_argument('--write-zrv-bench', action='store_true',
                        help='idle A: write benchmark mimicking ZRV 1.5 MiB frames and 4 KiB gap pages, writes WZB/WZS files')
    parser.add_argument('--write-zrv-bench-video', action='store_true',
                        help='run the ZRV-pattern write benchmark while normal movie recording is active (A: CFB)')
    parser.add_argument('--write-zrv-bench-direct', action='store_true',
                        help='use the direct locked file write API 0x104739c9 instead of file service 0x105c17e5')
    parser.add_argument('--write-zrv-bench-dual', action='store_true',
                        help='during normal movie recording, run direct-write and file-service writers concurrently on two tasks (WDD/WDF data, WDS status)')
    parser.add_argument('--write-bench-volume', choices=('auto', 'A', 'B'), default='auto',
                        help='restrict write-bench output to a volume (default: latency/4K24 tries A then B, standard tries B then A)')
    parser.add_argument('--focus-probe', action='store_true',
                        help='enable focus diagnostics; implies --portrait')
    parser.add_argument('--grid', action='store_true',
                        help='rewrite the native framing-grid page into a style selector and draw the grid overlay')
    parser.add_argument('--grid-2x2', action='store_true',
                        help='add the 2x2 style to the grid page (5 rows; requires --grid)')
    parser.add_argument('--grid-qemu-test', action='store_true',
                        help='QEMU isolated grid test: skip card config I/O, in-memory only (requires --grid)')
    parser.add_argument('--grid-probe', action='store_true',
                        help='add QEMU capture-path diagnostics to the grid overlay (diagnostic; requires --grid)')
    parser.add_argument('--grid-direct-test', action='store_true',
                        help='QEMU diagnostic: bypass the menu and enable the native grid directly at install (requires --grid --grid-probe)')
    parser.add_argument('--grid-direct-off', action='store_true',
                        help='QEMU diagnostic baseline: force the native grid OFF at install so a screendump diff isolates the grid layer (requires --grid --grid-probe)')
    parser.add_argument('--grid-direct-style', type=int, default=None, metavar='N',
                        help='style constant forced by --grid-direct-test for the style sweep '
                             '(0=off 1=4x4 2=3x3 3=golden 4=2x2; default 1; requires --grid-direct-test)')
    parser.add_argument('--output', type=Path, default=Path('artifacts/Z62APP.BIN'),
                        help='module output path (default: %(default)s)')
    parser.add_argument('--menu-page-diag', action='store_true',
                        help='read-only sample the Z6II setup page-index table and write MPD RST')
    parser.add_argument('--menu-snapshot-diag', action='store_true',
                        help='read-only sample fixed setup objects and candidate menu global to MSD RST')
    parser.add_argument('--menu-sdk-test', action='store_true',
                        help='install a native SDK ON/OFF page test without touching RAW configuration')
    parser.add_argument('--raw-menu-test', action='store_true',
                        help='test the RAW configuration menu without installing RAW capture hooks')
    parser.add_argument('--no-module-config', action='store_true',
                        help='disable the shared module-config menu service (the config API remains available)')
    parser.add_argument('--no-loaded-indicator', action='store_true',
                        help='disable the persistent hacked by imjiong setup-menu row')
    parser.add_argument('--force', action='store_true',
                        help='replace the previous module and configuration manifest')
    parser.add_argument('--portrait-popup-diag', action='store_true',
                        help='capture one bounded touch-triggered UI trace to Z62UI.BIN (diagnostic)')
    parser.add_argument('--portrait-video-ui-diag', action='store_true',
                        help='capture video UI geometry and image angles to Z62UI.BIN (diagnostic)')
    parser.add_argument('--battery-percent', action='store_true',
                        help='Add LCD battery percentage and its setup menu switch')
    args = parser.parse_args()
    if args.battery_percent:
        if args.no_module_config or args.raw_menu_test or args.menu_page_diag or args.focus_probe:
            parser.error('--battery-percent requires the normal module configuration')
        args.portrait = True
        args.portrait_live_invalidate_probe_hook = True
    if args.write_latency_bench and (args.write_bench or args.write_bench_4k24 or args.write_zrv_bench):
        parser.error('--write-latency-bench is mutually exclusive with --write-bench and --write-bench-4k24')
    if args.write_bench_4k24:
        args.write_bench = True
    if args.write_zrv_bench_video or args.write_zrv_bench_direct or args.write_zrv_bench_dual:
        args.write_zrv_bench = True
    if args.write_zrv_bench_dual:
        args.write_zrv_bench_video = True
    if args.write_zrv_bench:
        args.write_bench_volume = 'A' if args.write_bench_volume == 'auto' else args.write_bench_volume
    if args.portrait_video_ui_diag:
        args.portrait_popup_diag = True
    if args.portrait_popup_diag and not (args.raw12_video and args.portrait_live_invalidate_probe_hook):
        parser.error('--portrait-popup-diag requires RAW video and the live invalidation probe')
    if args.grid_2x2 and not args.grid:
        parser.error('--grid-2x2 requires --grid')
    if args.grid_qemu_test and not args.grid:
        parser.error('--grid-qemu-test requires --grid')
    if args.grid_probe and not args.grid:
        parser.error('--grid-probe requires --grid')
    if args.grid_direct_test and not (args.grid and args.grid_probe):
        parser.error('--grid-direct-test requires --grid and --grid-probe')
    if args.grid_direct_off and not (args.grid and args.grid_probe):
        parser.error('--grid-direct-off requires --grid and --grid-probe')
    if args.grid_direct_test and args.grid_direct_off:
        parser.error('--grid-direct-test and --grid-direct-off are mutually exclusive')
    if args.grid_direct_style is not None and not args.grid_direct_test:
        parser.error('--grid-direct-style requires --grid-direct-test')
    if args.grid_direct_style is not None and not 0 <= args.grid_direct_style <= 4:
        parser.error('--grid-direct-style must be 0..4 (off/4x4/3x3/golden/2x2)')

    if not (args.portrait or args.evf or args.movie or args.video_rotation or args.waveform or args.nef_dump or args.write_bench or args.write_latency_bench or args.write_zrv_bench or args.write_zrv_bench_video or args.write_zrv_bench_direct or args.focus_probe or args.raw12_video or args.raw12_standby_probe or args.raw_menu_test or args.grid or args.menu_page_diag or args.menu_snapshot_diag or args.menu_sdk_test or not args.no_module_config):
        parser.error('select at least one feature')
    source = SOURCE
    module_config_enabled = not args.no_module_config
    loaded_indicator_enabled = not args.no_loaded_indicator and module_config_enabled
    if (args.nef_dump+args.write_bench+args.write_latency_bench+args.write_zrv_bench+args.raw12_video+args.menu_page_diag+args.menu_snapshot_diag)>1:
        parser.error('RAW12 video, NEF dump, write-bench/latency-bench and menu diagnostics are mutually exclusive')
    if (args.menu_page_diag or args.menu_snapshot_diag or args.menu_sdk_test) and (args.portrait or args.evf or args.movie or args.video_rotation or args.focus_probe or args.grid):
        parser.error('menu diagnostics must be built without UI, movie, grid or focus hooks')
    if (args.menu_snapshot_diag or args.menu_sdk_test) and not args.no_module_config:
        parser.error('standalone menu tests require --no-module-config')
    if args.menu_sdk_test and (args.raw12_video or args.nef_dump or args.write_bench or args.write_latency_bench or args.write_zrv_bench or args.write_zrv_bench_video or args.menu_page_diag or args.menu_snapshot_diag):
        parser.error('--menu-sdk-test is a standalone menu test')
    if args.raw_menu_test and (args.raw12_video or args.nef_dump or args.write_bench or args.write_latency_bench or args.write_zrv_bench or args.write_zrv_bench_video or args.menu_page_diag or args.menu_snapshot_diag or args.menu_sdk_test):
        parser.error('--raw-menu-test is a standalone menu test')
    if args.write_bench_volume != 'auto' and not (args.write_bench or args.write_latency_bench or args.write_zrv_bench):
        parser.error('--write-bench-volume requires --write-bench, --write-bench-4k24 or --write-latency-bench')
    if args.raw12_video_write_chunk != 2097152 and not args.raw12_video:
        parser.error('--raw12-video-write-chunk requires --raw12-video')
    if args.raw12_video_mxic_test and not args.raw12_video:
        parser.error('--raw12-video-mxic-test requires --raw12-video')
    if args.raw12_video_direct_write and not args.raw12_video:
        parser.error('--raw12-video-direct-write requires --raw12-video')
    if args.raw12_video_coalesce_gaps and not args.raw12_video:
        parser.error('--raw12-video-coalesce-gaps requires --raw12-video')
    if args.raw12_video_10bit and not args.raw12_video:
        parser.error('--raw12-video-10bit requires --raw12-video')
    if args.raw12_video_mxic_window and not args.raw12_video:
        parser.error('--raw12-video-mxic-window requires --raw12-video')
    if args.raw12_video_no_preview_ring and not args.raw12_video:
        parser.error('--raw12-video-no-preview-ring requires --raw12-video')
    if args.raw12_video_standby_test and not args.raw12_video:
        parser.error('--raw12-video-standby-test requires --raw12-video')
    if args.raw12_standby_probe and (args.raw12_video or args.nef_dump or args.write_bench or args.write_latency_bench or args.write_zrv_bench or args.write_zrv_bench_video or args.write_zrv_bench_direct):
        parser.error('--raw12-standby-probe is standalone and cannot be combined with RAW video or write benchmarks')
    if args.raw12_video_wide_dma and not args.raw12_video:
        parser.error('--raw12-video-wide-dma requires --raw12-video')
    if args.raw12_video_advance2 and not args.raw12_video:
        parser.error('--raw12-video-advance2 requires --raw12-video')
    if args.raw12_video_pool_probe and not args.raw12_video:
        parser.error('--raw12-video-pool-probe requires --raw12-video')
    if args.opengate and not args.raw12_video:
        parser.error('--opengate requires --raw12-video')
    if args.opengate_mov and not args.opengate:
        parser.error('--opengate-mov requires --opengate')
    if (args.raw12_hook_priority or args.raw12_hook_core != 1 or args.raw12_card_priority or args.raw12_card_core != 1) and not (args.raw12_video or args.write_zrv_bench):
        parser.error('task priority/core options require --raw12-video or --write-zrv-bench')
    if args.raw12_video_hplus_table and (not args.raw12_video or not args.raw12_video_mxic_test):
        parser.error('--raw12-video-hplus-table requires video and MXIC diagnostics')
    if (args.raw12_video_write_bench or args.raw12_video_queue_trace) and not args.raw12_video_source_trace:
        parser.error('RST diagnostics require --raw12-video-source-trace')

    portrait_hook_options = (args.portrait_no_hooks, args.portrait_draw_hook, args.portrait_nav_hook,
                             args.portrait_touch_hook, args.portrait_live_hook, args.portrait_live_probe_hook, args.portrait_touch_slot_hook,
                             args.portrait_page_hook, args.portrait_menu_refresh_hook,
                             args.portrait_live_invalidate_probe_hook)
    if any(portrait_hook_options) and not (args.portrait or args.raw12_video):
        parser.error('portrait hook diagnostics require --portrait or --raw12-video')
    if sum(portrait_hook_options) > 1:
        parser.error('portrait hook diagnostic options are mutually exclusive')

    portrait = args.portrait or args.evf or args.focus_probe or args.portrait_live_probe_hook or args.portrait_live_invalidate_probe_hook
    portrait_draw_hook = args.portrait_draw_hook or args.portrait_nav_hook or args.portrait_touch_hook or args.portrait_live_hook or args.portrait_live_probe_hook or args.portrait_live_invalidate_probe_hook or args.portrait_touch_slot_hook or args.portrait_page_hook or args.portrait_menu_refresh_hook
    portrait_nav_hook = args.portrait_nav_hook or args.portrait_touch_hook or args.portrait_live_hook or args.portrait_live_probe_hook or args.portrait_live_invalidate_probe_hook or args.portrait_touch_slot_hook or args.portrait_page_hook or args.portrait_menu_refresh_hook
    portrait_touch_hook = args.portrait_touch_hook or args.portrait_live_hook or args.portrait_live_probe_hook or args.portrait_live_invalidate_probe_hook or args.portrait_touch_slot_hook or args.portrait_page_hook or args.portrait_menu_refresh_hook
    portrait_live_hook = args.portrait_touch_hook or args.portrait_live_hook
    portrait_touch_slot_hook = args.portrait_touch_hook or args.portrait_live_probe_hook or args.portrait_live_invalidate_probe_hook or args.portrait_touch_slot_hook or args.portrait_page_hook or args.portrait_menu_refresh_hook
    configuration = dict(portrait=portrait,
                         portrait_hooks=portrait and not args.portrait_no_hooks,
                         portrait_draw_hook=portrait and portrait_draw_hook,
                         portrait_nav_hook=portrait and portrait_nav_hook,
                         portrait_touch_hook=portrait and portrait_touch_hook,
                         portrait_live_hook=portrait and portrait_live_hook,
                         portrait_touch_slot_hook=portrait and portrait_touch_slot_hook,
                         portrait_page_hook=portrait and (args.portrait_page_hook or args.portrait_menu_refresh_hook),
                         portrait_menu_refresh_hook=portrait and args.portrait_menu_refresh_hook,
                         portrait_live_probe_hook=portrait and args.portrait_live_probe_hook,
                         portrait_live_invalidate_probe_hook=portrait and args.portrait_live_invalidate_probe_hook,
                         evf=args.evf, movie=args.movie,
                         video_rotation=args.video_rotation,
                         battery_percent=args.battery_percent,
                         waveform=args.waveform,
                         raw12_video=args.raw12_video, raw_menu_test=args.raw_menu_test,
                         raw12_video_source_trace=args.raw12_video_source_trace,
                         raw12_video_write_bench=args.raw12_video_write_bench,
                         raw12_video_queue_trace=args.raw12_video_queue_trace,
                         raw12_video_direct_write=args.raw12_video_direct_write,
                         raw12_video_coalesce_gaps=args.raw12_video_coalesce_gaps,
                         raw12_video_10bit=args.raw12_video_10bit,
                         raw12_video_wide_dma=args.raw12_video_wide_dma,
                         raw12_video_advance2=args.raw12_video_advance2,
                         raw12_video_pool_probe=args.raw12_video_pool_probe,
                         opengate=args.opengate,
                         opengate_mov=args.opengate_mov,
                         raw12_video_mxic_window=args.raw12_video_mxic_window,
                         raw12_video_class_pool=args.raw12_video_class_pool,
                         raw12_video_large_slots=args.raw12_video_large_slots,
                         raw12_video_hash_accept=args.raw12_video_hash_accept,
                         raw12_video_standby_test=args.raw12_video_standby_test,
                         raw12_standby_probe=args.raw12_standby_probe,
                         raw12_hook_priority=args.raw12_hook_priority,
                         raw12_hook_core=args.raw12_hook_core,
                         raw12_card_priority=args.raw12_card_priority,
                         raw12_card_core=args.raw12_card_core,
                         raw12_video_zrv13=args.raw12_video,
                         raw12_video_audio=args.raw12_video,
                         raw12_video_preview_ring=args.raw12_video and not args.raw12_video_no_preview_ring,
                         raw12_video_write_chunk=args.raw12_video_write_chunk,
                         raw12_video_mxic_test=args.raw12_video_mxic_test,
                         raw12_video_hplus_table=args.raw12_video_hplus_table,
                         nef_dump=args.nef_dump,
                         write_bench=args.write_bench, write_bench_volume=args.write_bench_volume,
                         write_bench_4k24=args.write_bench_4k24,
                         write_latency_bench=args.write_latency_bench,
                         write_zrv_bench=args.write_zrv_bench,
                         write_zrv_bench_video=args.write_zrv_bench_video,
                         write_zrv_bench_direct=args.write_zrv_bench_direct,
                         write_zrv_bench_dual=args.write_zrv_bench_dual,
                         focus_probe=args.focus_probe,
                         grid=args.grid,
                         grid_2x2=args.grid and args.grid_2x2,
                         grid_qemu_test=args.grid and args.grid_qemu_test,
                         grid_probe=args.grid and args.grid_probe,
                         menu_page_diag=args.menu_page_diag,
                         menu_snapshot_diag=args.menu_snapshot_diag,
                         menu_sdk_test=args.menu_sdk_test, histogram=False,
                         module_config=module_config_enabled,
                         loaded_indicator=loaded_indicator_enabled,
                         portrait_menu=False)
    raw12_hook = args.nef_dump or args.write_bench or args.write_latency_bench or args.write_zrv_bench or args.raw12_video or args.raw12_standby_probe
    raw12_export = args.nef_dump or args.write_bench or args.write_latency_bench or args.write_zrv_bench or args.raw12_standby_probe
    defines = [f'Z62_WITH_PORTRAIT={int(portrait)}',
               'Z62_PORTRAIT_NO_MENU=1',
               f'Z62_WITH_LOADED_INDICATOR={int(loaded_indicator_enabled)}',
               f'Z62_WITH_MODULE_CONFIG={int(module_config_enabled)}',
               f'Z62_MENU_PAGE_DIAG={int(args.menu_page_diag)}',
               f'Z62_MENU_SNAPSHOT_DIAG={int(args.menu_snapshot_diag)}',
               f'Z62_MENU_SDK_TEST={int(args.menu_sdk_test)}',
               f'Z62_RAW12_MENU_TEST={int(args.raw_menu_test)}',
               f'Z62_WITH_MOVIE={int(args.movie)}',
               f'Z62_WITH_MOVIE_ROTATION={int(args.video_rotation)}',
               f'Z62_WITH_WAVEFORM={int(args.waveform)}',
               f'Z62_WITH_GRID={int(args.grid)}',
               f'Z62_GRID_2X2={int(args.grid and args.grid_2x2)}',
               f'Z62_GRID_QEMU_TEST={int(args.grid and args.grid_qemu_test)}',
               f'Z62_WITH_RAW12_HOOK_ONLY={int(raw12_hook)}',
               f'Z62_RAW12_SINGLE_EXPORT={int(raw12_export)}',
               f'Z62_RAW12_VIDEO={int(args.raw12_video or args.raw_menu_test)}',
               f'Z62_RAW12_VIDEO_ZRV13={int(args.raw12_video)}',
               f'Z62_RAW12_VIDEO_AUDIO={int(args.raw12_video)}',
               'Z62_RAW12_VIDEO_SOURCE_TRACE=1',
               f'Z62_RAW12_VIDEO_SOURCE_TRACE_EXPORT={int(args.raw12_video_source_trace)}',
               f'Z62_RAW12_VIDEO_WRITE_BENCH={int(args.raw12_video_write_bench)}',
               f'Z62_RAW12_VIDEO_QUEUE_TRACE={int(args.raw12_video_queue_trace)}',
               f'Z62_RAW12_VIDEO_DIRECT_WRITE={int(args.raw12_video_direct_write)}',
               f'Z62_RAW12_VIDEO_COALESCE_GAPS={int(args.raw12_video_coalesce_gaps)}',
               f'Z62_RAW12_VIDEO_10BIT={int(args.raw12_video_10bit)}',
               f'Z62_RAW12_VIDEO_WIDE_DMA={int(args.raw12_video_wide_dma)}',
               f'Z62_RAW12_VIDEO_ADVANCE2={int(args.raw12_video_advance2)}',
               f'Z62_RAW12_VIDEO_POOL_PROBE={int(args.raw12_video_pool_probe)}',
               f'Z62_WITH_OPENGATE={int(args.opengate)}',
               f'Z62_OPENGATE_MOV={int(args.opengate_mov)}',
               f'Z62_RAW12_VIDEO_MXIC_WINDOW={int(args.raw12_video_mxic_window)}',
               f'Z62_RAW12_VIDEO_CLASS_POOL={int(args.raw12_video_class_pool)}',
               f'Z62_RAW12_VIDEO_LARGE_SLOTS={int(args.raw12_video_large_slots and args.raw12_video_class_pool)}',
               f'Z62_RAW12_VIDEO_HASH_ACCEPT={int(args.raw12_video_hash_accept)}',
               f'Z62_RAW12_VIDEO_STANDBY_TEST={int(args.raw12_video_standby_test)}',
               f'Z62_RAW12_STANDBY_PROBE={int(args.raw12_standby_probe)}',
               f'Z62_RAW12_HOOK_PRIORITY={args.raw12_hook_priority}',
               f'Z62_RAW12_HOOK_CORE={args.raw12_hook_core}',
               f'Z62_RAW12_CARD_PRIORITY={args.raw12_card_priority}',
               f'Z62_RAW12_CARD_CORE={args.raw12_card_core}',
               'Z62_RAW12_VIDEO_STABLE_PHASE=0',
               f'Z62_RAW12_VIDEO_PREVIEW_RING={int(args.raw12_video and not args.raw12_video_no_preview_ring)}',
               f'Z62_RAW12_VIDEO_WRITE_CHUNK={args.raw12_video_write_chunk}',
               f'Z62_RAW12_VIDEO_MXIC_TEST={int(args.raw12_video_mxic_test)}',
               f'Z62_RAW12_VIDEO_HPLUS_TABLE={int(args.raw12_video_hplus_table)}',
               f'Z62_NEF_DUMP={int(args.nef_dump)}',
               f'Z62_RAW12_WRITE_BENCH={int(args.write_bench)}',
               f'Z62_RAW12_WRITE_BENCH_4K24={int(args.write_bench_4k24)}',
               f'Z62_RAW12_WRITE_LATENCY_BENCH={int(args.write_latency_bench)}',
               f'Z62_RAW12_WRITE_ZRV_BENCH={int(args.write_zrv_bench)}',
               f'Z62_RAW12_WRITE_ZRV_BENCH_VIDEO={int(args.write_zrv_bench_video)}',
               f'Z62_RAW12_WRITE_ZRV_BENCH_DIRECT={int(args.write_zrv_bench_direct)}',
               f'Z62_RAW12_WRITE_ZRV_BENCH_DUAL={int(args.write_zrv_bench_dual)}',
               f'Z62_RAW12_BENCH_VOLUME={ord(args.write_bench_volume) if args.write_bench_volume != "auto" else 0}',
               f'Z62_EVF_PORTRAIT={int(args.evf)}',
               f'Z62_PORTRAIT_NO_HOOKS={int(args.portrait_no_hooks)}',
               f'Z62_PORTRAIT_DRAW_HOOK={int(portrait_draw_hook)}',
               f'Z62_PORTRAIT_NAV_HOOK={int(portrait_nav_hook)}',
               f'Z62_PORTRAIT_TOUCH_HOOK={int(portrait_touch_hook)}',
               f'Z62_PORTRAIT_LIVE_HOOK={int(portrait_live_hook)}',
               f'Z62_PORTRAIT_LIVE_PROBE_HOOK={int(args.portrait_live_probe_hook)}',
               f'Z62_PORTRAIT_LIVE_INVALIDATE_PROBE_HOOK={int(args.portrait_live_invalidate_probe_hook)}',
               f'Z62_PORTRAIT_TOUCH_SLOT_HOOK={int(portrait_touch_slot_hook)}',
               f'Z62_PORTRAIT_PAGE_HOOK={int(args.portrait_page_hook or args.portrait_menu_refresh_hook)}',
               f'Z62_PORTRAIT_MENU_REFRESH_HOOK={int(args.portrait_menu_refresh_hook)}']
    if args.focus_probe:
        defines.append('Z62_FOCUS_PROBE=1')
    if args.grid_probe:
        defines.append('Z62_GRID_PROBE=1')
    if args.grid_direct_test:
        defines.append('Z62_GRID_DIRECT_TEST=1')
    if args.grid_direct_off:
        defines.append('Z62_GRID_DIRECT_OFF=1')
    if args.grid_direct_style is not None:
        defines.append(f'Z62_GRID_DIRECT_STYLE={args.grid_direct_style}')

    configuration['portrait_video_ui_diag'] = args.portrait_video_ui_diag
    defines.append(f'Z62_PORTRAIT_VIDEO_UI_DIAG={int(args.portrait_video_ui_diag)}')
    configuration['portrait_popup_diag'] = args.portrait_popup_diag
    defines.append(f'Z62_PORTRAIT_POPUP_DIAG={int(args.portrait_popup_diag)}')
    manifest = args.output.with_suffix(args.output.suffix + '.json')
    if not args.force and (args.output.exists() or manifest.exists()):
        parser.error('output or manifest already exists; use --force to replace them')

    if args.battery_percent:
        defines.append('Z62_BATTERY_PERCENT=1')
    image, report = build_native(source, defines)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(image)
    digest = hashlib.sha256(image).hexdigest()
    report.update(source=source.relative_to(ROOT).as_posix(), configuration=configuration,
                  defines=defines, module_bytes=len(image), module_sha256=digest,
                  camera_verified=False)
    if args.menu_page_diag:
        report['diagnostic'] = {
            'file': 'MPDxxx.RST',
            'rst_bytes': 64 + 60 * 32,
            'table_address': '0xC2033520',
            'values_per_sample': 8,
            'samples': 60,
            'writes_menu_memory': False,
            'calls_page_navigation': False,
        }
    if args.menu_snapshot_diag:
        report['diagnostic'] = {
            'file': 'MSDxxx.RST', 'rst_bytes': 64 + 60 * 92,
            'samples': 60, 'sample_interval_ms': 1000,
            'fixed_addresses': ['0xC181C598', '0xB2BBC6C8', '0xC1853E24', '0xC2033520'],
            'dereferences_runtime_pointers': False,
            'writes_menu_memory': False, 'calls_page_navigation': False,
        }
    manifest.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(dict(output=str(args.output), configuration=configuration,
                          module_bytes=len(image), module_sha256=digest,
                          manifest=str(manifest)), indent=2))


if __name__ == '__main__':
    main()
