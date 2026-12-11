# PHASE 03D — integration gate preparation
Status: planned only; do not start before 03C dual-platform package gate PASS.
1. Start the actual extracted application on each runner without Qt SDK PATH and with bundled Qt plugins. Verify application version, Qt version, QPA and rendering backend explicitly.
2. Add an integrated test mode (not time-only --smoke) that exits nonzero on failed assertions; observe initial snapshot generation, preview and output showing the same generation, non-null scene graph/pixel evidence, no test mode data persistence.
3. Start forward playback, change positive speed, zero stop, protected reverse hold/release and focus loss, move by actual visual rows. Verify current playback states and positions; no UI keyboard injection into other apps.
4. Select character span and apply spacing/size/color, selected paragraph row factor, explicit blank factor. Verify source model, layout, preview/output generation and non-selected property invariance. Enter overlay preview only. Preserve actual output after revision changes and failure. Verify latest revision under rapid consecutive changes and correct logical offset at publication; 100k incremental and whole style update.
5. Record callback frame metrics and latency without claiming physical GPU or display testing. Validate actual GPU backend/monitor timings in PHASE 04.
6. Repeat open/close lab output and quit, verify no hang or stale worker access. Repackage and validate integrity and Qt source/notice accessibility. Verify actual macOS minimum deployment target. Test-package IDs must differ from v1.2.7.
7. Document platform/runner limits and provide user test checklist only after both validated artifacts. Real monitor/user test gate PHASE 04; no actual broadcast, no production release.
