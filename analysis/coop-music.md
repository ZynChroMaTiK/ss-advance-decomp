# Private co-op campaign XM music

This page describes the authored-only `ssa_coop_session_music_start` path.
See [gameplay music](coop-gameplay-music.md) for native level and boss playback,
soundtrack replacements and the precedence of authored tracks and stops.

Implemented 2026-11-21 as a partial step for roadmap entry 17. Seventeen of the
eighteen retained entries remain delivered. This adds an optional synchronous
music consumer to the private session; it does not enable a playable co-op mode,
an output device, an audio worker or network/launch integration.

## Selection and playback

The existing campaign package supplies each map's initial XM and event bindings.
Successful living team ticks commit the highest newly fired bound event index,
matching ordinary campaign selection. An event with a lower index can therefore
replace an earlier higher-index cue on a later tick. A later cue selecting the
same track restarts it; repeated queries and rendering do not. Authored silence
and missing initial music produce silence. Asset gain and repeat/finish policies
are preserved. Event selection depends on shared events, not the render observer.

Cue history updates even with playback disabled, so late attachment selects the
current committed cue. Paused/rejected ticks consume nothing. The first fatal
batch and native-error states do not commit a new music cue. Pause, fatal, failed
and complete states return silent PCM without advancing music transport.

`ssa_coop_session_music_start` validates generation/tick and prepares the current
map's initial decoder and up to 64 referenced event decoders before publication.
Two cancellation checkpoints surround preparation. Failure leaves the session
unchanged. Playback uses the existing native XM decoder and audio mixer, including
its gain and output limiting. The supported sample-rate range is 8000–96000 Hz.

`ssa_coop_session_music_render` pulls signed 16-bit stereo PCM. It advances only
presentation, never the native world or gameplay clocks. Invalid, stale, busy or
disabled calls reject without writing output. `ssa_coop_session_music_info`
reports the committed cue, its tick, suspension state and rendered frame count.
`ssa_coop_session_music_stop` is idempotent and preserves cue history; explicit
restart begins the selected track with fresh decoder state.

All session calls and rendering require one thread or an external lock. There is
no implicit worker, concurrent mixer access, device ownership or audible playback
claim. Existing gameplay sound callbacks remain quiet; this does not yet route
native co-op gameplay effects. The subsequent [authored sounds milestone](coop-sounds.md)
adds optional sound events, ambient emitters and an observer listener.

## Map transitions and ownership

If music is enabled, advancement and fatal retry prepare a fresh destination music
consumer at the same sample rate alongside the candidate world, before the final
cancellation checkpoint. The old world and playback transport survive rejection,
cancellation or construction failure. Commit replaces both, returns to the map's
initial track and clears cue history. Disabled music remains disabled across the
transition. Inventory carry/reset continues to use the existing campaign policy.

Explicit final completion retains the existing inspectable world and suppresses
PCM. Closing the session releases every decoder before releasing its owned
campaign. The ROM remains borrowed under the existing session lifetime contract.
No input, asset, package, save, capability or network format changes were added.

## Validation and limits

[The validation report](coop-music-validation.json) records:

- 46 observer/map cases: 2/4/16 players, BSP/convex/wide maps, carry/reset and the
  64-track boundary.
- 3,680 actual single-player event/PCM comparison steps and 222 cue changes.
- 322 cancellation checkpoints covering attachment, advancement, retry and
  terminal completion, with mutating callback reentry rejected.
- Seven late-attachment/restart cases, fresh-entry retry, stale arguments,
  silent pause/fatal/error/completion, audible output and repeat/finish behavior.
- Original, Software and Vulkan rendering without gameplay state changes.

The PCM oracle uses ordinary single-player event selection and the existing
decoder/mixer. Retry comparisons construct fresh reference decoders, matching
the original frontend; rewinding an old decoder can retain different resampler
state. Output is compared digitally, not through a human listening test.
Controlled player placement, private void-floor hazards and test-owned ROM faults
are fixtures, not uninterrupted campaign playthroughs.

Strict GCC syntax checks pass for the session and native music fixture. The full
Linux CMake ASan/UBSan build at this earlier milestone encountered portability
errors, including misleading indentation in preview loaders, C11 array qualifiers
in godray tables and a missing limits header in native rendering. No full-session
sanitizer pass is claimed. The attempted build kept all warning and sanitizer
flags; unrelated trial portability edits were reverted. Existing component
sanitizer evidence is checked separately by the regression audit. The later
[gameplay music replay](coop-gameplay-music.md#verification) runs the actual
native session under sanitizers using out-of-tree compiler adjustments.

Other original enemy controllers, weapon/projectile execution, conversion,
team/self-damage policy, individual lifecycle, remaining audio, network admission
and launch integration remain unfinished. Preserve all 33 exclusions, Asterion,
installed packs, the user's ROM and saves. The replacement showcase remains later.
