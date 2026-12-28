# Custom campaign stories and The Asterion Signal

Corrected 2026-10-25 after the user's clarification: campaign briefings mean the
original story screens ("2113 AD, Abu Simbel...", Egypt ending and Rome ending).
The separate NETRICSA-style briefing UI and automatic per-level briefing adapter
have been removed. Original in-game NETRICSA behavior is unchanged.

## Shared original presentation

`ssa_campaign_screen_init_custom` loads the original screen resources and installs
authored text/images into its existing native `campaign_story.c` controller.
It retains the stone background, 96-pixel left text window, original small font,
21-row tile ring, text alpha fades, global fades, blinking skip prompt, image
entrance/exit motion and 128x128 four-sprite composition on the right. Authored
text wraps using original glyph metrics and the two-pixel inset. A first paragraph
followed by a blank line is white; body text uses the original yellow palette.
No NETRICSA header, grid, text-box border or extra per-map screen remains.

Original ROM campaign data still takes the unmodified controller path and original
row/font/palette handling. Custom images use validated opaque RGB555 pixels; they
do not replace the original UI font/background palette.

Up/W pauses scrolling; Down/S accelerates it fourfold; Right skips the current
hold. Enter/Space/Escape/Tab and mouse click skip the story through original fade
timing. Story presentation freezes gameplay. Initial waiting is hold+180 ticks,
followed by quarter-pixel-per-tick scrolling, hold+300 ticks, image exit and fade.
Multiple panels share one controller and one music start rather than restarting
music and black-fading between every image.

## Authoring

`campaign.chapters` admits these records:

```
{"event":"intro","cutscene":"my-mod:cutscene/intro"}
{"event":"chapter-end","afterMap":"my-mod:map/chapter-last","cutscene":"my-mod:cutscene/chapter-end"}
{"event":"ending","cutscene":"my-mod:cutscene/ending"}
```

There is at most one intro/final ending and one chapter-end per nonfinal map.
Each cutscene contains 1–4 panels, with text and an opaque 128x128 indexed image
using the shared campaign palette. `durationMs` supplies the base hold converted
to 60 Hz ticks, not a forced total playback duration. 2000 ms reproduces the
original hold value of 120 ticks; the controller adds its original waits and the
time required to scroll the text. Values remain bounded to 1000..600000 ms.
`overlay:false`, `skip:"allowed"` and `replay:"normal-entry"` are supported.
Voice/subtitle adapters remain unavailable. ASCII text is bounded to 2047 bytes,
48 explicit newlines and a 256-row wrapped buffer; literal `*` markup is rejected.
The campaign title metadata is a single printable ASCII line of at most 63 bytes.

Unused-ROM music references remain `base:music/unused-72`, `unused-79` and
`unused-80`. Songs are loaded from the user's ROM, never distributed with the mod.
Music volume/style/mute apply, and original controller fade requests are serviced.
The next level restores its XM. Chapter stories run at the authored map exit,
before advancing, and cannot replay on the next frontend tick. Retry skips stories;
later level selection does not replay intro. The final ending returns browser
sessions to Main or closes direct CLI sessions. Smoke mode bypasses stories.

`map.netricsa` returns to unsupported draft status in the static campaign compiler
and linker. This does not change the original game's NETRICSA feature.

## Runtime and cache

Campaign profile versions5..8 and `campaign-presentation-v1` remain the optional
story-container gate. Versions1..4 keep their prior identities. `presentation.bin`
now uses `SSAPRES2`; the mistaken unreleased `SSAPRES1` layout is rejected rather
than interpreted as chapter events. Compiler changes invalidate cached content.
The flat adapter still invokes all native consumers; no validation is bypassed.

Header: magic8, u32 count1..32, zero reserved u32. Each 34900-byte record contains
five little-endian u32 fields: event0/1/2 (intro/chapter-end/ending), map index,
base hold ticks60..36000, song0/0x72/0x79/0x80, image-present1. Then NUL-padded
title[64], text[2048], and 128x128 little-endian RGB555 pixels. Pixel bit15 is zero.
Ordering is intro, ascending chapter map indices, ending; at most four adjacent
panels per event/map with matching music. Chapter-end cannot reference the final
map, intro is map0 and ending is the final map. Text/padding and exact byte count
are validated before admission. Payload pointers borrow immutable owned storage.

## Example and checks

The editable installed source is `mods/asterion-signal.gro`; generator and original
art remain in `editors/slade-ssa/examples/asterion-signal/`. The pack now has an
intro, a chapter ending after Meridian Gallery, and a final ending after Lens of
Asterion. It contains no per-level NETRICSA definitions. Maps/props/textures/XM
remain, with story artwork fitted to the original square image size.
The previous pack is backed up under `build/asterion-story-correction/previous.gro`.

`scripts/test-mod-presentation.py` exercises source/cache and linked admission,
three story events, keyboard/mouse controls, original scrolling and fade timing,
multiple moving panels, XM handoffs, frozen gameplay, chapter-once gating,
browser selection/retry/completion/return and 12 rehashed malformed packages.
Software/GBA snapshots are in `build/asterion-validation/`. Tests select exit
sectors to verify transitions; they are not campaign playthroughs.
`ssa_native_campaign_screen_check` separately verifies the original path across
27 localized/input scenarios and 87,851 assertions. See the validation JSON.


## Example refinement (2026-10-25)

The installed Asterion archive preserves all 256 entries of the original Egypt
world palette in their original order. New artwork is quantized into that table,
so original sprite indices retain their colors. Fence material uses a dedicated
128x128 indexed image with index-zero transparency from its source alpha, rather
than a masked wall-texture derivative. Source artwork and its prompt are retained
under the example's art-source directory.

The three maps have 11/13/12 convex sectors: octagonal courts, narrow passages,
stepped galleries and routes around blocked fence openings. Props have individual
sizes. Generator connectivity and native geometry admission pass; these remain
exploration maps, without unsupported custom enemy or gameplay adapters.
Eight-channel XM arrangements use eight synthesized instruments, twelve patterns
and distinct motifs at 104/112/120 BPM. Offline native decoding covers a complete
loop per track without clipping or unintended gaps; this is not a listening review.

Story text starts with three empty rows for the introduction and two for the
chapter/end screens, matching the original data. Custom heading detection skips
this prefix so the heading remains white. The original ROM path is unchanged.
Source and linked presentation runs each pass 8,666 checks, including palette
identity and prefix handling. Original story checks pass independently. See
asterion-redesign-validation.json and mod-presentation-validation.json. Backup:
build/asterion-redesign-final/previous.gro. No full campaign playthrough was run.
