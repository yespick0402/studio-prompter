# PHASE 04 — physical device test plan (draft)
Use only artifacts from the accepted PHASE 03D run recorded in STATUS. Not yet authorized until 03D dual-platform integration passes.
This is the engine lab, not the final R2 UI, no file save/recovery, no real broadcast. Test only sample scripts. Keep existing v1.2.7 unchanged.
Windows x64: download Actions artifact, extract outer ZIP then inner ZIP, keep DLLs and plugins beside EXE. Use official Microsoft VC runtime if needed. macOS Apple Silicon 14.4+: extract outer ZIP then inner ZIP, run .app. Ad-hoc signed, not notarized, do not globally disable OS protection. Verify checksum against recorded inner ZIP SHA256 and source commit. No local development tools/Python.
Test approach: report OS version, machine model, displays and resolution/refresh rate, scale, test duration and actual observed symptoms. Test 60 Hz if available first, other modes separately. Use the built-in sample and 100k sample (replaces current text after confirmation). Use diagnostics copy during forward playback, not while stopped. Start with normal playback 30-60 s on each window, then at least 5 min with output visible. Initial proposed criteria: no visible persistent jitter, text disappearing, unintended jumps/stops, wrong formatting, missed latest edit; callback avg FPS near monitor refresh on 60 Hz (target 60, investigate <57), p95 interval ideally <=20 ms, report max and late counts rather than hide; software-hosted metrics do not prove physical cadence. Record edit publish latency, investigate small text/partial edit >100ms and global 100k edit >1s; thresholds are proposed investigation triggers, not user-approved relaxation of 60FPS/instant-update goal. 8h and 100 cycles are PHASE 09.
## User checklist (same for Windows and Mac)
1. Launch engine lab
2. Initial Korean/English text visible in preview
3. Output test window open and same text/line wraps
4. Preview Enter toggle / output unaffected
5. Whole character spacing with no selection
6. Selected word spacing
7. Selected word font, size, weight and color
8. Whole spacing reapply while keeping other individual properties
9. Selected paragraph line spacing
10. Whole blank spacing, explicit individual blank selection and zero spacing
11. Play and pause
12. Positive speed acceleration/deceleration
13. Zero speed immediate stop
14. Shift+left hold reverse, release immediate stop
15. Reverse focus loss stop
16. Shift+up/down visual line movement
17. Plain arrow keys do not move by line; editor typing safe
18. Live text insertion during playback
19. Live partial font/spacing/line/blank change during playback
20. Live global style change during playback
21. Reading location preservation after edit before current read line
22. Rapid edit latest revision reflected
23. Output left-right flip and lead line
24. 100k sample load, play, edit one character
25. 100k whole style change during playback
26. Five minutes output, copy diagnostics
27. Output close/reopen five times
28. Close app during layout calculation
Report actual results; failure reproduction and copied diagnostics without personal content. No claim of final UI or file functions. If user reports blocker, remain in PHASE 04 and fix/retest before PHASE 05.
