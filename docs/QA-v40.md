# v40 verification (2026-12-27)

The released code-only EBOOT.PBP has SHA-256 `fa499a22347c9eb6edf3ea3de3ccdc98f48a6e483e502f357414f6bab89912c9`. Its DATA.PSP section SHA-256 is `37487b6f0f9ea52650f302c133b56f23f53d3c577f00a33e38bc221ceb15740b`, exactly matching the locally tested v40 PBP that used the owner's original local resources. The code-only PBP contains ONLY PARAM.SFO and DATA.PSP; ICON0/1, PIC0/1, SND0, DATA.PSAR are all empty.

With compatible owner-provided resources, verified in PPSSPP: both localized credits screens; lossless selector card and briefing atlases; 65/65 short directional menu presses; true save records retained; strict inventory/controller behavior; real Peep playthrough won 100% (4 pranks), persisted save, exit zero. Native recipe test 144/145 (one unresolved source recipe); 17-episode startup coverage on v38. Not all episodes were completed in the v40 emulator run. Physical PSP v40 copy was verified; real hardware gameplay on v40 remains to be confirmed. Selector timing (emulated guest) ~16.5 ms per repeated selection, first cache fill ~0.63 s; not physical Memory Stick measurement.

This is an asset-free source/code release, not a redistributable full commercial game. It cannot be played until compatible local game resources are prepared.

Independent release packaging test: built the selected public source with PSPDEV and rebuilt DATA.PSP byte-for-byte (SHA above); native 17-cell menu navigation test passed. The local upgrader generated the complete 13-file v40 difference from compatible v37 source; every expected SHA matched the previously tested localized output. The code-only public ZIP contains no owner resource directory.
