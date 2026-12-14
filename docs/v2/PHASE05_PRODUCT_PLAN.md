# PHASE 05 — 제품 UI 기초 및 편집·대본 관리 / 디자인 R1
2026-12-14 KST. 제안 / 사용자 검토 대기. 실행 제품 코드 변경 금지 until UI approval.
## 기준
- Native engine v0.4.19 source 933b378d64ed0fda3c45e0cb86388c22aee8a58e, both OS 160/160 run 49266151063. User reports overall performance satisfaction and requests next step; subjective acceptance only, individual R10 checklist/diagnostics not provided. Carry quantitative/physical open items to final gate; do not claim numerical pass or waiver. Windows prior functional evidence retained; Mac actual PHASE 09. No main change.
- PHASE02 approved layout plus PHASE04 R5/R6/R7 override older contradictory rules. Keep selection/no selection single controls, global blank factor only, individual blank via selected paragraph row factor, independent mirror X/Y output only, Enter preview only, protected reverse retains signed speed after release, Space pause/resume signed speed, focus switch normal playback, follow toggle, exact current geometry and latest-generation coherence. No extra general line-step buttons.
## R1 visual proposal
- [Standalone interactive layout prototype](prototypes/Studio_Prompter_Phase05_Design_R1.html). HTML planning only; no Electron/browser product, no actual file write/read, no true native rendering, no real output, no native timing, no reliable exact selection formatting; demo controls simulate placement only. Open locally in browser. Not for actual broadcast.
- Dark neutral base #17191d, panels #202329, dividers #363a42, primary action #397abd, live state #55ba92, ordinary text #e8e9ec; high contrast, restrained visual effects. Proposed colors and sizes not final until user approves.
- Top row: product/file/dirty indicator, new/open/save, settings, distinct start/end output; standard OS file menu includes save-as and export. Toolbar: single font/size/weight/decorations/foreground/highlight/clear highlight/tracking/row/global blank/alignment/background. Dedicated scope/mixed-format notice, cursor displays values and selection behavior preserved. Responsive groups, no hidden important action.
- Center: left editor and independent zoom, search/replace, follow ON/OFF; right aspect-fixed preview and lead/Enter adjacency, independent output mirror. Drag divider, editor/preview/split modes. No new separate sidebars required. Bottom: timeline with marker support later, home, play/pause, nonnegative regular speed, time fields (estimated total/remaining, actual run, elapsed), view mode controls. Diagnostic detail behind status action, short status only in main.
- Settings: screen/output, playback/shortcuts, presets, files/recovery, advanced diagnostics. No duplicate main preset buttons; no alert position/duration options. PHASE06/07 features shown as placement placeholders only; no fake completed implementation. Native output has no operator UI.
- Proposed min desktop width 1024 logical pixels; adapt wrapping/overflow and preserve preview at 1280x720, FHD/QHD/4K, mixed DPI. Exact target min size to validate in implementation, not guaranteed by prototype. Use native Qt widgets + existing Qt Quick renderer; no heavy animation/effects.
## Implementation order after user approval
1. PHASE05-01 product shell + design tokens, preserve verified engine and all regressions; app/diagnostic isolation, split and view modes, responsive geometry.
2. PHASE05-02 editor correctness: E01–E05/F01–F08/V01–V02/N02, Unicode/IME, cursor/selection, Undo/Redo (text and format), find/replace including newline, paste plain/default vs supported rich, independent zoom and mixed state. No new native rendering path.
3. PHASE05-03 TXT format and compatibility D01–D03: inspect v1.2.7 reader/writer fixtures first, human-readable UTF-8 text metadata schema proposal before implementation; ordinary TXT preserves current settings but not prior position-based styles; version/invalid ranges/delimiter collision/BOM/CRLF/empty lines; no executable import. Save choice default proposed include settings for fidelity, pure TXT explicit; show loss warning and preserve originals. No custom file extension.
4. PHASE05-04 safe file lifecycle and recovery D04–D05: atomic writes, dirty state, save-as, external modification conflict, failed/cancelled save keeps document, separate recovery drafts never overwrite source, restore/discard/cancel, isolated data paths.
5. PHASE05-05 Windows actual editor/file/recovery test after dual OS CI, Mac actual deferred PHASE09 per user. Keep 160 prior integration assertions or equivalent strengthened evidence; no regression to engine performance/reading anchors. Native product version increment only when implementation starts.
## Later phases
PHASE06 actual output monitor/geometry/fullscreen/lead/marker/device handling; PHASE07 preset/shortcut/time features; PHASE08 integrated UI polish and user approval; PHASE09 8-hour/100k/100 start-stop, GPU/cadence/resource/remaining latency targets, Mac actual and unresolved R10 metrics; PHASE10 explicit release approval only.
## Review
Inspect professional dark style, toolbar order, editor/preview split, bottom playback/time, settings/file dialog grouping. R1 is proposed, not approved. User can request adjustments or approve to start PHASE05-01. Prototype supports sample editing, split drag, view modes, basic preview style demonstration, visual controls/dialogs and playback illustration. Exact native behaviors not implemented in HTML.

## R1 direction accepted / PHASE05-01 candidate
- User next instruction accepted direction. v0.5.0 shell implemented, two toolbar rows for fit, no dummy time readouts, file/search disabled, settings category placeholders, diagnostic dialog, three workspace modes. Detailed visual polish, true editor/file/timing/monitor functionality remain in scheduled phases. CI pending, no final visual or numeric performance acceptance.

## PHASE05-02A candidate
- v0.5.0 accepted both OS 167/167; v0.5.1 implements E03 literal find/replace with exact UTF16 offsets and one undoable batch, max 10000 matches/1M result. Ctrl/Cmd+F, inline panel, previous/next, case and newline search. No fake file/zoom functions; follow B/C for whole-format history, clipboard/IME and independent zoom. CI pending; see STATUS.

## PHASE05-02A-R1
- Default line-break-ignoring literal search, original UTF16 selection, optional exact search, explicit LF exact and permitted replacement. Implicit cross-line replacements atomically rejected as safety default, no silent paragraph deletion. User requested CI result buttons; AGENTS records workflow. v0.5.2 CI pending.

## PHASE05-02B1 candidate
- A-R1 verified both OS 187/187. B1 v0.5.3 native Qt undo stack default font/blank custom items, grouped with native format edits, no full-document copies; buttons, control refresh and new regressions. Background separate view state, paste and zoom outstanding. CI pending.

## PHASE05-02B1-R1 candidate
- v0.5.3 core failed on both OS exact whole-format undo. v0.5.4 stores first initial block char format and default font together; original equality retained, extra focused diagnostics and empty/color cases. CI pending; B2 blocked.

## PHASE05-02B2 candidate
- v0.5.4 accepted. v0.5.5 safe clipboard insertion (plain default; separate rich allowlisted character properties only; destination paragraph settings, exact text comparison, fallback, limits and one undo) and background history without rebuild. No new paste shortcuts, physical clipboard and IME pending. Next C after CI.

## PHASE05-02C candidate
- v0.5.5 accepted 209/209 both OS. v0.5.6 view-only 50–200% existing editor scale, default 100%, no persisted zoom yet. Native QGraphicsProxyWidget, no format/history/engine mutation, focus forwarding, synthetic IME. Proxy physical candidate windows and DPI/interaction/performance pending. CI required before TXT compatibility. STATUS details.

## PHASE05-02C accepted / next work
- v0.5.6 accepted both OS 225/225 (run 49292571590, source 7ff93cb970dfb82c0b1bc667126c68f178e2f08f). Start PHASE05-03A by inspecting actual main v1.2.7 TXT reader/writer and fixtures; design compatible, versioned UTF-8 plain TXT/metadata TXT and roundtrip plan before implementation. No new runtime change in handoff. Physical IME/clipboard/DPI/long-run checks and outstanding numerical goals stay open. See STATUS for evidence.

## PHASE05-03A proposal
- Actual legacy and native source investigation recorded in PHASE05_TXT_FORMAT_PLAN.md. Proposed versioned human-readable native footer, legacy compact/old delimiter import, pure TXT and fail-safe handling, tests and substage split; compatibility not yet tested. v0.5.6 unchanged, design only; no new CI. Next 05-03B codec after proposal review; 05-04 lifecycle before real file actions.

## PHASE05-03B candidate
- User approved 05-03A. v0.5.7 independent validated value-model codec and dedicated CTest; no live file actions or engine changes. Actual compatibility converter 05-03C, native capture/restore 05-03D, lifecycle 05-04. Both OS CI pending; preserve 225 integration checks and engine regressions.

## PHASE05-03C1 candidate
- v0.5.7 accepted (run 49299879433 both OS 52 TXT + 225 integration and engine regressions). Split C into C1 legacy envelope/global conversion, C2 bounded inert HTML positional import. v0.5.8 C1 candidate; CP949/EUC-KR and real legacy DOM fixtures still open. No file lifecycle enabled; CI pending.

## PHASE05-03C2 candidate
- C1 accepted both OS 52 native TXT/28 legacy/225 integration. v0.5.9 inert legacy HTML subset converter and additional tests; no executable import, exact text check, unsupported format warnings. Actual browser-derived fixtures, explicit Korean legacy encoding review, and native document capture/restore still pending. File lifecycle remains 05-04. CI pending.

## PHASE05-03C3 candidate
- C2 accepted both OS 52 TXT/51 legacy/225 integration. v0.5.10 explicit CP949/standard two-byte EUC-KR input, runtime no new dependencies, real Chromium DOM fixture generation from pinned actual writer functions and both OS native verification. No full legacy Electron execution or exact visual equivalence claim. CI pending, 05-03D native document integration next after gate.

- C3-R1 accepted v0.5.10, run 49309589420 both OS 68 TXT/51 legacy/24 real DOM/225 integration; see STATUS for evidence.

## PHASE05-03D1 candidate — v0.5.11
- Split D into D1 read-only actual QTextDocument capture and detached restore, D2 live editor/controller baseline tracking and controlled swap/atomic failure, D3 actual preview/output pixel/geometry/history regression and export contract before file lifecycle 05-04. D1 new script_document.hpp/cpp uses explicit caller-owned global brush/row/alignment baseline, actual document default font/global blank and explicit canvas background; no arbitrary caret sampling. Collect text from blocks and verify raw text (NBSP, tabs, ZWSP, UTF16 offsets, leading/trailing empties), supported sparse character properties, block initial char format separately, row/alignment, no brush versus solid RGBA. Reject unsupported format/object/gradient/soft separators or invalid schema; no silent clamp. Detached document built with undo disabled, validated native value and exact raw text/offsets, clean history/modified flag; plain import uses supplied baseline only. No live editor swap, no file actions, no renderer changes, no disk I/O. Full native QFont attributes outside schema, exact raster/resolve-mask fidelity, brush inheritance normalization and baseline ownership/history require further validation. New script_document_tests offscreen CTest uses real Qt document, captures read-only, checks rich ranges/first-empty-terminal initial styles, plain baseline, failure isolation, deterministic recapture of supported properties, 100k memory-only test. Existing 4 CTest targets and 225 GUI checks retained. Both OS CI pending, no physical/performance waiver, main unchanged, no release. Next D2 only after successful logs.

- D1-R1 accepted v0.5.11 source de30d681df5d6169265c97827b227269feaed970 run 49378661577 attempt 2 both OS TXT68/legacy51/DOM24/document22/GUI225; see STATUS for evidence.

## PHASE05-03D2 candidate — v0.5.12
- Live internal memory-only capture and validated document replacement integrated in Lab; separate global row/alignment/brush choices recorded with native undo commands for whole-document formatting, selection changes do not replace globals; staged documents initialize choices. Document default font and blank factor retained as existing actual values; independent background state used. No arbitrary caret-based global inference. Reconnect document-specific layout and search signals on swap; editor undo/redo signals remain attached, clean new history, cursor and reading position reset, playback paused, view zoom retained. Cancel obsolete worker generation and reset logical/render snapshots; explicit null Surface snapshot discards old scene graph (normal incomplete viewport retains prior valid scene unchanged). New generation then publishes through existing worker path. Invalid staged data does not mutate live document or engine. Internal controller only, file actions remain disabled until 05-04 dirty/path/atomic/recovery lifecycle. Added packaged real GUI assertions for baseline whole/partial/undo/redo, read-only capture, invalid input isolation, actual swap, preview+output generations, plain baseline, new document edits/undo/redo/search; prior 225 assertions and all five CTest targets retained. Actual CI pending; no claim of exact raster or cross-renderer fidelity. D3 next after verified pass: actual before/after pixel/geometry evidence, canonical capture/restore and pure export contract, unsupported property/empty paragraph details, pending numeric and physical tests not waived. Main unchanged, no release.
