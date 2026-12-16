# PROJECT_MAP: FileCrawler

- generated: 2026-12-15T04:05:58
- git commit: e422412
- languages: C++ 86%, Python 14%
- entry points: S61 main (F10), S62 __main__ (F10), S786 main (F109), S794 main (F112)
- counts: 14 folders, 113 files, 162 assets, 796 symbols
- calls: 1 ambiguous names not linked (defined in >8 files)
- skipped folders (not mapped): .git/, build/
- legend: D folder, F file, A asset, S symbol, M manifest dependency, I import, R relevance; ? after a number = uncertain (verify in source); dup = name defined more than once

## Folders
```
D1 ./ F1-F10
D2 assets/icons/128/ A1-A27
D3 assets/icons/16/ A28-A54
D4 assets/icons/20/ A55-A81
D5 assets/icons/24/ A82-A108
D6 assets/icons/32/ A109-A135
D7 assets/icons/48/ A136-A162
D8 docs/ F11
D9 src/app/ F12-F14
D10 src/core/ F15-F39
D11 src/platform/ F40-F64
D12 src/ui/ F65-F98
D13 tests/ F99-F111
D14 tests/bench/ F112-F113
```

## Files
```
F1 .gitignore lines=7
F2 CMakeLists.txt lines=64
F3 FileCrawler_Plan.md lines=769
F4 FileCrawler_UI_Prompts.md lines=393
F5 PROJECT_MAP.md lines=1488
F6 README.md lines=71
F7 context.md lines=33
F8 patch_crawler.py lines=26 lang=Python
F9 progress.md lines=260
F10 project_crawler.py lines=2166 lang=Python
F11 docs/benchmarks.md lines=60
F12 src/app/app.cpp lines=1842 lang=C++
F13 src/app/app.hpp lines=126 lang=C++
F14 src/app/main.cpp lines=47 lang=C++
F15 src/core/blink_trace.hpp lines=16 lang=C++
F16 src/core/error.hpp lines=23 lang=C++
F17 src/core/file_entry.hpp lines=17 lang=C++
F18 src/core/file_op.hpp lines=29 lang=C++
F19 src/core/listing.hpp lines=15 lang=C++
F20 src/core/log.cpp lines=65 lang=C++
F21 src/core/log.hpp lines=17 lang=C++
F22 src/core/mft_cache.cpp lines=99 lang=C++
F23 src/core/mft_cache.hpp lines=17 lang=C++
F24 src/core/mft_index.cpp lines=103 lang=C++
F25 src/core/mft_index.hpp lines=51 lang=C++
F26 src/core/navigator.cpp lines=93 lang=C++
F27 src/core/navigator.hpp lines=32 lang=C++
F28 src/core/op_job.hpp lines=21 lang=C++
F29 src/core/path.hpp lines=9 lang=C++
F30 src/core/result.hpp lines=88 lang=C++
F31 src/core/search.hpp lines=23 lang=C++
F32 src/core/settings.cpp lines=77 lang=C++
F33 src/core/settings.hpp lines=23 lang=C++
F34 src/core/sort.cpp lines=69 lang=C++
F35 src/core/sort.hpp lines=21 lang=C++
F36 src/core/tab.cpp lines=92 lang=C++
F37 src/core/tab.hpp lines=57 lang=C++
F38 src/core/thumbnail_cache.cpp lines=52 lang=C++
F39 src/core/thumbnail_cache.hpp lines=46 lang=C++
F40 src/platform/directory_reader.cpp lines=94 lang=C++
F41 src/platform/directory_reader.hpp lines=14 lang=C++
F42 src/platform/drag_source.cpp lines=182 lang=C++
F43 src/platform/drag_source.hpp lines=50 lang=C++
F44 src/platform/drop_target.cpp lines=166 lang=C++
F45 src/platform/drop_target.hpp lines=58 lang=C++
F46 src/platform/file_ops.cpp lines=220 lang=C++
F47 src/platform/file_ops.hpp lines=16 lang=C++
F48 src/platform/folder_size_job.cpp lines=60 lang=C++
F49 src/platform/folder_size_job.hpp lines=32 lang=C++
F50 src/platform/messages.hpp lines=13 lang=C++
F51 src/platform/mft_search.cpp lines=145 lang=C++
F52 src/platform/mft_search.hpp lines=50 lang=C++
F53 src/platform/op_progress_sink.hpp lines=105 lang=C++
F54 src/platform/project_crawler.cpp lines=139 lang=C++
F55 src/platform/project_crawler.hpp lines=25 lang=C++
F56 src/platform/search_messages.hpp lines=13 lang=C++
F57 src/platform/thumbnail_job.cpp lines=106 lang=C++
F58 src/platform/thumbnail_job.hpp lines=16 lang=C++
F59 src/platform/usn_reader.cpp lines=122 lang=C++
F60 src/platform/usn_reader.hpp lines=16 lang=C++
F61 src/platform/utf8.cpp lines=27 lang=C++
F62 src/platform/utf8.hpp lines=14 lang=C++
F63 src/platform/walk_search.cpp lines=103 lang=C++
F64 src/platform/walk_search.hpp lines=20 lang=C++
F65 src/ui/address_bar.cpp lines=539 lang=C++
F66 src/ui/address_bar.hpp lines=76 lang=C++
F67 src/ui/command_bar.cpp lines=789 lang=C++
F68 src/ui/command_bar.hpp lines=109 lang=C++
F69 src/ui/file_list.cpp lines=1712 lang=C++
F70 src/ui/file_list.hpp lines=176 lang=C++
F71 src/ui/icon_button.cpp lines=270 lang=C++
F72 src/ui/icon_button.hpp lines=48 lang=C++
F73 src/ui/icon_pack.cpp lines=92 lang=C++
F74 src/ui/icon_pack.hpp lines=16 lang=C++
F75 src/ui/input_dialog.cpp lines=135 lang=C++
F76 src/ui/input_dialog.hpp lines=14 lang=C++
F77 src/ui/layout.hpp lines=86 lang=C++
F78 src/ui/main_window.cpp lines=616 lang=C++
F79 src/ui/main_window.hpp lines=132 lang=C++
F80 src/ui/message_dialog.cpp lines=164 lang=C++
F81 src/ui/message_dialog.hpp lines=18 lang=C++
F82 src/ui/preview_pane.cpp lines=419 lang=C++
F83 src/ui/preview_pane.hpp lines=48 lang=C++
F84 src/ui/progress_dialog.cpp lines=161 lang=C++
F85 src/ui/progress_dialog.hpp lines=40 lang=C++
F86 src/ui/properties_dialog.cpp lines=192 lang=C++
F87 src/ui/properties_dialog.hpp lines=15 lang=C++
F88 src/ui/search_box.cpp lines=375 lang=C++
F89 src/ui/search_box.hpp lines=57 lang=C++
F90 src/ui/sidebar.cpp lines=570 lang=C++
F91 src/ui/sidebar.hpp lines=86 lang=C++
F92 src/ui/status_bar.hpp lines=133 lang=C++
F93 src/ui/tab_strip.cpp lines=452 lang=C++
F94 src/ui/tab_strip.hpp lines=77 lang=C++
F95 src/ui/theme.cpp lines=139 lang=C++
F96 src/ui/theme.hpp lines=54 lang=C++
F97 src/ui/thumb_worker.cpp lines=95 lang=C++
F98 src/ui/thumb_worker.hpp lines=56 lang=C++
F99 tests/assert.hpp lines=40 lang=C++
F100 tests/directory_reader_test.cpp lines=87 lang=C++
F101 tests/file_op_test.cpp lines=22 lang=C++
F102 tests/layout_test.cpp lines=58 lang=C++
F103 tests/mft_cache_test.cpp lines=87 lang=C++
F104 tests/mft_index_test.cpp lines=90 lang=C++
F105 tests/navigator_test.cpp lines=42 lang=C++
F106 tests/result_test.cpp lines=7 lang=C++
F107 tests/sort_test.cpp lines=78 lang=C++
F108 tests/tabset_test.cpp lines=59 lang=C++
F109 tests/test_main.cpp lines=18 lang=C++
F110 tests/thumbnail_cache_test.cpp lines=64 lang=C++
F111 tests/thumbnail_job_test.cpp lines=72 lang=C++
F112 tests/bench/bench_main.cpp lines=101 lang=C++
F113 tests/bench/timer.hpp lines=28 lang=C++
```

## Assets
```
A1 assets/icons/128/archive.png 128x128 used_by=F5
A2 assets/icons/128/audio.png 128x128 used_by=F5
A3 assets/icons/128/cloud.png 128x128 used_by=F5
A4 assets/icons/128/code.png 128x128 used_by=F5
A5 assets/icons/128/computer.png 128x128 used_by=F5
A6 assets/icons/128/database.png 128x128 used_by=F5
A7 assets/icons/128/document.png 128x128 used_by=F5
A8 assets/icons/128/downloads.png 128x128 used_by=F5
A9 assets/icons/128/drive.png 128x128 used_by=F5
A10 assets/icons/128/file.png 128x128 used_by=F5
A11 assets/icons/128/folder_a.png 128x128 used_by=F5
A12 assets/icons/128/folder_b.png 128x128 used_by=F5
A13 assets/icons/128/folder_c.png 128x128 used_by=F5
A14 assets/icons/128/folder_d.png 128x128 used_by=F5
A15 assets/icons/128/folder_e.png 128x128 used_by=F5
A16 assets/icons/128/folder_f.png 128x128 used_by=F5
A17 assets/icons/128/folder_g.png 128x128 used_by=F5
A18 assets/icons/128/folder_h.png 128x128 used_by=F5
A19 assets/icons/128/image.png 128x128 used_by=F5
A20 assets/icons/128/layers.png 128x128 used_by=F5
A21 assets/icons/128/pdf.png 128x128 used_by=F5
A22 assets/icons/128/project_crawler.png 128x128 used_by=F5
A23 assets/icons/128/project_crawler_active.png 128x128 used_by=F5
A24 assets/icons/128/recycle_bin.png 128x128 used_by=F5
A25 assets/icons/128/settings.png 128x128 used_by=F5
A26 assets/icons/128/usb.png 128x128 used_by=F5
A27 assets/icons/128/video.png 128x128 used_by=F5
A28 assets/icons/16/archive.png 16x16 used_by=F5
A29 assets/icons/16/audio.png 16x16 used_by=F5
A30 assets/icons/16/cloud.png 16x16 used_by=F5
A31 assets/icons/16/code.png 16x16 used_by=F5
A32 assets/icons/16/computer.png 16x16 used_by=F5
A33 assets/icons/16/database.png 16x16 used_by=F5
A34 assets/icons/16/document.png 16x16 used_by=F5
A35 assets/icons/16/downloads.png 16x16 used_by=F5
A36 assets/icons/16/drive.png 16x16 used_by=F5
A37 assets/icons/16/file.png 16x16 used_by=F5
A38 assets/icons/16/folder_a.png 16x16 used_by=F5
A39 assets/icons/16/folder_b.png 16x16 used_by=F5
A40 assets/icons/16/folder_c.png 16x16 used_by=F5
A41 assets/icons/16/folder_d.png 16x16 used_by=F5
A42 assets/icons/16/folder_e.png 16x16 used_by=F5
A43 assets/icons/16/folder_f.png 16x16 used_by=F5
A44 assets/icons/16/folder_g.png 16x16 used_by=F5
A45 assets/icons/16/folder_h.png 16x16 used_by=F5
A46 assets/icons/16/image.png 16x16 used_by=F5
A47 assets/icons/16/layers.png 16x16 used_by=F5
A48 assets/icons/16/pdf.png 16x16 used_by=F5
A49 assets/icons/16/project_crawler.png 16x16 used_by=F5
A50 assets/icons/16/project_crawler_active.png 16x16 used_by=F5
A51 assets/icons/16/recycle_bin.png 16x16 used_by=F5
A52 assets/icons/16/settings.png 16x16 used_by=F5
A53 assets/icons/16/usb.png 16x16 used_by=F5
A54 assets/icons/16/video.png 16x16 used_by=F5
A55 assets/icons/20/archive.png 20x20 used_by=F5
A56 assets/icons/20/audio.png 20x20 used_by=F5
A57 assets/icons/20/cloud.png 20x20 used_by=F5
A58 assets/icons/20/code.png 20x20 used_by=F5
A59 assets/icons/20/computer.png 20x20 used_by=F5
A60 assets/icons/20/database.png 20x20 used_by=F5
A61 assets/icons/20/document.png 20x20 used_by=F5
A62 assets/icons/20/downloads.png 20x20 used_by=F5
A63 assets/icons/20/drive.png 20x20 used_by=F5
A64 assets/icons/20/file.png 20x20 used_by=F5
A65 assets/icons/20/folder_a.png 20x20 used_by=F5
A66 assets/icons/20/folder_b.png 20x20 used_by=F5
A67 assets/icons/20/folder_c.png 20x20 used_by=F5
A68 assets/icons/20/folder_d.png 20x20 used_by=F5
A69 assets/icons/20/folder_e.png 20x20 used_by=F5
A70 assets/icons/20/folder_f.png 20x20 used_by=F5
A71 assets/icons/20/folder_g.png 20x20 used_by=F5
A72 assets/icons/20/folder_h.png 20x20 used_by=F5
A73 assets/icons/20/image.png 20x20 used_by=F5
A74 assets/icons/20/layers.png 20x20 used_by=F5
A75 assets/icons/20/pdf.png 20x20 used_by=F5
A76 assets/icons/20/project_crawler.png 20x20 used_by=F5
A77 assets/icons/20/project_crawler_active.png 20x20 used_by=F5
A78 assets/icons/20/recycle_bin.png 20x20 used_by=F5
A79 assets/icons/20/settings.png 20x20 used_by=F5
A80 assets/icons/20/usb.png 20x20 used_by=F5
A81 assets/icons/20/video.png 20x20 used_by=F5
A82 assets/icons/24/archive.png 24x24 used_by=F5
A83 assets/icons/24/audio.png 24x24 used_by=F5
A84 assets/icons/24/cloud.png 24x24 used_by=F5
A85 assets/icons/24/code.png 24x24 used_by=F5
A86 assets/icons/24/computer.png 24x24 used_by=F5
A87 assets/icons/24/database.png 24x24 used_by=F5
A88 assets/icons/24/document.png 24x24 used_by=F5
A89 assets/icons/24/downloads.png 24x24 used_by=F5
A90 assets/icons/24/drive.png 24x24 used_by=F5
A91 assets/icons/24/file.png 24x24 used_by=F5
A92 assets/icons/24/folder_a.png 24x24 used_by=F5
A93 assets/icons/24/folder_b.png 24x24 used_by=F5
A94 assets/icons/24/folder_c.png 24x24 used_by=F5
A95 assets/icons/24/folder_d.png 24x24 used_by=F5
A96 assets/icons/24/folder_e.png 24x24 used_by=F5
A97 assets/icons/24/folder_f.png 24x24 used_by=F5
A98 assets/icons/24/folder_g.png 24x24 used_by=F5
A99 assets/icons/24/folder_h.png 24x24 used_by=F5
A100 assets/icons/24/image.png 24x24 used_by=F5
A101 assets/icons/24/layers.png 24x24 used_by=F5
A102 assets/icons/24/pdf.png 24x24 used_by=F5
A103 assets/icons/24/project_crawler.png 24x24 used_by=F5
A104 assets/icons/24/project_crawler_active.png 24x24 used_by=F5
A105 assets/icons/24/recycle_bin.png 24x24 used_by=F5
A106 assets/icons/24/settings.png 24x24 used_by=F5
A107 assets/icons/24/usb.png 24x24 used_by=F5
A108 assets/icons/24/video.png 24x24 used_by=F5
A109 assets/icons/32/archive.png 32x32 used_by=F5
A110 assets/icons/32/audio.png 32x32 used_by=F5
A111 assets/icons/32/cloud.png 32x32 used_by=F5
A112 assets/icons/32/code.png 32x32 used_by=F5
A113 assets/icons/32/computer.png 32x32 used_by=F5
A114 assets/icons/32/database.png 32x32 used_by=F5
A115 assets/icons/32/document.png 32x32 used_by=F5
A116 assets/icons/32/downloads.png 32x32 used_by=F5
A117 assets/icons/32/drive.png 32x32 used_by=F5
A118 assets/icons/32/file.png 32x32 used_by=F5
A119 assets/icons/32/folder_a.png 32x32 used_by=F5
A120 assets/icons/32/folder_b.png 32x32 used_by=F5
A121 assets/icons/32/folder_c.png 32x32 used_by=F5
A122 assets/icons/32/folder_d.png 32x32 used_by=F5
A123 assets/icons/32/folder_e.png 32x32 used_by=F5
A124 assets/icons/32/folder_f.png 32x32 used_by=F5
A125 assets/icons/32/folder_g.png 32x32 used_by=F5
A126 assets/icons/32/folder_h.png 32x32 used_by=F5
A127 assets/icons/32/image.png 32x32 used_by=F5
A128 assets/icons/32/layers.png 32x32 used_by=F5
A129 assets/icons/32/pdf.png 32x32 used_by=F5
A130 assets/icons/32/project_crawler.png 32x32 used_by=F5
A131 assets/icons/32/project_crawler_active.png 32x32 used_by=F5
A132 assets/icons/32/recycle_bin.png 32x32 used_by=F5
A133 assets/icons/32/settings.png 32x32 used_by=F5
A134 assets/icons/32/usb.png 32x32 used_by=F5
A135 assets/icons/32/video.png 32x32 used_by=F5
A136 assets/icons/48/archive.png 48x48 used_by=F5
A137 assets/icons/48/audio.png 48x48 used_by=F5
A138 assets/icons/48/cloud.png 48x48 used_by=F5
A139 assets/icons/48/code.png 48x48 used_by=F5
A140 assets/icons/48/computer.png 48x48 used_by=F5
A141 assets/icons/48/database.png 48x48 used_by=F5
A142 assets/icons/48/document.png 48x48 used_by=F5
A143 assets/icons/48/downloads.png 48x48 used_by=F5
A144 assets/icons/48/drive.png 48x48 used_by=F5
A145 assets/icons/48/file.png 48x48 used_by=F5
A146 assets/icons/48/folder_a.png 48x48 used_by=F5
A147 assets/icons/48/folder_b.png 48x48 used_by=F5
A148 assets/icons/48/folder_c.png 48x48 used_by=F5
A149 assets/icons/48/folder_d.png 48x48 used_by=F5
A150 assets/icons/48/folder_e.png 48x48 used_by=F5
A151 assets/icons/48/folder_f.png 48x48 used_by=F5
A152 assets/icons/48/folder_g.png 48x48 used_by=F5
A153 assets/icons/48/folder_h.png 48x48 used_by=F5
A154 assets/icons/48/image.png 48x48 used_by=F5
A155 assets/icons/48/layers.png 48x48 used_by=F5
A156 assets/icons/48/pdf.png 48x48 used_by=F5
A157 assets/icons/48/project_crawler.png 48x48 used_by=F5
A158 assets/icons/48/project_crawler_active.png 48x48 used_by=F5
A159 assets/icons/48/recycle_bin.png 48x48 used_by=F5
A160 assets/icons/48/settings.png 48x48 used_by=F5
A161 assets/icons/48/usb.png 48x48 used_by=F5
A162 assets/icons/48/video.png 48x48 used_by=F5
```

## Manifest dependencies
```
(none)
```

## Symbols
```
S1 _mods fn F10:79-80 `def _mods(words, required)` called_by=S28
S2 _decls fn F10:83-84 `def _decls(mods, *kinds)`
S3 load_config fn F10:256-265 `def load_config(argv)` called_by=S61
S4 is_binary fn F10:268-274 `def is_binary(path)` calls=S265? called_by=S7
S5 detect_language fn F10:277-281 `def detect_language(rel, text)` calls=S179?,S220?,S327? called_by=S7
S6 _q fn F10:284-286 `def _q(path)` called_by=S7,S60
S7 walk_project fn F10:289-339 `def walk_project(cfg)` calls=S4,S5,S6,S265? called_by=S61
S8 detect_languages fn F10:342-350 `def detect_languages(files)` called_by=S60
S9 get_git_hash fn F10:353-360 `def get_git_hash(root)` calls=S101?,S312?,S319?,S768? called_by=S60
S10 _indent fn F10:363-365 `def _indent(s)` called_by=S19,S21,S24,S26
S11 _make_symbol fn F10:368-372 `def _make_symbol(f, name, kind, sig, start, end, fuzzy, entry)` called_by=S17,S30
S12 _unparse38 fn F10:378-403 `def _unparse38(node)` called_by=S13
S13 _unparse fn F10:406-410 `def _unparse(node)` calls=S12 called_by=S14,S17
S14 _py_sig fn F10:413-432 `def _py_sig(n)` calls=S13 called_by=S17
S15 _is_main_guard fn F10:435-441 `def _is_main_guard(n)` called_by=S17
S16 _parse_python fn F10:444-447 `def _parse_python(text)` called_by=S17,S46,S50
S17 extract_python_symbols fn F10:450-476 `def extract_python_symbols(f)` calls=S11,S13,S14,S15,S16,S187?,S239? called_by=S61
S18 _skip_string fn F10:482-492 `def _skip_string(s, i)` called_by=S19
S19 _scan_braces fn F10:502-577 `def _scan_braces(lines, start, lc, block_comments, next_start, esc, expr, typed, closers)` calls=S10,S18,S20,S189?,S252?,S333?,S375? called_by=S26
S20 _last_code fn F10:580-585 `def _last_code(lines, start, before)` called_by=S19
S21 _keyword_index fn F10:591-605 `def _keyword_index(lines)` calls=S10 called_by=S22,S30
S22 _scan_keyword fn F10:608-618 `def _scan_keyword(lines, start, index)` calls=S21,S179?,S189?,S220?,S327?,S333?,S375? called_by=S26
S23 _julia_ends fn F10:621-643 `def _julia_ends(lines, starts)` calls=S221?,S328? called_by=S26,S30
S24 _scan_indent fn F10:646-655 `def _scan_indent(lines, start)` calls=S10 called_by=S26
S25 _scan_statement fn F10:663-675 `def _scan_statement(lines, start)` calls=S189?,S333?,S375? called_by=S26
S26 find_block_end fn F10:678-712 `def find_block_end(spec, lines, start, next_start, closers)` calls=S10,S19,S22,S23,S24,S25,S179?,S220?,S327? called_by=S30
S27 _headers fn F10:720-735 `def _headers(spec, lines, visible, i)` calls=S179?,S220?,S246?,S327? called_by=S30
S28 _java_ctors fn F10:738-774 `def _java_ctors(found, lines, visible)` calls=S1 called_by=S30
S29 _sh_blocks fn F10:780-817 `def _sh_blocks(text)` calls=S31,S32,S100?,S189?,S317?,S333?,S375?,S766? called_by=S30
S30 extract_symbols_with_table fn F10:820-874 `def extract_symbols_with_table(f)` calls=S11,S21,S23,S26,S27,S28,S29,S34,S179?,S189?,S220?,S246?,S327?,S333?,S375? called_by=S61
S31 _blank fn F10:889-890 `def _blank(s)` called_by=S29,S32,S33,S34,S37
S32 _blank_extras fn F10:893-958 `def _blank_extras(text, lang)` calls=S31,S100?,S179?,S189?,S220?,S317?,S327?,S333?,S375?,S766? called_by=S29,S34
S33 _strip_csharp fn F10:966-1081 `def _strip_csharp(text, strings)` calls=S31,S100?,S189?,S246?,S252?,S317?,S333?,S375?,S766? called_by=S34
S34 strip_source fn F10:1084-1120 `def strip_source(text, lang, strings)` calls=S31,S32,S33,S100?,S179?,S220?,S317?,S327?,S766? called_by=S30,S47,S50
S35 _call_context fn F10:1126-1135 `def _call_context(body, m)` calls=S100?,S189?,S317?,S333?,S375?,S766? called_by=S47
S36 _hs_pattern fn F10:1149-1160 `def _hs_pattern(clause)` calls=S100?,S317?,S766? called_by=S37
S37 _haskell_calls fn F10:1163-1189 `def _haskell_calls(body, targets)` calls=S31,S36,S100?,S179?,S189?,S220?,S221?,S298?,S317?,S327?,S328?,S333?,S375?,S766? called_by=S43
S38 _sh_data fn F10:1202-1224 `def _sh_data(s, i, end, calls)` calls=S39,S252? called_by=S39
S39 _sh_code fn F10:1227-1321 `def _sh_code(s, i, closer, calls)` calls=S38 called_by=S38,S40
S40 _shell_calls fn F10:1324-1330 `def _shell_calls(body)` calls=S39 called_by=S43
S41 _objc_calls fn F10:1338-1356 `def _objc_calls(body)` calls=S100?,S189?,S317?,S333?,S375?,S766? called_by=S43
S42 _awk_file fn F10:1362-1367 `def _awk_file(text)` calls=S189?,S333?,S375? called_by=S43
S43 _bare_calls fn F10:1370-1384 `def _bare_calls(lang, body, targets, text)` calls=S37,S40,S41,S42 called_by=S47
S44 _dotted fn F10:1387-1393 `def _dotted(node)` called_by=S46
S45 _qualifier fn F10:1396-1400 `def _qualifier(body, m)` calls=S100?,S189?,S317?,S333?,S375?,S766? called_by=S47
S46 _python_calls fn F10:1403-1419 `def _python_calls(text)` calls=S16,S44 called_by=S47
S47 find_calls fn F10:1422-1530 `def find_calls(symbols, imports, extra)` calls=S34,S35,S43,S45,S46,S179?,S187?,S220?,S221?,S239?,S327?,S328? called_by=S61
S48 _stem_name fn F10:1536-1539 `def _stem_name(rel)` called_by=S50
S49 _bound_names fn F10:1542-1562 `def _bound_names(lang, text, m)` calls=S100?,S187?,S189?,S221?,S239?,S298?,S317?,S328?,S333?,S375?,S766? called_by=S50
S50 build_imports fn F10:1565-1785 `def build_imports(files, extra)` calls=S16,S34,S48,S49,S100?,S179?,S187?,S220?,S221?,S239?,S298?,S317?,S327?,S328?,S766? called_by=S61
S51 _cargo_deps fn F10:1795-1848 `def _cargo_deps(lines)` calls=S179?,S187?,S189?,S220?,S239?,S246?,S327?,S333?,S375? called_by=S53
S52 _parse_req fn F10:1851-1858 `def _parse_req(s)` called_by=S53
S53 read_manifests fn F10:1861-1916 `def read_manifests(files)` calls=S51,S52,S179?,S189?,S220?,S327?,S333?,S375? called_by=S61
S54 read_asset_dimensions fn F10:1919-1960 `def read_asset_dimensions(path)` calls=S265? called_by=S61
S55 find_asset_users fn F10:1963-1995 `def find_asset_users(files, assets)` calls=S100?,S179?,S187?,S220?,S221?,S239?,S317?,S327?,S328?,S766? called_by=S61
S56 _is_test fn F10:2001-2002 `def _is_test(rel)` calls=S189?,S333?,S375? called_by=S57
S57 compute_relevance fn F10:2005-2031 `def compute_relevance(files, assets, symbols, imports, asset_users)` calls=S56,S179?,S187?,S220?,S239?,S327? called_by=S61
S58 _ranges fn F10:2037-2045 `def _ranges(prefix, ids)` called_by=S60
S59 _links fn F10:2048-2049 `def _links(d)` called_by=S60
S60 write_map fn F10:2052-2127 `def write_map(cfg, files, assets, symbols, imports, manifests, frel, arel, asset_users, ambiguous)` calls=S6,S8,S9,S58,S59,S174? called_by=S61
S61 main fn F10:2133-2162 `def main(argv)` entry dup calls=S3,S7,S17,S30,S47,S50,S53,S54,S55,S57,S60 called_by=S62
S62 __main__ block F10:2165-2166 `if __name__ == "__main__"` entry calls=S61
S63 fc namespace F12:39-1842 `namespace fc::app` dup
S64 busyCursorProc fn F12:50-58 `LRESULT CALLBACK busyCursorProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,`
S65 refreshCursor fn F12:61-67 `void refreshCursor()` called_by=S110,S111
S66 setWindowTitle fn F12:70-81 `void setWindowTitle(HWND window, const Path& path)` called_by=S109,S113,S132
S67 isValidName fn F12:83-86 `bool isValidName(const std::wstring& name)` called_by=S138,S139
S68 settingsFolder fn F12:89-97 `Path settingsFolder()` called_by=S69,S84,S85
S69 loadTheme fn F12:100-109 `ui::Theme loadTheme()` calls=S68,S179?,S181?,S220?,S222?,S327?,S546?,S754?,S755?,S762? called_by=S100
S70 setMenuTheme fn F12:113-127 `void setMenuTheme(bool dark)` called_by=S106
S71 isSeparator fn F12:129-132 `bool isSeparator(wchar_t c)` dup called_by=S72
S72 withoutTrailingSeparators fn F12:134-140 `Path withoutTrailingSeparators(Path path)` calls=S71,S199?,S254? called_by=S79,S80,S121,S122
S73 quoteArg fn F12:143-150 `std::wstring quoteArg(const Path& path)` calls=S254? called_by=S89,S121
S74 isFile fn F12:152-156 `bool isFile(const Path& path)` called_by=S77,S89,S121
S75 expanded fn F12:158-163 `Path expanded(const wchar_t* text)` called_by=S77,S121
S76 systemFile fn F12:166-171 `Path systemFile(const wchar_t* name)` called_by=S89,S121
S77 findCode fn F12:174-195 `Path findCode()` calls=S74,S75 called_by=S121
S78 launch fn F12:197-208 `bool launch(HWND owner, const Path& exe, const std::wstring& arguments, const Path& directory = {})` called_by=S121
S79 startFolder fn F12:211-230 `Path startFolder(const Path& requested)` calls=S72,S254? called_by=S100
S80 isDownloadsFolder fn F12:233-246 `bool isDownloadsFolder(const Path& folder)` calls=S72,S122,S342 called_by=S81
S81 sortSlot fn F12:249-252 `SortSpec& sortSlot(Tab& tab)` calls=S80 called_by=S113,S126,S130,S131
S82 saveView fn F12:255-260 `void saveView(Tab& tab, const ui::FileList& list)` calls=S480? called_by=S113,S126,S128,S148
S83 restoreView fn F12:262-266 `void restoreView(ui::FileList& list, Tab& tab)` dup called_by=S114
S84 loadSetting fn F12:269-277 `std::wstring loadSetting(const wchar_t* key)` calls=S68,S179?,S181?,S220?,S222?,S327?,S546? called_by=S100
S85 saveSetting fn F12:279-295 `Result<void> saveSetting(const wchar_t* key, const std::wstring& value)` calls=S68,S181?,S215,S222?,S546? called_by=S100,S107
S86 fitsAnsi fn F12:298-307 `bool fitsAnsi(const std::wstring& text)` called_by=S89
S87 ZipJob struct F12:309-313 `struct ZipJob`
S88 zipTimer fn F12:316-332 `void CALLBACK zipTimer(HWND window, UINT, UINT_PTR id, DWORD)`
S89 startZip fn F12:334-407 `Result<void> startZip(HWND window, const std::vector<Path>& items, const Path& clicked,` calls=S73,S74,S76,S86,S213?,S214?,S215,S254? called_by=S121
S90 dt namespace F12:415-415 `namespace dt = ABI::Windows::ApplicationModel::DataTransfer;`
S91 st namespace F12:416-416 `namespace st = ABI::Windows::Storage;`
S92 fnd namespace F12:417-417 `namespace fnd = ABI::Windows::Foundation;`
S93 ShareItems class F12:420-469 `class ShareItems final : public Microsoft::WRL::RuntimeClass<`
S94 ShareState struct F12:473-483 `struct ShareState`
S95 finishShare fn F12:485-497 `void finishShare(const std::shared_ptr<ShareState>& state, HRESULT hr)` calls=S342,S610?,S611? called_by=S96,S97
S96 shareNext fn F12:500-532 `void shareNext(std::shared_ptr<ShareState> state, size_t index)` calls=S95,S254?,S342,S610?,S611? called_by=S97
S97 shareItems fn F12:535-601 `Result<void> shareItems(HWND owner, const std::vector<Path>& paths)` calls=S95,S96,S213?,S214?,S215,S254?,S342,S609,S610?,S611? called_by=S121
S98 showShellMenu fn F12:605-691 `Result<void> showShellMenu(ui::MainWindow& window, const std::vector<Path>& paths, POINT at)` calls=S122,S213?,S214?,S215,S254?,S609,S610?,S611? called_by=S121
S99 ~App method F12:695-713 `App::~App()` calls=S141,S156
S100 start method F12:715-894 `Result<void> App::start(HINSTANCE instance, int showCommand, const Path& folder)` dup calls=S69,S79,S84,S85,S106,S108,S113,S115,S117,S118,S119,S120,S121,S123,S125,S126,S127,S128,S129,S130,S134,S136,S137,S138,S139,S140,S144,S145,S146,S147,S148,S149,S150,S151,S152,S154,S213?,S214?,S237?,S241?,S242?,S243?,S245?,S246?,S254?,S432?,S475?,S502?,S504?,S563?,S566?,S567?,S590?,S622?,S623?,S639?,S683?,S753?,S754? called_by=S29?,S32?,S33?,S34?,S35?,S36?,S37?,S41?,S45?,S49?,S50?,S55?,S121,S471?,S637?
S101 run method F12:896-949 `int App::run()` dup calls=S102,S103?,S104,S105?,S107,S135,S390?,S479?,S563?,S590?,S622?,S639? called_by=S9?,S153?
S102 TranslateAcceleratorW method F12:905-907 `TranslateAcceleratorW(window_.handle(), fileAccelerators_, &message))` called_by=S101
S103 GetFocus method F12:910-913 `GetFocus() == window_.fileList().handle())` dup calls=S135 called_by=S101?,S425?,S489?,S490?,S566?,S660?,S705?,S740?,S741?
S104 GetKeyState method F12:917-920 `GetKeyState(VK_SHIFT) < 0 && GetKeyState(VK_MENU) >= 0)` calls=S107 called_by=S101,S423,S519
S105 GetFocus method F12:939-944 `GetFocus() == window_.fileList().handle())` dup calls=S479?,S563?,S590?,S622?,S639? called_by=S101?,S425?,S489?,S490?,S566?,S660?,S705?,S740?,S741?
S106 setTheme method F12:951-978 `void App::setTheme(const ui::Theme& theme)` dup calls=S70,S573? called_by=S100,S107,S572?,S573?
S107 toggleTheme method F12:980-986 `void App::toggleTheme()` calls=S85,S106,S123,S753?,S754? called_by=S101,S104
S108 navigateTo method F12:988-996 `void App::navigateTo(Path path)` dup calls=S109,S132,S196?,S241?,S242? called_by=S100,S119,S120
S109 loadFolder method F12:998-1031 `void App::loadFolder(const Path& path, std::function<void()> onLoaded,` calls=S66,S125,S150,S265?,S292?,S385?,S476?,S566? called_by=S108,S115,S116,S117,S118,S126
S110 loadingTimer method F12:1033-1042 `void CALLBACK App::loadingTimer(HWND hwnd, UINT, UINT_PTR id, DWORD)` calls=S65,S476?
S111 clearLoadingState method F12:1044-1050 `void App::clearLoadingState()` calls=S65 called_by=S112,S113
S112 cancelLoad method F12:1052-1057 `void App::cancelLoad()` calls=S111 called_by=S127,S128,S148
S113 finishLoad method F12:1059-1097 `void App::finishLoad(size_t id, LPARAM data)` calls=S66,S81,S82,S111,S114,S123,S125,S150,S237?,S241?,S242?,S385?,S421?,S476?,S477? called_by=S100
S114 showListing method F12:1099-1108 `void App::showListing(Tab& tab)` calls=S83,S474?,S475? called_by=S113,S131,S150
S115 refreshFolder method F12:1110-1115 `void App::refreshFolder()` calls=S109,S237?,S241?,S242? called_by=S100,S121,S122,S154
S116 reloadIfStale method F12:1117-1123 `void App::reloadIfStale()` calls=S109,S237?,S241?,S242? called_by=S127,S128
S117 goBack method F12:1125-1137 `void App::goBack()` calls=S109,S132,S197?,S199?,S200?,S241?,S242? called_by=S100
S118 goForward method F12:1139-1151 `void App::goForward()` calls=S109,S132,S198?,S199?,S200?,S241?,S242? called_by=S100
S119 goUp method F12:1153-1163 `void App::goUp()` calls=S108,S202?,S237?,S241?,S242? called_by=S100
S120 openEntry method F12:1165-1181 `void App::openEntry(const FileEntry& entry)` calls=S108,S123 called_by=S100,S121
S121 showContextMenu method F12:1183-1339 `void App::showContextMenu(POINT screen, const FileEntry* entry)` dup calls=S72,S73,S74,S75,S76,S77,S78,S89,S97,S98,S100,S115,S120,S122,S123,S126,S134,S135,S136,S137,S138,S139,S152,S187?,S237?,S239?,S241?,S242?,S254,S440?,S479?,S563?,S590?,S610?,S611?,S622?,S639?,S684? called_by=S100
S122 _wcsicmp method F12:1311-1314 `_wcsicmp(withoutTrailingSeparators(tabs_.active().currentPath()).c_str(), folder.c_str()) == 0)` calls=S72,S115,S237?,S241?,S242? called_by=S80,S98,S121,S461,S481
S123 showError method F12:1341-1348 `void App::showError(const std::wstring& message, unsigned long win32)` calls=S563?,S590?,S622?,S639?,S753?,S754? called_by=S100,S107,S113,S120,S121,S135,S138,S139,S144,S145,S146,S147,S154
S124 updateNavigationState method F12:1350-1356 `void App::updateNavigationState()` calls=S125,S197?,S198?,S201?,S202?,S241?,S242?,S564? called_by=S132
S125 updateCommandState method F12:1358-1375 `void App::updateCommandState()` calls=S415?,S421?,S475?,S477?,S504? called_by=S100,S109,S113,S124,S134,S148,S149,S150
S126 newTab method F12:1377-1389 `void App::newTab(Path path)` calls=S81,S82,S109,S130,S131,S132,S133,S187?,S237?,S238?,S239?,S241?,S242?,S246?,S421?,S477? called_by=S100,S121
S127 closeTab method F12:1391-1408 `void App::closeTab(size_t index)` calls=S112,S116,S131,S133,S150,S240?,S245?,S246? called_by=S100
S128 selectTab method F12:1410-1422 `void App::selectTab(size_t index)` calls=S82,S112,S116,S130,S131,S150,S241?,S242?,S244?,S245?,S246? called_by=S100,S129
S129 nextTab method F12:1424-1429 `void App::nextTab()` calls=S128,S245?,S246? called_by=S100
S130 saveActiveSort method F12:1431-1436 `void App::saveActiveSort()` calls=S81,S241?,S242?,S246? called_by=S100,S126,S128
S131 showActiveTab method F12:1438-1446 `void App::showActiveTab()` calls=S81,S114,S132,S237?,S241?,S242?,S385?,S421?,S477?,S566? called_by=S126,S127,S128
S132 finishNavigation method F12:1448-1455 `void App::finishNavigation()` calls=S66,S124,S133,S237?,S238?,S241?,S242?,S681? called_by=S108,S117,S118,S126,S131
S133 refreshTabStrip method F12:1457-1465 `void App::refreshTabStrip()` calls=S186?,S243?,S245?,S246?,S720? called_by=S126,S127,S132,S148,S150
S134 copySelection method F12:1467-1476 `void App::copySelection(bool cut)` calls=S125,S479? called_by=S100,S121
S135 copyAsPath method F12:1478-1490 `void App::copyAsPath()` calls=S123,S347?,S479? called_by=S101,S103,S121
S136 paste method F12:1492-1502 `void App::paste()` calls=S153,S237?,S241?,S242? called_by=S100,S121
S137 deleteSelection method F12:1504-1514 `void App::deleteSelection()` calls=S153,S479? called_by=S100,S121
S138 renameSelection method F12:1516-1538 `void App::renameSelection()` calls=S67,S123,S153,S254?,S479?,S554? called_by=S100,S121
S139 newFolder method F12:1540-1558 `void App::newFolder()` calls=S67,S123,S153,S237?,S241?,S242?,S554? called_by=S100,S121
S140 dropFiles method F12:1560-1571 `void App::dropFiles(std::vector<Path> paths, DWORD effect, const Path& destination)` calls=S153 called_by=S100
S141 stopSearchWorker method F12:1573-1581 `void App::stopSearchWorker()` calls=S332?,S374? called_by=S99,S148
S142 makeSearchEngine method F12:1583-1593 `std::unique_ptr<SearchEngine> App::makeSearchEngine(const Path& root)` calls=S143,S254?,S330?,S360? called_by=S148
S143 indexSlot method F12:1595-1602 `std::shared_ptr<platform::MftIndexSlot> App::indexSlot(wchar_t drive)` called_by=S142,S144
S144 buildIndex method F12:1604-1644 `void App::buildIndex()` calls=S123,S143,S163,S221?,S237?,S241?,S242?,S254?,S328?,S331?,S360?,S361? called_by=S100
S145 finishIndexBuild method F12:1646-1659 `void App::finishIndexBuild(WPARAM count, LPARAM failure)` calls=S123,S563?,S590?,S622?,S639?,S753?,S754? called_by=S100
S146 mapProject method F12:1661-1680 `void App::mapProject()` calls=S123,S202?,S237?,S241?,S242?,S292?,S346?,S350?,S416? called_by=S100
S147 finishProjectMap method F12:1682-1692 `void App::finishProjectMap(LPARAM data)` calls=S123,S348?,S416? called_by=S100
S148 startSearch method F12:1694-1741 `void App::startSearch(const std::wstring& query)` calls=S82,S112,S125,S133,S141,S142,S179?,S189?,S220?,S237?,S241?,S242?,S254?,S327?,S333?,S375?,S474?,S566? called_by=S100
S149 addSearchHits method F12:1743-1754 `void App::addSearchHits(size_t id, std::vector<FileEntry>* hits)` calls=S125,S474? called_by=S100
S150 endSearch method F12:1756-1772 `void App::endSearch()` calls=S114,S125,S133,S238?,S241?,S242?,S332?,S374? called_by=S100,S109,S113,S127,S128,S151
S151 cancelSearch method F12:1774-1779 `void App::cancelSearch()` calls=S150,S255?,S655? called_by=S100
S152 undoLast method F12:1781-1792 `void App::undoLast()` calls=S153,S255?,S655? called_by=S100,S121
S153 runOperation method F12:1794-1808 `void App::runOperation(FileOp op, const wchar_t* text)` calls=S101?,S179?,S220?,S327?,S563?,S590?,S622?,S639? called_by=S136,S137,S138,S139,S140,S152
S154 finishOperation method F12:1810-1840 `void App::finishOperation()` calls=S115,S123,S255?,S624?,S655? called_by=S100
S155 fc namespace F13:26-126 `namespace fc::app` dup
S156 App class F13:28-124 `class App` called_by=S99
S157 RunningOp struct F13:42-45 `struct RunningOp`
S158 wWinMain fn F14:11-47 `int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand)` calls=S610?,S611?
S159 fc namespace F15:6-16 `namespace fc::blink` dup
S160 log fn F15:7-15 `inline void log(const wchar_t* what, long long a = 0, long long b = 0, long long c = 0)`
S161 fc namespace F16:5-23 `namespace fc` dup
S162 ErrorCode enum F16:7-15 `enum class ErrorCode`
S163 Error struct F16:17-21 `struct Error` called_by=S144,S215,S263?,S308,S406
S164 fc namespace F17:6-17 `namespace fc` dup
S165 FileEntry struct F17:8-15 `struct FileEntry`
S166 fc namespace F18:8-29 `namespace fc` dup
S167 FileOpKind enum F18:10-10 `enum class FileOpKind { Copy, Move, Delete, Rename, NewFolder, Undo };`
S168 UndoItem struct F18:14-17 `struct UndoItem`
S169 FileOp struct F18:19-27 `struct FileOp`
S170 fc namespace F19:8-15 `namespace fc` dup
S171 Listing struct F19:10-13 `struct Listing`
S172 fc namespace F20:9-65 `namespace fc` dup
S173 logPath fn F20:15-25 `const std::wstring& logPath()` called_by=S174
S174 write method F20:33-63 `void Log::write(const wchar_t* level, std::wstring_view text)` calls=S173,S254? called_by=S60?,S178?,S180?,S223?,S789?
S175 fc namespace F21:5-17 `namespace fc` dup
S176 Log class F21:7-15 `class Log`
S177 fc namespace F22:11-99 `namespace fc` dup
S178 put fn F22:19-22 `void put(std::ofstream& out, T value)` dup calls=S174? called_by=S768?
S179 get fn F22:25-29 `bool get(std::ifstream& in, T& value)` dup calls=S265? called_by=S5?,S22?,S26?,S27?,S30?,S32?,S34?,S37?,S47?,S50?,S51?,S53?,S55?,S57?,S69?,S84?,S148?,S153?,S181
S180 save method F22:33-57 `Result<void> MftCache::save(const MftIndex& index, Path file)` dup calls=S174?,S213?,S214?,S215,S243?,S254? called_by=S331?
S181 load method F22:59-97 `Result<MftIndex> MftCache::load(Path file)` dup calls=S179,S186?,S187?,S213?,S214?,S215,S239?,S265? called_by=S69?,S84?,S85?,S311?,S327?,S333?,S375?,S420?,S464?,S570?,S686?,S690?,S692?,S694?
S182 fc namespace F23:7-17 `namespace fc` dup
S183 MftCache class F23:11-15 `class MftCache`
S184 fc namespace F24:6-103 `namespace fc` dup
S185 isRoot fn F24:13-16 `bool isRoot(uint64_t ref)` called_by=S188
S186 reserve method F24:20-24 `void MftIndex::reserve(size_t count)` called_by=S133?,S181?,S461?,S600?
S187 add method F24:26-30 `void MftIndex::add(MftRecord record)` dup calls=S254? called_by=S17?,S47?,S49?,S50?,S51?,S55?,S57?,S121?,S126?,S181?,S361?,S781?,S783?
S188 fullPath method F24:32-69 `Path MftIndex::fullPath(size_t recordIndex) const` calls=S185,S252?,S254? called_by=S333?
S189 search method F24:71-101 `std::vector<size_t> MftIndex::search(std::wstring_view query, size_t maxHits) const` dup calls=S252?,S254? called_by=S19?,S22?,S25?,S29?,S30?,S32?,S33?,S35?,S37?,S41?,S42?,S45?,S49?,S51?,S53?,S56?,S148?
S190 fc namespace F25:12-51 `namespace fc` dup
S191 MftRecord struct F25:14-21 `struct MftRecord` called_by=S782?
S192 MftIndex class F25:25-49 `class MftIndex` called_by=S781?,S783?
S193 fc namespace F26:5-93 `namespace fc` dup
S194 isSeparator fn F26:9-12 `bool isSeparator(wchar_t c)` dup called_by=S202
S195 isDrive fn F26:14-17 `bool isDrive(const Path& path)` calls=S254? called_by=S202
S196 visit method F26:21-31 `void Navigator::visit(Path path)` calls=S254? called_by=S108?,S239?
S197 canBack method F26:33-36 `bool Navigator::canBack() const` called_by=S117?,S124?,S199
S198 canForward method F26:38-41 `bool Navigator::canForward() const` calls=S254? called_by=S118?,S124?,S200
S199 back method F26:43-49 `Path Navigator::back()` calls=S197,S201 called_by=S72?,S117?,S118?,S202?,S239?,S253?,S265?,S319?,S324?,S333?,S370?,S375?,S393?,S671?,S767?
S200 forward method F26:51-57 `Path Navigator::forward()` calls=S198,S201 called_by=S117?,S118?
S201 current method F26:59-62 `Path Navigator::current() const` called_by=S124?,S199,S200,S237?
S202 parent method F26:64-91 `std::optional<Path> Navigator::parent(const Path& path)` calls=S194,S195,S199?,S254? called_by=S119?,S124?,S146?
S203 fc namespace F27:9-32 `namespace fc` dup
S204 Navigator class F27:11-30 `class Navigator`
S205 fc namespace F28:10-21 `namespace fc` dup
S206 OpJob struct F28:14-19 `struct OpJob`
S207 fc namespace F29:5-9 `namespace fc` dup
S208 fc namespace F30:11-88 `namespace fc` dup
S209 Result method F30:17-17 `Result(const T& value) : data_(std::in_place_index<0>, value) {}` dup
S210 Result method F30:18-18 `Result(T&& value) : data_(std::in_place_index<0>, std::move(value)) {}` dup
S211 Result method F30:19-19 `Result(Error error) : data_(std::in_place_index<1>, std::move(error)) {}` dup
S212 Result method F30:55-55 `Result(Error error) : data_(std::in_place_index<1>, std::move(error)) {}` dup
S213 Ok fn F30:72-75 `Result<std::remove_cvref_t<T>> Ok(T&& value)` dup called_by=S89?,S97?,S98?,S100?,S180?,S181?,S222?,S223?,S265?,S291?,S311?,S355?,S361?,S383?,S411?,S471?,S529?,S562?,S602?,S621?,S650?,S677?,S718?
S214 Ok fn F30:77-80 `inline Result<void> Ok()` dup called_by=S89?,S97?,S98?,S100?,S180?,S181?,S222?,S223?,S265?,S291?,S311?,S355?,S361?,S383?,S411?,S471?,S529?,S562?,S602?,S621?,S650?,S677?,S718?
S215 Fail fn F30:83-86 `inline Error Fail(ErrorCode code, std::wstring message, unsigned long win32 = 0)` calls=S163 called_by=S85,S89,S97,S98,S180,S181,S222,S223,S263,S265,S291,S308,S311,S331,S355,S361,S383,S406,S471,S529,S562,S602,S621,S650,S677,S718
S216 fc namespace F31:9-23 `namespace fc` dup
S217 SearchEngine class F31:11-21 `class SearchEngine`
S218 fc namespace F32:8-77 `namespace fc` dup
S219 trim fn F32:14-19 `std::wstring trim(const std::wstring& text)` called_by=S222
S220 get method F32:23-26 `std::wstring Settings::get(const std::wstring& key, const std::wstring& defaultValue) const` dup calls=S252? called_by=S5?,S22?,S26?,S27?,S30?,S32?,S34?,S37?,S47?,S50?,S51?,S53?,S55?,S57?,S69?,S84?,S148?,S153?
S221 set method F32:28-30 `void Settings::set(const std::wstring& key, const std::wstring& value)` dup called_by=S23?,S37?,S47?,S49?,S50?,S55?,S144?
S222 load method F32:32-58 `Result<Settings> Settings::load(Path file)` dup calls=S213?,S214?,S215,S219,S252?,S254?,S366? called_by=S69?,S84?,S85?,S311?,S327?,S333?,S375?,S420?,S464?,S570?,S686?,S690?,S692?,S694?
S223 save method F32:60-75 `Result<void> Settings::save(Path file) const` dup calls=S174?,S213?,S214?,S215,S254?,S365? called_by=S331?
S224 fc namespace F33:9-23 `namespace fc` dup
S225 Settings class F33:11-21 `class Settings`
S226 fc namespace F34:7-69 `namespace fc` dup
S227 compareNoCase fn F34:12-23 `int compareNoCase(std::wstring_view a, std::wstring_view b)` calls=S254? called_by=S230
S228 compareNumbers fn F34:25-28 `int compareNumbers(uint64_t a, uint64_t b)` called_by=S230
S229 extensionOf fn F34:30-37 `std::wstring_view extensionOf(std::wstring_view name)` dup called_by=S230
S230 sortEntries fn F34:41-67 `void sortEntries(std::vector<FileEntry>& entries, SortSpec spec)` calls=S227,S228,S229 called_by=S503
S231 fc namespace F35:7-21 `namespace fc` dup
S232 SortColumn enum F35:9-9 `enum class SortColumn { Name, Size, Modified, Type };`
S233 SortDirection enum F35:10-10 `enum class SortDirection { Asc, Desc };`
S234 SortSpec struct F35:12-16 `struct SortSpec`
S235 fc namespace F36:5-92 `namespace fc` dup
S236 isSeparator fn F36:9-11 `bool isSeparator(wchar_t c)` dup called_by=S238
S237 currentPath method F36:15-17 `Path Tab::currentPath() const` calls=S201? called_by=S100?,S113?,S115?,S116?,S119?,S121?,S122?,S126?,S131?,S132?,S136?,S139?,S144?,S146?,S148?,S238
S238 setTitleFromPath method F36:19-39 `void Tab::setTitleFromPath()` calls=S236,S237,S254? called_by=S126?,S132?,S150?
S239 add method F36:41-51 `Tab& TabSet::add(Path path)` dup calls=S196?,S199?,S254? called_by=S17?,S47?,S49?,S50?,S51?,S55?,S57?,S121?,S126?,S181?,S361?,S781?,S783?
S240 close method F36:53-64 `void TabSet::close(size_t index)` calls=S254? called_by=S127?
S241 active method F36:66-68 `Tab& TabSet::active()` dup called_by=S100?,S108?,S113?,S115?,S116?,S117?,S118?,S119?,S121?,S122?,S124?,S126?,S128?,S130?,S131?,S132?,S136?,S139?,S144?,S146?,S148?,S150?
S242 active method F36:70-72 `const Tab& TabSet::active() const` dup called_by=S100?,S108?,S113?,S115?,S116?,S117?,S118?,S119?,S121?,S122?,S124?,S126?,S128?,S130?,S131?,S132?,S136?,S139?,S144?,S146?,S148?,S150?
S243 at method F36:74-76 `Tab& TabSet::at(size_t index)` called_by=S100?,S133?,S180?,S333?
S244 setActive method F36:78-82 `void TabSet::setActive(size_t index)` calls=S254? called_by=S128?
S245 activeIndex method F36:84-86 `size_t TabSet::activeIndex() const` called_by=S100?,S127?,S128?,S129?,S133?
S246 count method F36:88-90 `size_t TabSet::count() const` calls=S254? called_by=S27?,S30?,S33?,S51?,S100?,S126?,S127?,S128?,S129?,S130?,S133?
S247 fc namespace F37:15-57 `namespace fc` dup
S248 ViewState struct F37:17-20 `struct ViewState`
S249 Tab struct F37:22-36 `struct Tab`
S250 TabSet class F37:40-55 `class TabSet`
S251 fc namespace F38:5-52 `namespace fc` dup
S252 find method F38:7-21 `std::shared_ptr<const ThumbnailImage> ThumbnailCache::find(const Path& path, uint64_t modified)` called_by=S19?,S33?,S38?,S188?,S189?,S220?,S222?,S253?,S375?,S442?,S450?,S485?,S486?,S488?,S489?,S490?,S683?
S253 put method F38:23-37 `void ThumbnailCache::put(const Path& path, uint64_t modified, ThumbnailImage image)` dup calls=S199?,S252?,S254? called_by=S768?
S254 size method F38:39-43 `size_t ThumbnailCache::size() const` called_by=S72?,S73?,S79?,S89?,S96?,S97?,S98?,S100?,S121,S138?,S142?,S144?,S148?,S174?,S180?,S187?,S188?,S189?,S195?,S196?,S198?,S202?,S222?,S223?,S227?,S238?,S239?,S240?,S244?,S246?,S253?,S277?,S310?,S326?,S333?,S347?,S348?,S361?,S365?,S366?,S371?,S379?,S381?,S393?,S394?,S395?,S397?,S409?,S411?,S433?,S437?,S441?,S442?,S450?,S453?,S461?,S465?,S469?,S471?,S474?,S480?,S481?,S482?,S483?,S485?,S486?,S488?,S489?,S490?,S500?,S505?,S511?,S513?,S594?,S597?,S599?,S600?,S632?,S672?,S682?,S683?,S686?,S688?,S690?,S693?,S695?,S697?,S698?,S703?,S704?,S705?,S720?,S723?,S724?,S727?,S730?,S731?,S740?,S741?,S742?,S749?,S767?,S785?,S786?,S789?,S792?
S255 clear method F38:45-50 `void ThumbnailCache::clear()` dup called_by=S151?,S152?,S154?,S296?,S301?,S302?,S385?,S440?,S474?,S475?,S481?,S502?,S519?,S683?,S767?
S256 fc namespace F39:13-46 `namespace fc` dup
S257 ThumbnailImage struct F39:16-21 `struct ThumbnailImage` called_by=S787?
S258 ThumbnailCache class F39:24-44 `class ThumbnailCache` dup
S259 ThumbnailCache method F39:26-26 `explicit ThumbnailCache(size_t maxEntries = 500) : maxEntries_(maxEntries) {}` dup
S260 Entry struct F39:34-38 `struct Entry`
S261 fc namespace F40:7-94 `namespace fc::platform` dup
S262 combine fn F40:11-14 `uint64_t combine(DWORD high, DWORD low)` dup called_by=S265
S263 mapError fn F40:16-31 `fc::Error mapError(DWORD code, const fc::Path& folder)` calls=S163?,S215 called_by=S265
S264 isExistingDirectory fn F40:33-37 `bool isExistingDirectory(const fc::Path& folder)` called_by=S265
S265 read method F40:42-92 `fc::Result<fc::Listing> DirectoryReader::read(const fc::Path& folder)` calls=S199?,S213?,S214?,S215,S262,S263,S264 called_by=S4?,S7?,S54?,S109?,S179?,S181?,S791?,S792?
S266 fc namespace F41:7-14 `namespace fc::platform` dup
S267 DirectoryReader class F41:9-12 `class DirectoryReader`
S268 fc namespace F42:8-182 `namespace fc::platform` dup
S269 isSupported fn F42:14-18 `bool isSupported(const FORMATETC* format)` called_by=S278,S280
S270 DragSource method F42:22-22 `DragSource::DragSource(std::vector<Path> paths) : paths_(std::move(paths)) {}` dup called_by=S271
S271 startDrag method F42:24-36 `DWORD DragSource::startDrag(const std::vector<Path>& paths)` calls=S270,S274? called_by=S509?
S272 QueryInterface method F42:38-53 `HRESULT DragSource::QueryInterface(REFIID riid, void** object)` dup calls=S273
S273 AddRef method F42:55-58 `ULONG DragSource::AddRef()` dup called_by=S272
S274 Release method F42:60-67 `ULONG DragSource::Release()` dup called_by=S271?,S355?,S510?,S737?
S275 QueryContinueDrag method F42:69-78 `HRESULT DragSource::QueryContinueDrag(BOOL escapePressed, DWORD keyState)`
S276 GiveFeedback method F42:80-83 `HRESULT DragSource::GiveFeedback(DWORD)`
S277 buildDropFiles method F42:85-111 `HGLOBAL DragSource::buildDropFiles() const` calls=S254? called_by=S278
S278 GetData method F42:113-130 `HRESULT DragSource::GetData(FORMATETC* format, STGMEDIUM* medium)` calls=S269,S277 called_by=S296?
S279 GetDataHere method F42:132-135 `HRESULT DragSource::GetDataHere(FORMATETC*, STGMEDIUM*)`
S280 QueryGetData method F42:137-140 `HRESULT DragSource::QueryGetData(FORMATETC* format)` calls=S269
S281 GetCanonicalFormatEtc method F42:142-148 `HRESULT DragSource::GetCanonicalFormatEtc(FORMATETC*, FORMATETC* out)`
S282 SetData method F42:150-153 `HRESULT DragSource::SetData(FORMATETC*, STGMEDIUM*, BOOL)`
S283 EnumFormatEtc method F42:155-165 `HRESULT DragSource::EnumFormatEtc(DWORD direction, IEnumFORMATETC** result)`
S284 DAdvise method F42:167-170 `HRESULT DragSource::DAdvise(FORMATETC*, DWORD, IAdviseSink*, DWORD*)`
S285 DUnadvise method F42:172-175 `HRESULT DragSource::DUnadvise(DWORD)`
S286 EnumDAdvise method F42:177-180 `HRESULT DragSource::EnumDAdvise(IEnumSTATDATA**)`
S287 fc namespace F43:11-50 `namespace fc::platform` dup
S288 DragSource class F43:14-48 `class DragSource final : public IDropSource, public IDataObject` dup
S289 fc namespace F44:8-166 `namespace fc::platform` dup
S290 create method F44:10-13 `DropTarget* DropTarget::create()` dup calls=S304
S291 attach method F44:15-23 `Result<void> DropTarget::attach(HWND hwnd)` calls=S213?,S214?,S215,S610?,S611? called_by=S471?,S718?
S292 detach method F44:25-34 `void DropTarget::detach()` called_by=S109?,S146?,S510?,S737?
S293 QueryInterface method F44:36-48 `HRESULT DropTarget::QueryInterface(REFIID riid, void** object)` dup calls=S294
S294 AddRef method F44:50-53 `ULONG DropTarget::AddRef()` dup called_by=S293
S295 Release method F44:55-62 `ULONG DropTarget::Release()` dup called_by=S355?,S510?,S737?
S296 readPaths method F44:64-87 `bool DropTarget::readPaths(IDataObject* data)` calls=S255?,S278?,S610?,S611?,S655? called_by=S299,S302
S297 chooseEffect method F44:89-107 `DWORD DropTarget::chooseEffect(DWORD keyState, DWORD allowed) const` called_by=S298
S298 update method F44:109-117 `void DropTarget::update(DWORD keyState, POINTL point, DWORD* effect)` calls=S297 called_by=S37?,S49?,S50?,S299,S300,S302
S299 DragEnter method F44:119-124 `HRESULT DropTarget::DragEnter(IDataObject* data, DWORD keyState, POINTL point, DWORD* effect)` calls=S296,S298
S300 DragOver method F44:126-130 `HRESULT DropTarget::DragOver(DWORD keyState, POINTL point, DWORD* effect)` calls=S298
S301 DragLeave method F44:132-140 `HRESULT DropTarget::DragLeave()` calls=S255?,S655?
S302 Drop method F44:142-164 `HRESULT DropTarget::Drop(IDataObject* data, DWORD keyState, POINTL point, DWORD* effect)` calls=S255?,S296,S298,S655?
S303 fc namespace F45:13-58 `namespace fc::platform` dup
S304 DropTarget class F45:17-56 `class DropTarget final : public IDropTarget` called_by=S290
S305 fc namespace F46:12-220 `namespace fc::platform` dup
S306 ComScope class F46:18-33 `class ComScope` dup
S307 ComScope method F46:20-20 `ComScope() : hr_(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)) {}` dup
S308 hresultError fn F46:35-47 `Error hresultError(HRESULT hr, const wchar_t* what)` calls=S163,S215 called_by=S311
S309 queueItems fn F46:49-86 `HRESULT queueItems(IFileOperation* fileOp, const FileOp& op, IShellItem* destination)` calls=S609,S610?,S611? called_by=S311
S310 queueUndo fn F46:92-132 `HRESULT queueUndo(IFileOperation* fileOp, const FileOp& op, size_t& skipped)` calls=S254?,S342,S609,S610?,S611? called_by=S311
S311 execute fn F46:134-210 `Result<void> execute(const FileOp& op, OpJob& job, HWND owner)` calls=S181?,S213?,S214?,S215,S222?,S308,S309,S310,S340?,S341?,S342,S546?,S609,S610?,S611? called_by=S312
S312 run method F46:214-218 `void FileOps::run(const FileOp& op, OpJob& job, HWND owner)` dup calls=S311 called_by=S9?
S313 fc namespace F47:8-16 `namespace fc::platform` dup
S314 FileOps class F47:10-14 `class FileOps`
S315 fc namespace F48:7-60 `namespace fc::platform` dup
S316 ~FolderSizeJob method F48:9-11 `FolderSizeJob::~FolderSizeJob()` calls=S318,S321
S317 start method F48:13-19 `void FolderSizeJob::start(Path folder, HWND target, UINT message)` dup calls=S318,S319 called_by=S29?,S32?,S33?,S34?,S35?,S36?,S37?,S41?,S45?,S49?,S50?,S55?,S471?,S637?
S318 stop method F48:21-24 `void FolderSizeJob::stop()` called_by=S316,S317,S638?
S319 run method F48:26-58 `void FolderSizeJob::run(Path folder, HWND target, UINT message)` dup calls=S199? called_by=S9?,S317
S320 fc namespace F49:10-32 `namespace fc::platform` dup
S321 FolderSizeJob class F49:15-30 `class FolderSizeJob` called_by=S316
S322 fc namespace F50:5-13 `namespace fc` dup
S323 fc namespace F51:11-145 `namespace fc::platform` dup
S324 cacheFolder fn F51:14-29 `Path cacheFolder()` calls=S199? called_by=S329,S331
S325 upper fn F51:31-34 `wchar_t upper(wchar_t c)` called_by=S326,S329,S333
S326 isUnder fn F51:36-47 `bool isUnder(const Path& path, const Path& folder)` calls=S254?,S325 called_by=S333
S327 get method F51:51-62 `std::shared_ptr<const MftIndex> MftIndexSlot::get()` dup calls=S181?,S222?,S329?,S546? called_by=S5?,S22?,S26?,S27?,S30?,S32?,S34?,S37?,S47?,S50?,S51?,S53?,S55?,S57?,S69?,S84?,S148?,S153?,S333?
S328 set method F51:64-69 `void MftIndexSlot::set(std::shared_ptr<const MftIndex> index)` dup called_by=S23?,S37?,S47?,S49?,S50?,S55?,S144?
S329 cachePath method F51:71-78 `Path MftSearch::cachePath(wchar_t drive)` calls=S324,S325 called_by=S327?,S330,S331
S330 hasCache method F51:80-88 `bool MftSearch::hasCache(wchar_t drive)` calls=S329 called_by=S142?
S331 saveCache method F51:90-100 `Result<void> MftSearch::saveCache(const MftIndex& index)` calls=S180?,S215,S223?,S324,S329 called_by=S144?
S332 cancel method F51:102-106 `void MftSearch::cancel()` dup called_by=S141?,S150?
S333 search method F51:108-143 `void MftSearch::search(Path root, std::wstring query, std::function<void(const FileEntry&)> onHit)` dup calls=S181?,S188?,S199?,S222?,S243?,S254?,S325,S326,S327?,S546? called_by=S19?,S22?,S25?,S29?,S30?,S32?,S33?,S35?,S37?,S41?,S42?,S45?,S49?,S51?,S53?,S56?,S148?
S334 fc namespace F52:13-50 `namespace fc::platform` dup
S335 MftIndexSlot class F52:16-29 `class MftIndexSlot` dup
S336 MftIndexSlot method F52:18-18 `explicit MftIndexSlot(wchar_t drive) : drive_(drive) {}` dup
S337 MftSearch class F52:32-48 `class MftSearch final : public SearchEngine` dup
S338 MftSearch method F52:34-34 `explicit MftSearch(std::shared_ptr<MftIndexSlot> slot) : slot_(std::move(slot)) {}` dup
S339 fc namespace F53:14-105 `namespace fc::platform` dup
S340 OpProgressSink class F53:18-103 `class OpProgressSink final : public IFileOperationProgressSink` dup called_by=S311?
S341 OpProgressSink method F53:20-20 `OpProgressSink(OpJob& job, HWND owner) : job_(job), owner_(owner) {}` dup called_by=S311?
S342 SUCCEEDED method F53:83-92 `SUCCEEDED(SHGetIDListFromObject(now, &pidl)))` called_by=S80,S95,S96,S97,S310,S311,S354,S674,S686,S690,S768
S343 fc namespace F54:7-139 `namespace fc::platform` dup
S344 exeFolder fn F54:12-21 `Path exeFolder()` called_by=S346
S345 setClipboard fn F54:24-36 `bool setClipboard(HWND owner, UINT format, HGLOBAL memory)` called_by=S347,S348
S346 buildProjectMap fn F54:40-99 `ProjectMap buildProjectMap(const Path& folder, bool keepInFolder)` calls=S344,S350 called_by=S146?
S347 copyToClipboard fn F54:101-116 `bool copyToClipboard(HWND owner, const std::wstring& text)` calls=S254?,S345 called_by=S135?
S348 copyFileToClipboard fn F54:118-137 `bool copyFileToClipboard(HWND owner, const Path& file)` calls=S254?,S345 called_by=S147?
S349 fc namespace F55:9-25 `namespace fc::platform` dup
S350 ProjectMap struct F55:11-14 `struct ProjectMap` called_by=S146?,S346
S351 fc namespace F56:5-13 `namespace fc` dup
S352 fc namespace F57:11-106 `namespace fc::platform` dup
S353 ComScope struct F57:16-25 `struct ComScope` dup
S354 ComScope method F57:18-18 `ComScope() : uninitialize(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {}` dup calls=S342
S355 make method F57:29-104 `Result<ThumbnailImage> ThumbnailJob::make(const Path& path, int size)` calls=S213?,S214?,S215,S274?,S295?,S609,S610?,S611? called_by=S768?
S356 fc namespace F58:7-16 `namespace fc::platform` dup
S357 ThumbnailJob class F58:9-14 `class ThumbnailJob`
S358 fc namespace F59:13-122 `namespace fc::platform` dup
S359 VolumeHandle struct F59:18-26 `struct VolumeHandle`
S360 isElevated method F59:30-41 `bool UsnReader::isElevated()` called_by=S142?,S144?
S361 readVolume method F59:43-120 `Result<MftIndex> UsnReader::readVolume(wchar_t driveLetter)` calls=S187?,S213?,S214?,S215,S239?,S254? called_by=S144?,S793?
S362 fc namespace F60:6-16 `namespace fc::platform` dup
S363 UsnReader class F60:8-14 `class UsnReader`
S364 fc namespace F61:5-27 `namespace fc::platform` dup
S365 toUtf8 method F61:7-15 `std::string Utf8::toUtf8(std::wstring_view text)` calls=S254? called_by=S223?
S366 fromUtf8 method F61:17-25 `std::wstring Utf8::fromUtf8(std::string_view text)` calls=S254? called_by=S222?
S367 fc namespace F62:6-14 `namespace fc::platform` dup
S368 Utf8 class F62:8-12 `class Utf8`
S369 fc namespace F63:8-103 `namespace fc::platform` dup
S370 joinPath fn F63:12-19 `Path joinPath(const Path& dir, const wchar_t* name)` calls=S199? called_by=S375
S371 toLower fn F63:21-25 `void toLower(std::wstring& text)` calls=S254? called_by=S375
S372 combine fn F63:27-29 `uint64_t combine(DWORD high, DWORD low)` dup called_by=S375
S373 isDotEntry fn F63:31-34 `bool isDotEntry(const wchar_t* name)` called_by=S375
S374 cancel method F63:38-40 `void WalkSearch::cancel()` dup called_by=S141?,S150?
S375 search method F63:42-101 `void WalkSearch::search(Path root, std::wstring query,` dup calls=S181?,S199?,S222?,S252?,S370,S371,S372,S373,S546? called_by=S19?,S22?,S25?,S29?,S30?,S32?,S33?,S35?,S37?,S41?,S42?,S45?,S49?,S51?,S53?,S56?,S148?
S376 fc namespace F64:7-20 `namespace fc::platform` dup
S377 WalkSearch class F64:10-18 `class WalkSearch : public SearchEngine`
S378 fc namespace F65:9-539 `namespace fc::ui` dup
S379 splitPath fn F65:17-42 `std::vector<std::pair<std::wstring, Path>> splitPath(const Path& path)` calls=S254? called_by=S385
S380 fill fn F65:44-48 `void fill(HDC dc, const RECT& rect, COLORREF color)` called_by=S394,S399,S579
S381 textWidth fn F65:50-55 `int textWidth(HDC dc, const std::wstring& text)` calls=S254? called_by=S393,S399
S382 ~AddressBar method F65:59-67 `AddressBar::~AddressBar()` calls=S402
S383 create method F65:69-94 `Result<void> AddressBar::create(HWND parent, HINSTANCE instance)` dup calls=S213?,S214?,S215,S386
S384 setBounds method F65:96-102 `void AddressBar::setBounds(const RECT& bounds)` dup called_by=S577?
S385 setPath method F65:104-120 `void AddressBar::setPath(const Path& path)` calls=S255?,S379,S389,S391,S393,S655? called_by=S109?,S113?,S131?
S386 setTheme method F65:122-132 `void AddressBar::setTheme(const Theme& theme)` dup called_by=S383,S572?,S573?
S387 ctlColor method F65:134-142 `HBRUSH AddressBar::ctlColor(HDC dc) const` called_by=S399,S576?
S388 scale method F65:144-148 `int AddressBar::scale(int value) const` dup calls=S581 called_by=S393,S394,S399,S471?,S475?,S483?,S484?,S489?,S498?,S558?,S570?,S571?
S389 editing method F65:150-153 `bool AddressBar::editing() const` called_by=S385,S390,S394
S390 beginEdit method F65:155-164 `void AddressBar::beginEdit()` calls=S389 called_by=S101?,S399
S391 leaveEdit method F65:166-170 `void AddressBar::leaveEdit()` called_by=S385,S392,S400
S392 submit method F65:172-200 `void AddressBar::submit()` calls=S391,S654 called_by=S400
S393 layout method F65:202-263 `void AddressBar::layout()` dup calls=S199?,S254?,S381,S388 called_by=S385,S399
S394 paint method F65:265-331 `void AddressBar::paint()` dup calls=S254?,S380,S388,S389,S581,S588,S759,S760 called_by=S399
S395 hitTest method F65:333-344 `int AddressBar::hitTest(POINT point) const` dup calls=S254? called_by=S399
S396 setHot method F65:346-352 `void AddressBar::setHot(int hot)` dup called_by=S397,S399
S397 showOverflowMenu method F65:355-384 `void AddressBar::showOverflowMenu()` calls=S254?,S396 called_by=S399
S398 wndProc method F65:386-406 `LRESULT CALLBACK AddressBar::wndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)` dup calls=S399
S399 onMessage method F65:408-494 `LRESULT AddressBar::onMessage(UINT message, WPARAM wParam, LPARAM lParam)` dup calls=S380,S381,S387,S388,S390,S393,S394,S395,S396,S397 called_by=S398
S400 editProc method F65:496-537 `LRESULT CALLBACK AddressBar::editProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,` calls=S391,S392
S401 fc namespace F66:13-76 `namespace fc::ui` dup
S402 AddressBar class F66:16-74 `class AddressBar` called_by=S382
S403 Crumb struct F66:37-41 `struct Crumb`
S404 fc namespace F67:13-789 `namespace fc::ui` dup
S405 ButtonDef struct F67:32-35 `struct ButtonDef`
S406 win32Error fn F67:46-49 `Error win32Error(const wchar_t* what)` calls=S163,S215 called_by=S411
S407 fillRound fn F67:51-58 `void fillRound(HDC dc, const RECT& r, int radius, COLORREF color)` dup called_by=S425,S442
S408 drawLabel fn F67:60-65 `void drawLabel(HDC dc, HFONT font, const wchar_t* text, RECT r, UINT align, COLORREF color)` called_by=S425,S442
S409 makeOwnerDraw fn F67:68-89 `void makeOwnerDraw(HMENU menu, auto& texts)` calls=S254? called_by=S440
S410 ~CommandBar method F67:93-106 `CommandBar::~CommandBar()` calls=S445
S411 create method F67:108-151 `Result<void> CommandBar::create(HWND parent, HINSTANCE instance)` dup calls=S213?,S214?,S254?,S406,S414,S581
S412 setBounds method F67:153-159 `void CommandBar::setBounds(const RECT& bounds)` dup called_by=S577?
S413 setTheme method F67:161-167 `void CommandBar::setTheme(const Theme& theme)` dup called_by=S572?,S573?
S414 setDpi method F67:169-181 `void CommandBar::setDpi(int dpi)` dup calls=S420,S424,S757,S758,S759 called_by=S411,S578?
S415 setEnabled method F67:183-188 `void CommandBar::setEnabled(Command command, bool enabled)` calls=S427 called_by=S125?
S416 setCrawlerBusy method F67:190-194 `void CommandBar::setCrawlerBusy(bool busy)` calls=S417 called_by=S146?,S147?
S417 startFade method F67:196-202 `void CommandBar::startFade()` called_by=S416,S423,S430
S418 stepFade method F67:205-218 `void CommandBar::stepFade()` calls=S427 called_by=S423
S419 drawCrawlerIcon method F67:221-238 `void CommandBar::drawCrawlerIcon(HDC dc, const RECT& button) const` called_by=S425
S420 loadCrawlerIcons method F67:240-251 `void CommandBar::loadCrawlerIcons(int dpi)` calls=S181?,S222?,S546? called_by=S414
S421 setSortSpec method F67:253-256 `void CommandBar::setSortSpec(fc::SortSpec spec)` dup called_by=S113?,S125?,S126?,S131?
S422 windowProc method F67:258-267 `LRESULT CALLBACK CommandBar::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)` dup calls=S423
S423 handleMessage method F67:269-407 `LRESULT CommandBar::handleMessage(UINT message, WPARAM wParam, LPARAM lParam)` dup calls=S104,S417,S418,S424,S425,S426,S427,S428,S429,S430,S441,S442,S443 called_by=S422
S424 layoutButtons method F67:409-450 `void CommandBar::layoutButtons()` called_by=S414,S423
S425 paint method F67:452-504 `void CommandBar::paint(HDC dc) const` dup calls=S103?,S105?,S407,S408,S419,S760 called_by=S423
S426 hitTest method F67:506-514 `int CommandBar::hitTest(POINT point) const` dup called_by=S423
S427 invalidateButton method F67:516-521 `void CommandBar::invalidateButton(int index) const` called_by=S415,S418,S423,S428,S429
S428 setHot method F67:523-530 `void CommandBar::setHot(int index)` dup calls=S427 called_by=S423
S429 moveFocus method F67:532-543 `bool CommandBar::moveFocus(int step)` dup calls=S427 called_by=S423
S430 activate method F67:545-570 `void CommandBar::activate(int index)` calls=S417,S435,S436 called_by=S423
S431 appendSortItems method F67:572-583 `void CommandBar::appendSortItems(HMENU menu, UINT base) const` called_by=S435
S432 applySort method F67:585-598 `void CommandBar::applySort(int choice)` dup called_by=S100?,S435
S433 appendViewItems method F67:600-613 `void CommandBar::appendViewItems(HMENU menu, UINT base) const` calls=S254? called_by=S436
S434 applyView method F67:615-620 `void CommandBar::applyView(int choice)` called_by=S436
S435 showSortMenu method F67:622-627 `void CommandBar::showSortMenu()` calls=S431,S432,S439 called_by=S430
S436 showViewMenu method F67:629-637 `void CommandBar::showViewMenu()` calls=S433,S434,S437,S438,S439 called_by=S430
S437 appendGroupMenu method F67:639-661 `void CommandBar::appendGroupMenu(HMENU menu) const` calls=S254? called_by=S436
S438 applyGroup method F67:663-674 `void CommandBar::applyGroup(int id)` called_by=S436
S439 trackMenu method F67:676-681 `int CommandBar::trackMenu(HMENU menu, int button)` calls=S440 called_by=S435,S436
S440 showMenu method F67:683-699 `int CommandBar::showMenu(HMENU menu, POINT at)` calls=S255?,S409,S655? called_by=S121?,S439
S441 measureMenuItem method F67:701-721 `void CommandBar::measureMenuItem(MEASUREITEMSTRUCT& item) const` calls=S254? called_by=S423
S442 drawMenuItem method F67:723-767 `void CommandBar::drawMenuItem(const DRAWITEMSTRUCT& item) const` calls=S252?,S254?,S407,S408,S760 called_by=S423
S443 paintMenuFrame method F67:770-787 `void CommandBar::paintMenuFrame(HWND popup) const` called_by=S423
S444 fc namespace F68:14-109 `namespace fc::ui` dup
S445 CommandBar class F68:17-107 `class CommandBar` called_by=S410
S446 Command enum F68:19-19 `enum class Command { NewFolder, Cut, Copy, Paste, Rename, Delete };`
S447 fc namespace F69:26-1712 `namespace fc::ui` dup
S448 ColumnInfo struct F69:30-34 `struct ColumnInfo`
S449 TypeIcon struct F69:51-54 `struct TypeIcon`
S450 typeImage fn F69:103-123 `int typeImage(const FileEntry& entry)` calls=S252?,S254? called_by=S485,S489,S490
S451 formatSize fn F69:131-145 `std::wstring formatSize(uint64_t size)` dup called_by=S466
S452 formatDate fn F69:147-160 `std::wstring formatDate(uint64_t ticks)` called_by=S466
S453 typeOf fn F69:162-176 `std::wstring typeOf(const FileEntry& entry)` calls=S254? called_by=S460,S466
S454 dayNumber fn F69:181-189 `int dayNumber(const SYSTEMTIME& local)` called_by=S456,S458
S455 Today struct F69:191-195 `struct Today` called_by=S456
S456 readToday fn F69:197-207 `Today readToday()` calls=S454,S455 called_by=S461
S457 GroupKey struct F69:210-213 `struct GroupKey` called_by=S458,S459,S460
S458 dateGroup fn F69:215-235 `GroupKey dateGroup(uint64_t ticks, const Today& today)` calls=S454,S457 called_by=S460
S459 sizeGroup fn F69:237-250 `GroupKey sizeGroup(const FileEntry& entry)` calls=S457 called_by=S460
S460 groupKey fn F69:252-271 `GroupKey groupKey(const FileEntry& entry, GroupBy by, const Today& today)` calls=S453,S457,S458,S459 called_by=S461
S461 groupRows fn F69:274-306 `void groupRows(std::vector<FileEntry>& entries, GroupBy by, SortDirection direction)` calls=S122,S186?,S254?,S456,S460 called_by=S471,S503
S462 wantsThumbnail fn F69:308-323 `bool wantsThumbnail(const FileEntry& entry)` called_by=S483,S485,S486,S488,S489,S490
S463 addShellIcon fn F69:325-334 `void addShellIcon(HIMAGELIST list, const wchar_t* name, DWORD attributes)` called_by=S464
S464 addPackIcon fn F69:336-344 `void addPackIcon(HIMAGELIST list, const wchar_t* packName, int size, const wchar_t* shellName, DWORD attributes)` calls=S181?,S222?,S463,S546? called_by=S465
S465 makeImageList fn F69:346-371 `HIMAGELIST makeImageList(int size)` calls=S254?,S464 called_by=S471,S475
S466 cellText fn F69:373-382 `std::wstring cellText(const FileEntry& entry, int column)` calls=S451,S452,S453 called_by=S485,S489
S467 fillRect fn F69:384-388 `void fillRect(HDC dc, const RECT& rect, COLORREF color)` dup called_by=S482,S489,S490,S492,S498
S468 roundRect fn F69:390-400 `void roundRect(HDC dc, const RECT& rect, int radius, COLORREF fill, COLORREF outline, int width)` dup called_by=S489,S490
S469 findByPrefix fn F69:403-420 `int findByPrefix(const std::vector<FileEntry>& entries, const std::wstring& prefix, int start,` calls=S254?,S470 called_by=S471,S482
S470 CompareStringOrdinal method F69:415-417 `CompareStringOrdinal(name.c_str(), length, prefix.c_str(), length, TRUE) == CSTR_EQUAL)` called_by=S469,S672
S471 create method F69:424-502 `Result<void> FileList::create(HWND parent, HINSTANCE instance)` dup calls=S100?,S213?,S214?,S215,S254?,S291?,S317?,S388?,S461,S465,S469,S473,S508,S510,S511,S512,S581,S726?,S757,S758,S759,S766?
S472 setBounds method F69:504-510 `void FileList::setBounds(const RECT& bounds)` dup called_by=S577?
S473 setTheme method F69:512-520 `void FileList::setTheme(const Theme& theme)` dup calls=S756? called_by=S471,S572?,S573?
S474 setListing method F69:522-538 `void FileList::setListing(const Listing& listing)` calls=S254?,S255?,S487,S503,S655? called_by=S114?,S148?,S149?
S475 setViewMode method F69:540-582 `void FileList::setViewMode(ViewMode mode)` calls=S255?,S388?,S465,S487,S505,S655?,S726? called_by=S100?,S114?,S125?
S476 setLoadState method F69:584-604 `void FileList::setLoadState(LoadState state)` calls=S496,S500,S512 called_by=S109?,S110?,S113?
S477 setSortSpec method F69:606-612 `void FileList::setSortSpec(SortSpec spec)` dup calls=S508 called_by=S113?,S125?,S126?,S131?
S478 selectedIndices method F69:614-627 `std::vector<int> FileList::selectedIndices() const` calls=S514 called_by=S479
S479 selectedPaths method F69:629-636 `std::vector<Path> FileList::selectedPaths() const` calls=S478 called_by=S101?,S105?,S121?,S134?,S135?,S137?,S138?,S509
S480 selectedName method F69:638-646 `std::wstring FileList::selectedName() const` calls=S254?,S514 called_by=S82?
S481 restoreView method F69:648-689 `void FileList::restoreView(int topIndex, std::wstring_view selectedName)` dup calls=S122,S254?,S255?,S487,S496,S514,S655?
S482 handleNotify method F69:691-799 `bool FileList::handleNotify(NMHDR* header, LRESULT& result)` calls=S254?,S467,S469,S484,S485,S486,S489,S490,S492,S500,S501,S507,S509,S515,S757 called_by=S576?
S483 onThumbnailsReady method F69:801-823 `void FileList::onThumbnailsReady()` calls=S254?,S388?,S462,S484,S726? called_by=S576?
S484 ListView_GetItemRect method F69:817-821 `ListView_GetItemRect(hwnd_, i, &row, LVIR_BOUNDS))` calls=S388?,S726? called_by=S482,S483,S489,S490,S493,S517
S485 fillDispInfo method F69:825-844 `void FileList::fillDispInfo(NMLVDISPINFOW& info)` calls=S252?,S254?,S450,S462,S466,S514 called_by=S482
S486 requestThumbnails method F69:846-857 `void FileList::requestThumbnails(int from, int to)` calls=S252?,S254?,S462,S767? called_by=S482,S487
S487 requestVisible method F69:859-866 `void FileList::requestVisible()` calls=S486 called_by=S474,S475,S481,S502,S505
S488 drawThumbnail method F69:868-931 `void FileList::drawThumbnail(const NMCUSTOMDRAW& draw, const RECT& icon)` calls=S252?,S254?,S462 called_by=S489,S490
S489 drawRow method F69:933-1022 `void FileList::drawRow(const NMCUSTOMDRAW& draw)` calls=S103?,S105?,S252?,S254?,S388?,S450,S462,S466,S467,S468,S484,S488,S514,S726?,S757 called_by=S482
S490 drawTile method F69:1024-1087 `void FileList::drawTile(const NMCUSTOMDRAW& draw)` calls=S103?,S105?,S252?,S254?,S450,S462,S467,S468,S484,S488,S493,S757,S760 called_by=S482
S491 stepGlow method F69:1090-1110 `void FileList::stepGlow()` calls=S494 called_by=S519
S492 drawMessage method F69:1112-1128 `void FileList::drawMessage(HDC dc, const wchar_t* text, bool fill)` calls=S467,S757 called_by=S482
S493 itemCell method F69:1130-1142 `bool FileList::itemCell(int row, RECT& cell) const` calls=S484 called_by=S490,S494
S494 invalidateRow method F69:1144-1150 `void FileList::invalidateRow(int row)` calls=S493 called_by=S491,S495
S495 setHotRow method F69:1152-1166 `void FileList::setHotRow(int row)` calls=S494 called_by=S496,S519
S496 updateHotRow method F69:1168-1175 `void FileList::updateHotRow()` calls=S495,S513 called_by=S476,S481,S519
S497 setHeaderHot method F69:1177-1189 `void FileList::setHeaderHot(HWND header, int item)` called_by=S499
S498 paintHeader method F69:1191-1252 `void FileList::paintHeader(HWND header)` calls=S388?,S467,S726?,S757,S760 called_by=S499
S499 headerProc method F69:1254-1303 `LRESULT CALLBACK FileList::headerProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,` calls=S497,S498,S757
S500 notifySelection method F69:1305-1314 `void FileList::notifySelection()` calls=S254? called_by=S476,S482,S502,S505
S501 sortBy method F69:1316-1327 `void FileList::sortBy(int column)` calls=S502 called_by=S482
S502 applySort method F69:1329-1344 `void FileList::applySort(SortSpec spec)` dup calls=S255?,S487,S500,S503,S508,S655? called_by=S100?,S501
S503 arrange method F69:1346-1357 `void FileList::arrange()` calls=S230,S461 called_by=S474,S502,S505
S504 setGroup method F69:1359-1369 `void FileList::setGroup(GroupBy by, SortDirection direction)` calls=S505 called_by=S100?,S125?
S505 regroup method F69:1371-1382 `void FileList::regroup()` calls=S254?,S487,S500,S503 called_by=S475,S504
S506 headerAtClient method F69:1384-1392 `bool FileList::headerAtClient(POINT client) const` calls=S514 called_by=S519
S507 deselectHeaders method F69:1394-1401 `void FileList::deselectHeaders(int from, int to)` calls=S514 called_by=S482
S508 updateHeaderArrows method F69:1403-1417 `void FileList::updateHeaderArrows()` called_by=S471,S477,S502
S509 beginDrag method F69:1419-1440 `void FileList::beginDrag(int item)` calls=S271?,S479,S512 called_by=S482
S510 releaseDropTarget method F69:1442-1449 `void FileList::releaseDropTarget()` dup calls=S274?,S292?,S295? called_by=S471,S519
S511 folderRowAt method F69:1451-1465 `int FileList::folderRowAt(POINT screen) const` calls=S254? called_by=S471
S512 setDropRow method F69:1467-1479 `void FileList::setDropRow(int row)` called_by=S471,S476,S509
S513 rowAtClient method F69:1481-1492 `int FileList::rowAtClient(POINT client) const` calls=S254?,S514 called_by=S496,S515,S516,S517,S519
S514 isHeader method F69:1488-1490 `isHeader(row))` called_by=S478,S480,S481,S485,S489,S506,S507,S513,S519
S515 activateAt method F69:1494-1506 `void FileList::activateAt(POINT client)` calls=S513,S518 called_by=S482
S516 openInNewTabAt method F69:1508-1517 `void FileList::openInNewTabAt(POINT client)` calls=S513 called_by=S519
S517 showContextMenu method F69:1519-1555 `bool FileList::showContextMenu(POINT screen)` dup calls=S484,S513 called_by=S519
S518 activateSelected method F69:1557-1569 `void FileList::activateSelected()` called_by=S515,S519
S519 subclassProc method F69:1571-1710 `LRESULT CALLBACK FileList::subclassProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,` dup calls=S104,S255?,S491,S495,S496,S506,S510,S513,S514,S516,S517,S518,S655?
S520 fc namespace F70:22-176 `namespace fc::ui` dup
S521 LoadState enum F70:26-26 `enum class LoadState { Idle, Pending, Loading };`
S522 ViewMode enum F70:29-29 `enum class ViewMode { ExtraLarge, Large, Medium, Small, List, Details };`
S523 GroupBy enum F70:31-31 `enum class GroupBy { None, Name, Modified, Type, Size };`
S524 FileList class F70:33-174 `class FileList`
S525 fc namespace F71:5-270 `namespace fc::ui` dup
S526 fillRounded fn F71:10-21 `void fillRounded(HDC dc, int width, int height, int radius, COLORREF color)` called_by=S537
S527 strokeRounded fn F71:23-33 `void strokeRounded(HDC dc, int width, int height, int radius, int penWidth, COLORREF color)` called_by=S537
S528 ~IconButton method F71:37-47 `IconButton::~IconButton()` calls=S541
S529 create method F71:49-71 `Result<void> IconButton::create(HWND parent, HINSTANCE instance, int id, wchar_t glyph, const wchar_t* name)` dup calls=S213?,S214?,S215
S530 setBounds method F71:73-78 `void IconButton::setBounds(int x, int y, int size)` dup called_by=S577?
S531 setTheme method F71:80-84 `void IconButton::setTheme(const Theme& theme)` dup calls=S532 called_by=S572?,S573?
S532 refresh method F71:86-91 `void IconButton::refresh()` dup called_by=S531,S533,S534,S539
S533 setHot method F71:93-99 `void IconButton::setHot(bool hot)` dup calls=S532 called_by=S539
S534 setPressed method F71:101-107 `void IconButton::setPressed(bool pressed)` calls=S532 called_by=S539
S535 click method F71:109-115 `void IconButton::click()` called_by=S539
S536 ensureFont method F71:117-127 `void IconButton::ensureFont(int dpi)` calls=S759 called_by=S537
S537 paint method F71:129-171 `void IconButton::paint()` dup calls=S526,S527,S536,S581,S757,S760 called_by=S539
S538 windowProc method F71:173-193 `LRESULT CALLBACK IconButton::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)` dup calls=S539
S539 handleMessage method F71:195-268 `LRESULT IconButton::handleMessage(UINT message, WPARAM wParam, LPARAM lParam)` dup calls=S532,S533,S534,S535,S537 called_by=S538
S540 fc namespace F72:8-48 `namespace fc::ui` dup
S541 IconButton class F72:12-46 `class IconButton` called_by=S528
S542 fc namespace F73:17-92 `namespace fc::ui` dup
S543 pickSize fn F73:22-30 `int pickSize(int pixels)` called_by=S546
S544 GdiplusSession struct F73:33-46 `struct GdiplusSession`
S545 iconRoot fn F73:49-72 `const std::wstring& iconRoot()` called_by=S546
S546 load method F73:76-90 `HICON IconPack::load(const wchar_t* name, int pixelSize)` dup calls=S543,S545 called_by=S69?,S84?,S85?,S311?,S327?,S333?,S375?,S420?,S464?,S570?,S686?,S690?,S692?,S694?
S547 fc namespace F74:5-16 `namespace fc::ui` dup
S548 IconPack class F74:9-14 `class IconPack`
S549 fc namespace F75:5-135 `namespace fc::ui` dup
S550 PromptState struct F75:15-19 `struct PromptState`
S551 TemplateBuilder class F75:22-59 `class TemplateBuilder`
S552 buildTemplate fn F75:61-81 `std::vector<WORD> buildTemplate(const wchar_t* title)` calls=S654? called_by=S554
S553 promptProc fn F75:83-117 `INT_PTR CALLBACK promptProc(HWND dialog, UINT message, WPARAM wParam, LPARAM lParam)`
S554 promptForText fn F75:121-133 `std::optional<std::wstring> promptForText(HWND owner, const wchar_t* title, const wchar_t* label,` calls=S552 called_by=S138?,S139?
S555 fc namespace F76:8-14 `namespace fc::ui` dup
S556 fc namespace F77:7-86 `namespace fc::ui` dup
S557 Layout struct F77:9-19 `struct Layout` called_by=S558,S779?
S558 computeLayout fn F77:36-84 `inline Layout computeLayout(RECT client, bool previewVisible, int dpi)` calls=S388?,S557,S726? called_by=S577,S779?
S559 fc namespace F78:14-615 `namespace fc::ui` dup
S560 osBuildNumber fn F78:26-36 `DWORD osBuildNumber()` called_by=S573
S561 ~MainWindow method F78:40-48 `MainWindow::~MainWindow()` calls=S583
S562 create method F78:50-141 `Result<void> MainWindow::create(HINSTANCE instance)` dup calls=S213?,S214?,S215,S565,S573,S577,S578,S605?,S754?
S563 show method F78:143-147 `void MainWindow::show(int showCommand)` dup called_by=S100?,S101?,S105?,S121?,S123?,S145?,S153?
S564 setNavigationState method F78:149-154 `void MainWindow::setNavigationState(bool canBack, bool canForward, bool canUp)` called_by=S124?
S565 togglePreview method F78:156-161 `void MainWindow::togglePreview()` calls=S577,S604? called_by=S562
S566 setSettingsVisible method F78:163-188 `void MainWindow::setSettingsVisible(bool visible)` calls=S103?,S105?,S568,S572,S604? called_by=S100?,S109?,S131?,S148?,S567
S567 showTools method F78:190-194 `void MainWindow::showTools()` calls=S566,S568 called_by=S100?
S568 showCrawlerPage method F78:196-205 `void MainWindow::showCrawlerPage(bool open)` called_by=S566,S567,S576
S569 paintSettings method F78:207-224 `void MainWindow::paintSettings(HDC dc, const RECT& page) const` calls=S581 called_by=S579
S570 drawToolButton method F78:226-251 `void MainWindow::drawToolButton(const DRAWITEMSTRUCT& item) const` calls=S181?,S222?,S388?,S546?,S581,S726? called_by=S576
S571 drawCrawlerOption method F78:254-290 `void MainWindow::drawCrawlerOption(const DRAWITEMSTRUCT& item) const` calls=S388?,S581,S726? called_by=S576
S572 styleSettingsButton method F78:293-300 `void MainWindow::styleSettingsButton()` calls=S106?,S386?,S413?,S473?,S531?,S652?,S679?,S721? called_by=S566,S573
S573 applyWindowChrome method F78:302-326 `void MainWindow::applyWindowChrome(const Theme& theme)` calls=S106?,S386?,S413?,S473?,S531?,S560,S572,S652?,S679?,S721? called_by=S106?,S562
S574 windowProc method F78:328-349 `LRESULT CALLBACK MainWindow::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)` dup calls=S576
S575 forwardShellMenu method F78:351-369 `bool MainWindow::forwardShellMenu(UINT message, WPARAM wParam, LPARAM lParam, LRESULT& result) const` calls=S610?,S611? called_by=S576
S576 handleMessage method F78:371-483 `LRESULT MainWindow::handleMessage(UINT message, WPARAM wParam, LPARAM lParam)` dup calls=S387?,S482?,S483?,S568,S570,S571,S575,S577,S578,S579,S682? called_by=S574
S577 updateLayout method F78:485-546 `void MainWindow::updateLayout()` calls=S384?,S412?,S472?,S530?,S558,S581,S603?,S651?,S678?,S719? called_by=S562,S565,S576
S578 applyDpi method F78:548-557 `void MainWindow::applyDpi()` calls=S414?,S580,S581,S653?,S680? called_by=S562,S576
S579 paintBackground method F78:559-590 `void MainWindow::paintBackground(HDC dc) const` calls=S380,S569,S581 called_by=S576
S580 updateFont method F78:592-613 `void MainWindow::updateFont()` calls=S581 called_by=S578
S581 GetDpiForWindow method F78:597-599 `GetDpiForWindow(hwnd_)))` called_by=S388,S394,S411,S471,S537,S569,S570,S571,S577,S578,S579,S580,S587,S621,S637,S650,S725
S582 fc namespace F79:23-132 `namespace fc::ui` dup
S583 MainWindow class F79:48-130 `class MainWindow` called_by=S561
S584 fc namespace F80:10-164 `namespace fc::ui` dup
S585 State struct F80:17-24 `struct State` dup
S586 addChild fn F80:26-35 `HWND addChild(HWND dlg, const wchar_t* cls, const wchar_t* text, DWORD style, int id, const RECT& r, HFONT font)` dup called_by=S587
S587 initDialog fn F80:37-84 `void initDialog(HWND dlg, State& state)` dup calls=S581,S586,S758,S759 called_by=S589
S588 drawButton fn F80:86-102 `void drawButton(const DRAWITEMSTRUCT& item, const State& state)` called_by=S394,S589
S589 dialogProc fn F80:104-138 `INT_PTR CALLBACK dialogProc(HWND dlg, UINT message, WPARAM wParam, LPARAM lParam)` dup calls=S587,S588
S590 show method F80:142-162 `void MessageDialog::show(HWND owner, const std::wstring& text, const Theme& theme, bool warning)` dup called_by=S100?,S101?,S105?,S121?,S123?,S145?,S153?
S591 fc namespace F81:9-18 `namespace fc::ui` dup
S592 MessageDialog class F81:12-16 `class MessageDialog`
S593 fc namespace F82:18-419 `namespace fc::ui` dup
S594 extensionOf fn F82:27-38 `std::wstring extensionOf(const std::wstring& name)` dup calls=S254? called_by=S596,S606
S595 isOneOf fn F82:40-48 `bool isOneOf(const std::wstring& ext, std::initializer_list<const wchar_t*> list)` called_by=S606
S596 typeText fn F82:50-63 `std::wstring typeText(const FileEntry& entry)` calls=S594 called_by=S614
S597 formatSize fn F82:65-81 `std::wstring formatSize(uint64_t size)` dup calls=S254? called_by=S614
S598 convertText fn F82:83-91 `bool convertText(UINT codePage, DWORD flags, const char* data, int length, std::wstring& out)` called_by=S599
S599 decodeText fn F82:93-119 `std::wstring decodeText(const std::vector<char>& bytes)` calls=S254?,S598 called_by=S612
S600 forEditControl fn F82:122-137 `std::wstring forEditControl(const std::wstring& text)` calls=S186?,S254? called_by=S612
S601 ~PreviewPane method F82:141-144 `PreviewPane::~PreviewPane()` calls=S613,S617
S602 create method F82:146-173 `Result<void> PreviewPane::create(HWND parent, HINSTANCE instance)` dup calls=S213?,S214?,S215
S603 setBounds method F82:175-181 `void PreviewPane::setBounds(const RECT& bounds)` dup called_by=S577?
S604 setVisible method F82:183-190 `void PreviewPane::setVisible(bool visible)` calls=S606 called_by=S565?,S566?
S605 setSelection method F82:192-199 `void PreviewPane::setSelection(const FileEntry* entry)` calls=S606 called_by=S562?
S606 refresh method F82:201-223 `void PreviewPane::refresh()` dup calls=S594,S595,S607?,S608,S612?,S613 called_by=S604,S605
S607 loadText method F82:215-218 `loadText(entry_.path))` dup called_by=S606?
S608 loadImage method F82:225-298 `bool PreviewPane::loadImage(const Path& path)` calls=S609,S610?,S611? called_by=S606
S609 IID_PPV_ARGS method F82:231-233 `IID_PPV_ARGS(factory.GetAddressOf()))))` called_by=S97,S98,S309,S310,S311,S355,S608
S610 FAILED method F82:246-250 `FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppBGR, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapP` dup called_by=S95?,S96?,S97?,S98?,S121?,S158?,S291?,S296?,S309?,S310?,S311?,S355?,S575?,S608?
S611 FAILED method F82:268-271 `FAILED(scaler->Initialize(converter.Get(), scaledWidth, scaledHeight, WICBitmapInterpolationModeFant)))` dup called_by=S95?,S96?,S97?,S98?,S121?,S158?,S291?,S296?,S309?,S310?,S311?,S355?,S575?,S608?
S612 loadText method F82:300-320 `bool PreviewPane::loadText(const Path& path)` dup calls=S599,S600 called_by=S606?
S613 releaseBitmap method F82:322-330 `void PreviewPane::releaseBitmap()` called_by=S601,S606
S614 paint method F82:332-372 `void PreviewPane::paint()` dup calls=S596,S597 called_by=S615
S615 windowProc method F82:374-417 `LRESULT CALLBACK PreviewPane::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)` dup calls=S614
S616 fc namespace F83:9-48 `namespace fc::ui` dup
S617 PreviewPane class F83:11-46 `class PreviewPane` called_by=S601
S618 Mode enum F83:27-27 `enum class Mode { Empty, Image, Text, Info };`
S619 fc namespace F84:5-161 `namespace fc::ui` dup
S620 ~ProgressDialog method F84:19-24 `ProgressDialog::~ProgressDialog()` calls=S629
S621 create method F84:26-76 `Result<void> ProgressDialog::create(HWND owner, HINSTANCE instance)` dup calls=S213?,S214?,S215,S581
S622 show method F84:78-93 `void ProgressDialog::show(const std::wstring& text)` dup called_by=S100?,S101?,S105?,S121?,S123?,S145?,S153?
S623 setPercent method F84:95-98 `void ProgressDialog::setPercent(unsigned percent)` called_by=S100?
S624 hide method F84:100-104 `void ProgressDialog::hide()` called_by=S154?
S625 requestCancel method F84:106-112 `void ProgressDialog::requestCancel()` called_by=S627
S626 windowProc method F84:114-134 `LRESULT CALLBACK ProgressDialog::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)` dup calls=S627
S627 handleMessage method F84:136-159 `LRESULT ProgressDialog::handleMessage(UINT message, WPARAM wParam, LPARAM lParam)` dup calls=S625 called_by=S626
S628 fc namespace F85:10-40 `namespace fc::ui` dup
S629 ProgressDialog class F85:14-38 `class ProgressDialog` called_by=S620
S630 fc namespace F86:14-192 `namespace fc::ui` dup
S631 State struct F86:32-36 `struct State` dup
S632 formatBytes fn F86:38-44 `std::wstring formatBytes(uint64_t size)` calls=S254? called_by=S637,S638
S633 formatTime fn F86:46-57 `std::wstring formatTime(const FILETIME& fileTime)` called_by=S637
S634 attributesText fn F86:59-77 `std::wstring attributesText(DWORD attributes)` called_by=S637
S635 Flag struct F86:60-63 `struct Flag`
S636 addChild fn F86:79-86 `void addChild(HWND dlg, const wchar_t* cls, const wchar_t* text, DWORD style, int id, int x, int y,` dup called_by=S637
S637 initDialog fn F86:88-140 `void initDialog(HWND dlg, State& state)` dup calls=S100?,S317?,S581,S632,S633,S634,S636,S766? called_by=S638
S638 dialogProc fn F86:142-171 `INT_PTR CALLBACK dialogProc(HWND dlg, UINT msg, WPARAM wp, LPARAM lp)` dup calls=S318?,S632,S637
S639 show method F86:175-190 `void PropertiesDialog::show(HWND owner, const Path& path)` dup called_by=S100?,S101?,S105?,S121?,S123?,S145?,S153?
S640 fc namespace F87:7-15 `namespace fc::ui` dup
S641 PropertiesDialog class F87:9-13 `class PropertiesDialog`
S642 fc namespace F88:9-375 `namespace fc::ui` dup
S643 Buffered class F88:18-41 `class Buffered` dup called_by=S645?
S644 Buffered method F88:20-24 `Buffered(HDC target, const RECT& rc) : target_(target), rc_(rc)` dup called_by=S645?
S645 ~Buffered method F88:25-30 `~Buffered()` calls=S643?,S644?
S646 fillRect fn F88:43-46 `void fillRect(HDC dc, const RECT& rc, COLORREF color)` dup called_by=S660,S661
S647 roundRect fn F88:48-58 `void roundRect(HDC dc, const RECT& rc, COLORREF fill, COLORREF line, int lineWidth, int radius)` dup called_by=S660
S648 drawText fn F88:60-66 `void drawText(HDC dc, HFONT font, const wchar_t* s, RECT rc, COLORREF color, UINT flags)` called_by=S660,S661
S649 ~SearchBox method F88:69-76 `SearchBox::~SearchBox()` calls=S666
S650 create method F88:78-110 `Result<void> SearchBox::create(HWND parent, HINSTANCE instance)` dup calls=S213?,S214?,S215,S581,S658
S651 setBounds method F88:112-118 `void SearchBox::setBounds(const RECT& rect)` dup called_by=S577?
S652 setTheme method F88:120-123 `void SearchBox::setTheme(const Theme& theme)` dup calls=S658 called_by=S572?,S573?
S653 setDpi method F88:125-128 `void SearchBox::setDpi(int dpi)` dup calls=S658 called_by=S578?
S654 text method F88:130-141 `std::wstring SearchBox::text() const` called_by=S392,S552?,S664
S655 clear method F88:143-147 `void SearchBox::clear()` dup called_by=S151?,S152?,S154?,S296?,S301?,S302?,S385?,S440?,S474?,S475?,S481?,S502?,S519?,S663,S664,S683?,S767?
S656 closeVisible method F88:149-151 `bool SearchBox::closeVisible() const` called_by=S660,S663
S657 setHot method F88:153-157 `void SearchBox::setHot(bool hot)` dup called_by=S663
S658 applyStyle method F88:159-173 `void SearchBox::applyStyle()` calls=S659,S757,S758,S759 called_by=S650,S652,S653
S659 layout method F88:175-195 `void SearchBox::layout()` dup called_by=S658,S663
S660 paintFrame method F88:197-221 `void SearchBox::paintFrame()` calls=S103?,S105?,S646,S647,S648,S656 called_by=S663
S661 paintPlaceholder method F88:224-235 `void SearchBox::paintPlaceholder()` calls=S646,S648 called_by=S664
S662 frameProc method F88:237-254 `LRESULT CALLBACK SearchBox::frameProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)` calls=S663
S663 onFrameMessage method F88:256-327 `LRESULT SearchBox::onFrameMessage(UINT message, WPARAM wParam, LPARAM lParam)` calls=S655,S656,S657,S659,S660 called_by=S662
S664 subclassProc method F88:329-373 `LRESULT CALLBACK SearchBox::subclassProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,` dup calls=S654,S655,S661
S665 fc namespace F89:11-57 `namespace fc::ui` dup
S666 SearchBox class F89:13-55 `class SearchBox` called_by=S649
S667 fc namespace F90:10-570 `namespace fc::ui` dup
S668 fillRect fn F90:15-20 `void fillRect(HDC dc, const RECT& r, COLORREF c)` dup called_by=S705
S669 fillPill fn F90:22-31 `void fillPill(HDC dc, const RECT& r, COLORREF c, int radius)` called_by=S705
S670 outlinePill fn F90:33-42 `void outlinePill(HDC dc, const RECT& r, COLORREF c, int width, int radius)` called_by=S705
S671 trimmed fn F90:44-50 `fc::Path trimmed(fc::Path p)` calls=S199? called_by=S672,S686
S672 samePath fn F90:52-57 `bool samePath(const fc::Path& a, const fc::Path& b)` calls=S254?,S470,S671 called_by=S685,S695
S673 folderIcon fn F90:59-64 `HICON folderIcon(const fc::Path& path)` called_by=S690
S674 driveIcon fn F90:67-77 `HICON driveIcon(UINT type)` calls=S342 called_by=S692
S675 driveIconName fn F90:79-87 `const wchar_t* driveIconName(UINT type)` called_by=S692
S676 ~Sidebar method F90:91-99 `Sidebar::~Sidebar()` calls=S693,S709
S677 create method F90:101-125 `Result<void> Sidebar::create(HWND parent, HINSTANCE instance)` dup calls=S213?,S214?,S215,S689,S690,S692,S695
S678 setBounds method F90:127-130 `void Sidebar::setBounds(const RECT& b)` dup called_by=S577?
S679 setTheme method F90:132-136 `void Sidebar::setTheme(const Theme& theme)` dup called_by=S572?,S573?
S680 setDpi method F90:138-146 `void Sidebar::setDpi(int dpi)` dup calls=S689,S694,S699,S757 called_by=S578?
S681 setCurrentPath method F90:148-153 `void Sidebar::setCurrentPath(const fc::Path& path)` calls=S695 called_by=S132?
S682 refreshDrives method F90:155-164 `void Sidebar::refreshDrives()` calls=S254?,S692,S693,S695,S699 called_by=S576?,S686
S683 setPins method F90:166-176 `void Sidebar::setPins(const std::wstring& joined)` calls=S252?,S254?,S255?,S655?,S685,S686 called_by=S100?
S684 pin method F90:178-183 `void Sidebar::pin(const fc::Path& path)` calls=S685,S686,S687 called_by=S121?
S685 addPin method F90:185-194 `bool Sidebar::addPin(const fc::Path& path)` calls=S672 called_by=S683,S684
S686 rebuildPins method F90:197-216 `void Sidebar::rebuildPins()` calls=S181?,S222?,S254?,S342,S546?,S671,S682,S693 called_by=S683,S684,S688
S687 savePins method F90:218-226 `void Sidebar::savePins()` called_by=S684,S688
S688 unpinMenu method F90:228-254 `void Sidebar::unpinMenu(LPARAM lParam)` calls=S254?,S686,S687,S696,S697 called_by=S707
S689 updateFonts method F90:256-264 `void Sidebar::updateFonts()` calls=S758 called_by=S677,S680
S690 buildQuickAccess method F90:266-288 `void Sidebar::buildQuickAccess()` calls=S181?,S222?,S254?,S342,S546?,S673 called_by=S677
S691 Known struct F90:269-269 `struct Known { const KNOWNFOLDERID* id; const wchar_t* label; const wchar_t* icon; };`
S692 appendDrives method F90:290-312 `void Sidebar::appendDrives()` calls=S181?,S222?,S546?,S674,S675 called_by=S677,S682
S693 destroyIcons method F90:314-322 `void Sidebar::destroyIcons(size_t from)` calls=S254? called_by=S676,S682,S686
S694 reloadIcons method F90:324-333 `void Sidebar::reloadIcons()` calls=S181?,S222?,S546? called_by=S680
S695 updateSelection method F90:335-344 `void Sidebar::updateSelection()` calls=S254?,S672 called_by=S677,S681,S682
S696 rowRect method F90:346-352 `RECT Sidebar::rowRect(int index) const` called_by=S688,S700,S701,S705
S697 hitTest method F90:354-360 `int Sidebar::hitTest(int, int y) const` dup calls=S254? called_by=S688,S707
S698 maxScroll method F90:362-368 `int Sidebar::maxScroll() const` calls=S254? called_by=S699
S699 setScroll method F90:370-378 `void Sidebar::setScroll(int value)` calls=S698 called_by=S680,S682,S700,S707
S700 ensureVisible method F90:380-387 `void Sidebar::ensureVisible(int index)` calls=S696,S699 called_by=S703
S701 invalidateItem method F90:389-394 `void Sidebar::invalidateItem(int index)` calls=S696 called_by=S702,S703,S707
S702 setHot method F90:396-403 `void Sidebar::setHot(int index)` dup calls=S701 called_by=S707
S703 moveFocus method F90:405-415 `void Sidebar::moveFocus(int dir)` dup calls=S254?,S700,S701 called_by=S707
S704 navigateTo method F90:417-422 `void Sidebar::navigateTo(int index)` dup calls=S254? called_by=S707
S705 paint method F90:424-467 `void Sidebar::paint(HDC dc, const RECT& clip)` dup calls=S103?,S105?,S254?,S668,S669,S670,S696,S760 called_by=S707
S706 wndProc method F90:469-480 `LRESULT CALLBACK Sidebar::wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)` dup calls=S707
S707 handleMessage method F90:482-568 `LRESULT Sidebar::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam)` dup calls=S688,S697,S699,S701,S702,S703,S704,S705 called_by=S706
S708 fc namespace F91:13-86 `namespace fc::ui` dup
S709 Sidebar class F91:15-84 `class Sidebar` called_by=S676
S710 Item struct F91:36-42 `struct Item`
S711 fc namespace F92:8-133 `namespace fc::ui` dup
S712 StatusBar class F92:11-131 `class StatusBar`
S713 fc namespace F93:10-452 `namespace fc::ui` dup
S714 fillRect fn F93:20-24 `void fillRect(HDC dc, const RECT& rect, COLORREF color)` dup called_by=S742
S715 fillRound fn F93:26-35 `void fillRound(HDC dc, const RECT& r, int radius, COLORREF color)` dup called_by=S740,S741
S716 outlineRound fn F93:37-46 `void outlineRound(HDC dc, const RECT& r, int radius, int width, COLORREF color)` called_by=S740,S741
S717 drawGlyph fn F93:48-54 `void drawGlyph(HDC dc, HFONT font, wchar_t glyph, RECT box, COLORREF color)` called_by=S740,S741
S718 create method F93:58-94 `Result<void> TabStrip::create(HWND parent, HINSTANCE instance)` dup calls=S213?,S214?,S215,S291?,S735,S736,S737
S719 setBounds method F93:96-100 `void TabStrip::setBounds(const RECT& bounds)` dup called_by=S577?
S720 setTabs method F93:102-110 `void TabStrip::setTabs(const std::vector<std::wstring>& titles, size_t active)` calls=S254?,S734 called_by=S133?
S721 setTheme method F93:112-116 `void TabStrip::setTheme(const Theme& theme)` dup called_by=S572?,S573?
S722 wndProc method F93:118-137 `LRESULT CALLBACK TabStrip::wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)` dup calls=S723,S737,S739
S723 onMessage method F93:139-215 `LRESULT TabStrip::onMessage(UINT msg, WPARAM wp, LPARAM lp)` dup calls=S254?,S724,S731,S732,S733,S742 called_by=S722
S724 onKey method F93:217-233 `void TabStrip::onKey(WPARAM key)` calls=S254? called_by=S723
S725 dpi method F93:235-238 `int TabStrip::dpi() const` calls=S581 called_by=S726,S727,S728,S730,S738,S740,S741
S726 scale method F93:240-242 `int TabStrip::scale(int value) const` dup calls=S725 called_by=S471?,S475?,S483?,S484?,S489?,S498?,S558?,S570?,S571?,S727,S729,S730,S740
S727 tabWidth method F93:244-250 `int TabStrip::tabWidth(const RECT& client) const` calls=S254?,S725,S726,S757 called_by=S728,S730
S728 tabRect method F93:252-258 `RECT TabStrip::tabRect(size_t index, const RECT& client) const` calls=S725,S727,S757 called_by=S729,S731,S732,S740
S729 closeRect method F93:260-266 `RECT TabStrip::closeRect(size_t index, const RECT& client) const` calls=S726,S728 called_by=S731,S740
S730 newRect method F93:268-276 `RECT TabStrip::newRect(const RECT& client) const` calls=S254?,S725,S726,S727,S757 called_by=S731,S732,S741,S742
S731 hitTest method F93:278-292 `TabStrip::Hit TabStrip::hitTest(POINT pt) const` dup calls=S254?,S728,S729,S730 called_by=S723,S734,S735
S732 invalidateHit method F93:294-300 `void TabStrip::invalidateHit(const Hit& hit)` calls=S728,S730 called_by=S723,S733,S736
S733 setHot method F93:302-307 `void TabStrip::setHot(const Hit& hit)` dup calls=S732 called_by=S723
S734 refreshHot method F93:309-317 `void TabStrip::refreshHot()` calls=S731 called_by=S720
S735 tabAtScreenPoint method F93:319-325 `size_t TabStrip::tabAtScreenPoint(POINT screen) const` calls=S731 called_by=S718
S736 setDropTab method F93:327-333 `void TabStrip::setDropTab(size_t index)` calls=S732 called_by=S718
S737 releaseDropTarget method F93:335-342 `void TabStrip::releaseDropTarget()` dup calls=S274?,S292?,S295? called_by=S718,S722
S738 ensureFonts method F93:344-350 `void TabStrip::ensureFonts()` calls=S725,S739,S758,S759 called_by=S742
S739 releaseFonts method F93:352-358 `void TabStrip::releaseFonts()` called_by=S722,S738
S740 paintTab method F93:360-402 `void TabStrip::paintTab(HDC dc, size_t index, const RECT& client)` calls=S103?,S105?,S254?,S715,S716,S717,S725,S726,S728,S729,S757,S760 called_by=S742
S741 paintNewButton method F93:404-417 `void TabStrip::paintNewButton(HDC dc, const RECT& client)` calls=S103?,S105?,S254?,S715,S716,S717,S725,S730,S757,S760 called_by=S742
S742 paint method F93:419-450 `void TabStrip::paint()` dup calls=S254?,S714,S730,S738,S740,S741 called_by=S723
S743 fc namespace F94:15-77 `namespace fc::ui` dup
S744 TabStrip class F94:17-75 `class TabStrip`
S745 HitKind enum F94:31-31 `enum class HitKind { None, Tab, Close, New };`
S746 Hit struct F94:32-36 `struct Hit`
S747 fc namespace F95:9-139 `namespace fc::ui` dup
S748 hex fn F95:15-18 `constexpr COLORREF hex(unsigned rgb)` called_by=S753,S754
S749 equalsIgnoreCase fn F95:20-31 `bool equalsIgnoreCase(std::wstring_view a, std::wstring_view b)` calls=S254? called_by=S755
S750 foundProc fn F95:33-37 `int CALLBACK foundProc(const LOGFONTW*, const TEXTMETRICW*, DWORD, LPARAM found)`
S751 fontInstalled fn F95:39-50 `bool fontInstalled(const wchar_t* face)` called_by=S758,S759
S752 makeFont fn F95:52-61 `HFONT makeFont(const wchar_t* face, int pixels)` called_by=S758,S759
S753 light method F95:65-74 `const Theme& Theme::light()` calls=S748 called_by=S100?,S107?,S123?,S145?,S755
S754 dark method F95:76-85 `const Theme& Theme::dark()` calls=S748 called_by=S69?,S100?,S107?,S123?,S145?,S562?,S755
S755 fromSetting method F95:87-90 `Theme Theme::fromSetting(std::wstring_view value)` calls=S749,S753,S754 called_by=S69?
S756 applyToListView method F95:92-98 `void Theme::applyToListView(HWND listView) const` called_by=S473?
S757 scaledMetrics fn F95:100-115 `Metrics scaledMetrics(int dpi)` calls=S763 called_by=S414,S471,S482,S489,S490,S492,S498,S499,S537,S658,S680,S727,S728,S730,S740,S741,S758,S759
S758 createUiFont fn F95:117-122 `HFONT createUiFont(int dpi)` calls=S751,S752,S757 called_by=S414,S471,S587,S658,S689,S738
S759 createIconFont fn F95:124-129 `HFONT createIconFont(int dpi)` calls=S751,S752,S757 called_by=S394,S414,S471,S536,S587,S658,S738
S760 blend fn F95:131-137 `COLORREF blend(COLORREF a, COLORREF b, int percentOfB)` called_by=S394,S425,S442,S490,S498,S537,S705,S740,S741
S761 fc namespace F96:7-54 `namespace fc::ui` dup
S762 Theme struct F96:9-34 `struct Theme` called_by=S69?
S763 Metrics struct F96:37-45 `struct Metrics` called_by=S757
S764 fc namespace F97:8-95 `namespace fc::ui` dup
S765 ~ThumbWorker method F97:17-27 `ThumbWorker::~ThumbWorker()` calls=S770?,S771?
S766 start method F97:29-37 `void ThumbWorker::start(HWND notify, int size)` dup calls=S768 called_by=S29?,S32?,S33?,S34?,S35?,S36?,S37?,S41?,S45?,S49?,S50?,S55?,S471?,S637?
S767 request method F97:39-60 `void ThumbWorker::request(const Path& path, uint64_t modified)` calls=S199?,S254?,S255?,S655? called_by=S486?
S768 run method F97:62-93 `void ThumbWorker::run()` dup calls=S178?,S253?,S342,S355? called_by=S9?,S766
S769 fc namespace F98:17-56 `namespace fc::ui` dup
S770 ThumbWorker class F98:20-54 `class ThumbWorker` dup called_by=S765?
S771 ThumbWorker method F98:22-22 `explicit ThumbWorker(ThumbnailCache& cache) : cache_(cache) {}` dup called_by=S765?
S772 Request struct F98:36-40 `struct Request`
S773 fc namespace F99:6-27 `namespace fc::test` dup
S774 TestCase struct F99:10-13 `struct TestCase`
S775 registry fn F99:15-19 `inline std::vector<TestCase>& registry()` called_by=S786?
S776 Registrar struct F99:23-25 `struct Registrar`
S777 TempFolder struct F100:12-50 `struct TempFolder`
S778 sameRect fn F102:6-9 `bool sameRect(const RECT& rect, LONG left, LONG top, LONG right, LONG bottom)`
S779 layoutAt fn F102:11-14 `fc::ui::Layout layoutAt(bool preview, int dpi)` calls=S557?,S558?
S780 tempFile fn F103:13-19 `std::wstring tempFile(const wchar_t* name)` dup
S781 sampleIndex fn F103:21-38 `fc::MftIndex sampleIndex()` dup calls=S187?,S192?,S239?
S782 record fn F104:11-19 `fc::MftRecord record(uint64_t number, uint64_t parentRef, const wchar_t* name, bool isDirectory)` calls=S191? called_by=S783
S783 sampleIndex fn F104:22-35 `fc::MftIndex sampleIndex()` dup calls=S187?,S192?,S239?,S782
S784 sampleEntries fn F107:9-19 `std::vector<fc::FileEntry> sampleEntries()`
S785 namesAre fn F107:21-33 `bool namesAre(const std::vector<fc::FileEntry>& entries, std::initializer_list<const wchar_t*> expected)` calls=S254?
S786 main fn F109:3-18 `int main()` entry dup calls=S254?,S775?
S787 image fn F110:8-15 `fc::ThumbnailImage image(int width)` calls=S257?
S788 tempFile fn F111:14-20 `std::wstring tempFile(const wchar_t* name)` dup
S789 writeBmp fn F111:23-48 `bool writeBmp(const std::wstring& file)` calls=S174?,S254?
S790 createFiles fn F112:19-31 `bool createFiles(const std::wstring& folder)` called_by=S791
S791 benchListing fn F112:33-58 `void benchListing()` calls=S265?,S790 called_by=S794
S792 benchMemory fn F112:60-78 `void benchMemory()` calls=S254?,S265? called_by=S794
S793 benchIndex fn F112:80-90 `void benchIndex()` calls=S361? called_by=S794
S794 main fn F112:94-101 `int main()` entry dup calls=S791,S792,S793
S795 fc namespace F113:5-28 `namespace fc::bench` dup
S796 Timer class F113:7-26 `class Timer`
```

## Imports
```
I F8 external=pathlib
I F10 external=ast,bisect,collections,datetime,json,os,posixpath,re,struct,subprocess,sys,urllib,warnings
I F12 internal=F13,F25,F33,F41,F47,F50,F55-F56,F60,F64,F76,F81,F87,F92,F96 external=commctrl.h,cwchar,cwctype,functional,iterator,knownfolders.h,memory,optional,roapi.h,shellapi.h,shlobj.h,utility,vector,windows.applicationmodel.datatransfer.h,windows.storage.h,wrl/client.h,wrl/event.h,wrl/implements.h,wrl/wrappers/corewrappers.h
I F13 internal=F17-F19,F28-F31,F37,F52,F79,F85,F96 external=cstddef,functional,map,memory,string,thread,vector,windows.h
I F14 internal=F13,F21 external=commctrl.h,shellapi.h,windows.h
I F15 external=cwchar,windows.h
I F16 external=string
I F17 external=cstdint,string
I F18 internal=F29 external=string,vector
I F19 internal=F17,F29 external=vector
I F20 internal=F21 external=cstdio,mutex,string,windows.h
I F21 external=string_view
I F22 internal=F23 external=algorithm,cstdint,filesystem,fstream,ios,iterator,utility
I F23 internal=F25,F29-F30
I F24 internal=F25 external=cwctype,utility
I F25 internal=F29 external=cstddef,cstdint,string,string_view,unordered_map,vector
I F26 internal=F27 external=utility
I F27 internal=F29 external=cstddef,optional,vector
I F28 internal=F18,F30 external=atomic,cstdint,vector
I F29 external=string
I F30 internal=F16 external=cassert,string,type_traits,utility,variant
I F31 internal=F17,F29 external=functional,string
I F32 internal=F33,F62 external=fstream,iterator
I F33 internal=F29-F30 external=map,string
I F34 internal=F35 external=algorithm,cwctype,string_view
I F35 internal=F17 external=vector
I F36 internal=F37 external=utility
I F37 internal=F19,F27,F29,F35 external=cstddef,cstdint,map,memory,string,vector
I F38 internal=F39 external=utility
I F39 internal=F29 external=cstddef,cstdint,list,memory,mutex,unordered_map,vector
I F40 internal=F41 external=utility,windows.h
I F41 internal=F19,F29-F30
I F42 internal=F43 external=shellapi.h,shlobj.h,utility
I F43 internal=F29 external=atomic,oleidl.h,vector,windows.h
I F44 internal=F45 external=shellapi.h,string,utility
I F45 internal=F29-F30 external=atomic,functional,ole2.h,vector,windows.h
I F46 internal=F47,F53 external=cstddef,shellapi.h,shlobj.h,shobjidl.h,string,wrl/client.h
I F47 internal=F18,F28 external=windows.h
I F48 internal=F49 external=cstdint,utility,vector
I F49 internal=F29 external=atomic,thread,windows.h
I F50 external=windows.h
I F51 internal=F23,F52 external=cwctype,limits,utility,windows.h
I F52 internal=F25,F30-F31,F64 external=atomic,memory,mutex,utility
I F53 internal=F28,F50 external=atomic,cstdint,shlobj.h,shobjidl.h,utility,windows.h
I F54 internal=F55 external=cstring,shlobj.h
I F55 internal=F29 external=string,windows.h
I F56 external=windows.h
I F57 internal=F58 external=cstdlib,shlobj.h,shobjidl.h,utility,windows.h
I F58 internal=F29-F30,F39
I F59 internal=F60 external=cstring,cwchar,cwctype,iterator,utility,vector,windows.h,winioctl.h
I F60 internal=F25,F30
I F61 internal=F62 external=windows.h
I F62 external=string,string_view
I F63 internal=F64 external=cstdint,vector,windows.h
I F64 internal=F31 external=atomic
I F65 internal=F66 external=algorithm,commctrl.h,utility,windowsx.h
I F66 internal=F29-F30,F96 external=functional,string,vector,windows.h
I F67 internal=F68,F74 external=algorithm,commctrl.h,iterator,windowsx.h
I F68 internal=F30,F35,F96 external=array,functional,string,vector,windows.h
I F69 internal=F21,F43,F70,F74 external=algorithm,cassert,cstring,cwchar,cwctype,iterator,shellapi.h,string,utility,uxtheme.h,windowsx.h
I F70 internal=F17,F19,F29-F30,F35,F39,F45,F96,F98 external=commctrl.h,functional,map,string,string_view,vector,windows.h
I F71 internal=F72 external=windowsx.h
I F72 internal=F30,F96 external=windows.h
I F73 internal=F74 external=algorithm,gdiplus.h,objidl.h,string
I F74 external=windows.h
I F75 internal=F76 external=vector
I F76 external=optional,string,windows.h
I F77 external=algorithm,windows.h
I F78 internal=F50,F56,F74,F79 external=algorithm,commctrl.h,dbt.h,dwmapi.h,shlobj.h
I F79 internal=F30,F66,F68,F70,F72,F77,F83,F89,F91-F92,F94,F96 external=functional,windows.h
I F80 internal=F81 external=algorithm,cwchar,dwmapi.h
I F81 internal=F96 external=string,windows.h
I F82 internal=F83 external=algorithm,cstdint,cstring,cwchar,cwctype,initializer_list,iterator,string,vector,wincodec.h,wrl/client.h
I F83 internal=F17,F29-F30 external=windows.h
I F84 internal=F85 external=commctrl.h
I F85 internal=F30 external=functional,string,windows.h
I F86 internal=F49,F87 external=cstdint,cwchar,iterator,memory,shellapi.h,shlwapi.h,string
I F87 internal=F29 external=windows.h
I F88 internal=F89 external=algorithm,commctrl.h,vector,windowsx.h
I F89 internal=F30,F96 external=functional,string,windows.h
I F90 internal=F74,F91 external=algorithm,shellapi.h,shlobj.h
I F91 internal=F29-F30,F96 external=functional,string,vector,windows.h
I F92 internal=F30,F96 external=windows.h
I F93 internal=F21,F94 external=algorithm,utility,windowsx.h
I F94 internal=F29-F30,F45,F96 external=cstddef,functional,string,vector,windows.h
I F95 internal=F96 external=algorithm,commctrl.h,cwchar,cwctype
I F96 external=string_view,windows.h
I F97 internal=F50,F58,F98 external=utility
I F98 internal=F29,F39 external=atomic,condition_variable,cstdint,deque,mutex,string,thread,unordered_set,windows.h
I F99 external=cstdio,vector
I F100 internal=F41,F99 external=string,vector,windows.h
I F101 internal=F18,F28,F99
I F102 internal=F77,F99
I F103 internal=F23,F25,F99 external=filesystem,fstream,string,windows.h
I F104 internal=F25,F99 external=vector
I F105 internal=F27,F99
I F106 internal=F30,F99
I F107 internal=F35,F99 external=initializer_list,vector
I F108 internal=F37,F99
I F109 internal=F99
I F110 internal=F39,F99 external=string
I F111 internal=F58,F99 external=cstdint,filesystem,fstream,string,vector,windows.h
I F112 internal=F25,F41,F60,F113 external=cstdio,filesystem,psapi.h,string,system_error,vector,windows.h
I F113 external=windows.h
```

## Relevance
```
R F8 support; imports 1; imported_by 0; calls 0 files
R F10 entry; imports 13; imported_by 0; calls 14 files
R F12 support; imports 34; imported_by 0; calls 32 files
R F13 core; imports 20; imported_by 2; calls 0 files
R F14 support; imports 5; imported_by 0; calls 1 files
R F15 support; imports 2; imported_by 0; calls 0 files
R F16 support; imports 1; imported_by 1; calls 0 files
R F17 core; imports 2; imported_by 6; calls 0 files
R F18 core; imports 3; imported_by 4; calls 0 files
R F19 core; imports 3; imported_by 4; calls 0 files
R F20 support; imports 5; imported_by 0; calls 1 files
R F21 core; imports 1; imported_by 4; calls 0 files
R F22 support; imports 8; imported_by 0; calls 6 files
R F23 core; imports 3; imported_by 3; calls 0 files
R F24 support; imports 3; imported_by 0; calls 1 files
R F25 core; imports 7; imported_by 8; calls 0 files
R F26 support; imports 2; imported_by 0; calls 1 files
R F27 core; imports 4; imported_by 3; calls 0 files
R F28 core; imports 5; imported_by 4; calls 0 files
R F29 core; imports 1; imported_by 23; calls 0 files
R F30 core; imports 6; imported_by 21; calls 1 files
R F31 core; imports 4; imported_by 3; calls 0 files
R F32 support; imports 4; imported_by 0; calls 4 files
R F33 core; imports 4; imported_by 2; calls 0 files
R F34 support; imports 4; imported_by 0; calls 1 files
R F35 core; imports 2; imported_by 5; calls 0 files
R F36 support; imports 2; imported_by 0; calls 2 files
R F37 core; imports 10; imported_by 3; calls 0 files
R F38 support; imports 2; imported_by 0; calls 1 files
R F39 core; imports 8; imported_by 5; calls 0 files
R F40 support; imports 3; imported_by 0; calls 3 files
R F41 core; imports 3; imported_by 4; calls 0 files
R F42 support; imports 4; imported_by 0; calls 1 files
R F43 core; imports 5; imported_by 2; calls 0 files
R F44 support; imports 4; imported_by 0; calls 6 files
R F45 core; imports 7; imported_by 3; calls 0 files
R F46 support; imports 8; imported_by 0; calls 8 files
R F47 core; imports 3; imported_by 2; calls 0 files
R F48 support; imports 4; imported_by 0; calls 2 files
R F49 core; imports 4; imported_by 2; calls 0 files
R F50 core; imports 1; imported_by 4; calls 0 files
R F51 support; imports 6; imported_by 0; calls 8 files
R F52 core; imports 8; imported_by 2; calls 0 files
R F53 support; imports 8; imported_by 1; calls 0 files
R F54 support; imports 3; imported_by 0; calls 2 files
R F55 core; imports 3; imported_by 2; calls 0 files
R F56 core; imports 1; imported_by 2; calls 0 files
R F57 support; imports 6; imported_by 0; calls 5 files
R F58 core; imports 3; imported_by 3; calls 0 files
R F59 support; imports 9; imported_by 0; calls 4 files
R F60 core; imports 2; imported_by 3; calls 0 files
R F61 support; imports 2; imported_by 0; calls 1 files
R F62 core; imports 2; imported_by 2; calls 0 files
R F63 support; imports 4; imported_by 0; calls 5 files
R F64 core; imports 2; imported_by 3; calls 0 files
R F65 support; imports 5; imported_by 0; calls 8 files
R F66 core; imports 7; imported_by 2; calls 0 files
R F67 support; imports 6; imported_by 0; calls 11 files
R F68 core; imports 8; imported_by 2; calls 0 files
R F69 support; imports 15; imported_by 0; calls 17 files
R F70 core; imports 16; imported_by 2; calls 0 files
R F71 support; imports 2; imported_by 0; calls 4 files
R F72 core; imports 3; imported_by 2; calls 0 files
R F73 support; imports 5; imported_by 0; calls 0 files
R F74 core; imports 1; imported_by 5; calls 0 files
R F75 support; imports 2; imported_by 0; calls 1 files
R F76 core; imports 3; imported_by 2; calls 0 files
R F77 core; imports 2; imported_by 2; calls 2 files
R F78 support; imports 9; imported_by 0; calls 16 files
R F79 core; imports 14; imported_by 2; calls 0 files
R F80 support; imports 4; imported_by 0; calls 2 files
R F81 core; imports 3; imported_by 2; calls 0 files
R F82 support; imports 12; imported_by 0; calls 4 files
R F83 core; imports 4; imported_by 2; calls 0 files
R F84 support; imports 2; imported_by 0; calls 3 files
R F85 core; imports 4; imported_by 2; calls 0 files
R F86 support; imports 9; imported_by 0; calls 5 files
R F87 core; imports 2; imported_by 2; calls 0 files
R F88 support; imports 5; imported_by 0; calls 5 files
R F89 core; imports 5; imported_by 2; calls 0 files
R F90 support; imports 5; imported_by 0; calls 12 files
R F91 core; imports 7; imported_by 2; calls 0 files
R F92 core; imports 3; imported_by 2; calls 0 files
R F93 support; imports 5; imported_by 0; calls 7 files
R F94 core; imports 9; imported_by 2; calls 0 files
R F95 support; imports 5; imported_by 0; calls 2 files
R F96 core; imports 2; imported_by 13; calls 0 files
R F97 support; imports 4; imported_by 0; calls 7 files
R F98 core; imports 11; imported_by 2; calls 0 files
R F99 core; imports 2; imported_by 12; calls 0 files
R F100 test; imports 5; imported_by 0; calls 0 files
R F101 test; imports 3; imported_by 0; calls 0 files
R F102 test; imports 2; imported_by 0; calls 1 files
R F103 test; imports 7; imported_by 0; calls 3 files
R F104 test; imports 3; imported_by 0; calls 3 files
R F105 test; imports 2; imported_by 0; calls 0 files
R F106 test; imports 2; imported_by 0; calls 0 files
R F107 test; imports 4; imported_by 0; calls 1 files
R F108 test; imports 2; imported_by 0; calls 0 files
R F109 entry; imports 1; imported_by 0; calls 2 files
R F110 test; imports 3; imported_by 0; calls 1 files
R F111 test; imports 8; imported_by 0; calls 2 files
R F112 entry; imports 11; imported_by 0; calls 3 files
R F113 test; imports 1; imported_by 1; calls 0 files
R A1 referenced; used_by 1
R A2 referenced; used_by 1
R A3 referenced; used_by 1
R A4 referenced; used_by 1
R A5 referenced; used_by 1
R A6 referenced; used_by 1
R A7 referenced; used_by 1
R A8 referenced; used_by 1
R A9 referenced; used_by 1
R A10 referenced; used_by 1
R A11 referenced; used_by 1
R A12 referenced; used_by 1
R A13 referenced; used_by 1
R A14 referenced; used_by 1
R A15 referenced; used_by 1
R A16 referenced; used_by 1
R A17 referenced; used_by 1
R A18 referenced; used_by 1
R A19 referenced; used_by 1
R A20 referenced; used_by 1
R A21 referenced; used_by 1
R A22 referenced; used_by 1
R A23 referenced; used_by 1
R A24 referenced; used_by 1
R A25 referenced; used_by 1
R A26 referenced; used_by 1
R A27 referenced; used_by 1
R A28 referenced; used_by 1
R A29 referenced; used_by 1
R A30 referenced; used_by 1
R A31 referenced; used_by 1
R A32 referenced; used_by 1
R A33 referenced; used_by 1
R A34 referenced; used_by 1
R A35 referenced; used_by 1
R A36 referenced; used_by 1
R A37 referenced; used_by 1
R A38 referenced; used_by 1
R A39 referenced; used_by 1
R A40 referenced; used_by 1
R A41 referenced; used_by 1
R A42 referenced; used_by 1
R A43 referenced; used_by 1
R A44 referenced; used_by 1
R A45 referenced; used_by 1
R A46 referenced; used_by 1
R A47 referenced; used_by 1
R A48 referenced; used_by 1
R A49 referenced; used_by 1
R A50 referenced; used_by 1
R A51 referenced; used_by 1
R A52 referenced; used_by 1
R A53 referenced; used_by 1
R A54 referenced; used_by 1
R A55 referenced; used_by 1
R A56 referenced; used_by 1
R A57 referenced; used_by 1
R A58 referenced; used_by 1
R A59 referenced; used_by 1
R A60 referenced; used_by 1
R A61 referenced; used_by 1
R A62 referenced; used_by 1
R A63 referenced; used_by 1
R A64 referenced; used_by 1
R A65 referenced; used_by 1
R A66 referenced; used_by 1
R A67 referenced; used_by 1
R A68 referenced; used_by 1
R A69 referenced; used_by 1
R A70 referenced; used_by 1
R A71 referenced; used_by 1
R A72 referenced; used_by 1
R A73 referenced; used_by 1
R A74 referenced; used_by 1
R A75 referenced; used_by 1
R A76 referenced; used_by 1
R A77 referenced; used_by 1
R A78 referenced; used_by 1
R A79 referenced; used_by 1
R A80 referenced; used_by 1
R A81 referenced; used_by 1
R A82 referenced; used_by 1
R A83 referenced; used_by 1
R A84 referenced; used_by 1
R A85 referenced; used_by 1
R A86 referenced; used_by 1
R A87 referenced; used_by 1
R A88 referenced; used_by 1
R A89 referenced; used_by 1
R A90 referenced; used_by 1
R A91 referenced; used_by 1
R A92 referenced; used_by 1
R A93 referenced; used_by 1
R A94 referenced; used_by 1
R A95 referenced; used_by 1
R A96 referenced; used_by 1
R A97 referenced; used_by 1
R A98 referenced; used_by 1
R A99 referenced; used_by 1
R A100 referenced; used_by 1
R A101 referenced; used_by 1
R A102 referenced; used_by 1
R A103 referenced; used_by 1
R A104 referenced; used_by 1
R A105 referenced; used_by 1
R A106 referenced; used_by 1
R A107 referenced; used_by 1
R A108 referenced; used_by 1
R A109 referenced; used_by 1
R A110 referenced; used_by 1
R A111 referenced; used_by 1
R A112 referenced; used_by 1
R A113 referenced; used_by 1
R A114 referenced; used_by 1
R A115 referenced; used_by 1
R A116 referenced; used_by 1
R A117 referenced; used_by 1
R A118 referenced; used_by 1
R A119 referenced; used_by 1
R A120 referenced; used_by 1
R A121 referenced; used_by 1
R A122 referenced; used_by 1
R A123 referenced; used_by 1
R A124 referenced; used_by 1
R A125 referenced; used_by 1
R A126 referenced; used_by 1
R A127 referenced; used_by 1
R A128 referenced; used_by 1
R A129 referenced; used_by 1
R A130 referenced; used_by 1
R A131 referenced; used_by 1
R A132 referenced; used_by 1
R A133 referenced; used_by 1
R A134 referenced; used_by 1
R A135 referenced; used_by 1
R A136 referenced; used_by 1
R A137 referenced; used_by 1
R A138 referenced; used_by 1
R A139 referenced; used_by 1
R A140 referenced; used_by 1
R A141 referenced; used_by 1
R A142 referenced; used_by 1
R A143 referenced; used_by 1
R A144 referenced; used_by 1
R A145 referenced; used_by 1
R A146 referenced; used_by 1
R A147 referenced; used_by 1
R A148 referenced; used_by 1
R A149 referenced; used_by 1
R A150 referenced; used_by 1
R A151 referenced; used_by 1
R A152 referenced; used_by 1
R A153 referenced; used_by 1
R A154 referenced; used_by 1
R A155 referenced; used_by 1
R A156 referenced; used_by 1
R A157 referenced; used_by 1
R A158 referenced; used_by 1
R A159 referenced; used_by 1
R A160 referenced; used_by 1
R A161 referenced; used_by 1
R A162 referenced; used_by 1
```
