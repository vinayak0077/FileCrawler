# FileCrawler Benchmarks

Status: TEMPLATE. Every `TBD` must be replaced with a measured value. No multipliers are claimed until measured.

## Machine

| Item | Value |
|---|---|
| Laptop | HP Laptop 15s-fq5xxx |
| CPU | 12th Gen Intel Core i5-1235U, 1.30 GHz |
| RAM | 8 GB (7.68 GB usable), 3200 MT/s |
| GPU | Intel Iris Xe Graphics |
| System disk | 512 GB SSD (477 GB usable, 236 GB used); NVMe/SATA TBD |
| Windows version and build | Windows 11 (64-bit); build TBD |
| FileCrawler build | Release, MSVC /O2 /GL /LTCG |
| Explorer version | Built-in Windows Explorer, same OS build |
| Run as administrator (MFT search) | TBD |

## Method

- Each metric measured 5 times; the median is reported.
- FileCrawler numbers come from `FileCrawlerBench` (QueryPerformanceCounter, Markdown rows) and a stopwatch for UI-only metrics.
- Explorer numbers use a stopwatch or screen recording, 5 runs, median.
- Test folder: 100,000 generated empty files in one temp folder, same folder for both programs.
- Cold start: first launch after reboot, until the window is interactive.
- Idle memory: Task Manager working set, 5 tabs open, 60 seconds idle.
- Search: the same filename query on the same volume, time to first result and to full result.
- Antivirus and indexing state: TBD (same for both programs).

## Results

| Metric | FileCrawler | Windows Explorer | Faster |
|---|---|---|---|
| Cold start (ms) | TBD | TBD | TBD |
| List 100k-file folder (ms, warm cache) | 55.2 | TBD | TBD |
| Idle memory, 5 tabs (MB) | TBD | TBD | TBD |
| Search, first result (ms) | TBD | TBD | TBD |
| Search, complete (ms) | TBD | TBD | TBD |

## Raw FileCrawlerBench output

```
| Benchmark | Result |
|---|---|
| Working set, 5 listings (harness, no UI) | 6.1 MB |
| List 100k files (warm cache) | 55.2 ms |
| MFT index build, C: | skipped (needs admin and NTFS) |
```

## Where FileCrawler was not faster

TBD (list every metric where Explorer matched or beat FileCrawler, with the numbers).

## Notes

- MFT search requires administrator rights; without them FileCrawler uses WalkSearch, so report both if tested.
- The 6.1 MB working set is the harness with 5 listings and no UI. It is not the idle memory of the full app with 5 tabs, so it is not compared with Explorer.
- The 55.2 ms listing time is warm cache, measured by the harness. The Explorer figure must also be taken warm.
- MFT index build and MFT search were not measured (run skipped: needs admin and NTFS).
- Results apply to this machine only.
