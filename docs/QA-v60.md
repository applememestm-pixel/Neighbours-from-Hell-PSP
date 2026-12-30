# v60 verification (2026-12-30)

## Build and local assets

- Clean source checkout compiled with PSPSDK GCC 15.2.0 to the tested code-only EBOOT SHA-256 `5fefc78988cce6cfc2734c7d063fbb4506f8c34a40a9199405185e6d4d7616a4`. Executable DATA.PSP SHA-256 `8594c4d61c2b09107381f79986adaf63771113f076bd007d432678331bd56329`.
- Private local v59 metadata/resources were retained, executable replaced, and four WC animation pages were generated from the owner's own original graphics/XML. Re-generated page bytes match the tested private pages. No original artwork, soundtrack, recordings, photos, private save data, or original game-data files are published here.
- The private complete candidate has 2,519 unchanged existing files, one changed PBP (only executable section), four new local graphics cache pages. The original local v59 remains intact.

## Real PPSSPP controller / read-only debugger tests

PPSSPP 1.20.4; separate OS-level isolated guest/config and off-user-display Xvfb, no emulated memory writes, cheats, savestate injection, AI bypass, or physical console changes. Frame-scheduled genuine controller inputs are TAS-style tests, not a claim of human play or physical hardware speed.

- **17/17** episodes: real startup, directional movement accepted, camera pan, pause/selector and game shutdown. 115 private visual captures checked by independent QA (sampled scenes, not full completions of all episodes).
- **Sofa (second episode), old vs new:** exact installed v59 and v60 actual controller routes acquired laxative, applied to beer and hid. Both neighbor drink at frame 3368. Old: sit remote 3524 (130f), sit 3655 (155f), leave 3811, normal walk 1.6 world px/frame; WC action starts at 4249. New: leave 3524, urgent movement 3.6 world px/frame to the WC via authored room graph, WC action 3833. Arrival/reaction 416 frames (6.93 game seconds) sooner. Original registered toilet clip duration430f and paper25f preserved. Routine resumes, no catch. WC page prefetch observed; actual new route cache failure0, peak1,310,720 / 2,097,152 bytes. No claim that inaccessible original commercial HAL script was recovered.
- **Sofa full actual victory on exact locally repacked final candidate:** genuine input applied all five combinations, collected missing paper and other source items, activated all six tricks and four breakdowns. Authoritative score100 / raw100, auto-finish frame7116, final WON frame7212 (96-frame presentation), no timer finish and no manual exit. Cache peak1,445,888 / 2,097,152 bytes, failures0. The actual route reached raw100, not raw103; raw103 is covered by the separate controlled stress fixture below.
- **House tile A/B:** matched Peep camera X234/Y144.5 and guest phase. Horizontal x716 seam residual16.881→3.193; x204 residual5.137→1.954; horizontal y463 peak15.558→7.068 at 2× captures. This is equivalent-camera measured image improvement, not hardware FPS.
- **Thought glyph A/B:** Peep/Sofa sofa glyph colored bbox33×38→43×51; Sofa beer15×32→24×50 at 2× capture, exact source glyph and aspect retained. Alpha bounds generated for all 84 cells; no authored atlas image included in source.
- **Depth:** local source alpha overlap audit of 41 same-layer visible prop/door comparisons confirmed four nonzero inversion candidates (DIY living-room pieces10, BBQ wine114 and glass42, Mail mailbox142 overlapping PSP pixels). XML order places same-layer props before side doors; renderer now does so and preserves higher layers. Not every active variant/door frame has real gameplay visual proof. Bath source/destination doorway composite fragment overlap remains an uncertainty: these authored paired frames have not been proven erroneous in original commercial behavior.

## Controlled host-native tests

- Existing `make -C source test-native` passed in private fixture environment, including all17 scene/gameplay/visual import and tutorial/neighbor tests.
- `tools/audit-v60-runtime.c`: all17 source-declared score lists, same trick never re-awarded, breakdown bonuses preserved. Deliberately includes mutually exclusive alternative records for stress. Sofa source raw103 (88 base+5×3) bounds authoritative score to100; active reaction blocks completion and after settling waits96 frames. The commercial original exact combo cap remains unproven; authoritative max100 is the owner's explicit requirement.
- 224 controlled validations across 56 reachable source floor-variant cases, both directions, normal and chase contexts: same authored trigger hotspot, correct slip direction, no position teleport, no score twice. These are native controlled fixtures, not live full-level wins in every floor case.

## Scope

No physical PSP test was performed for v60. All17 startup/visual sampling is not a full 17/17 victory playthrough. Exact commercial original conditional HAL routines and every possible animation combination are not established. No private media or user data are part of this source branch.
