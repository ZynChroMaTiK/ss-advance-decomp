# December development update

28 December 2026

This development update was released as [v0.8.0 Beta 2](https://github.com/ZynChroMaTiK/ss-advance-decomp/releases/tag/v0.8.0-beta.2). The text below records the status before publication.

The work below is implemented in development builds. **The public Windows download is still v0.8.0 Beta 1, released 22 October 2026, and does not contain these additions.** This website update does not publish a new game build. Some development code has not yet been published to GitHub.

## Deathmatch and co-op

- Host now offers a Deathmatch / Co-op choice. Separate map lists replace cycling through maps or selecting a campaign ZIP.
- Co-op supports all twelve original Serious Sam Advance campaign levels, grouped together, plus loaded custom campaigns. The host chooses the starting map, difficulty, player limits and gameplay rules, including friendly fire. Co-op can also be hosted alone.
- Lobby countdowns lead into gameplay. Deathmatch and co-op have their own scoreboards, with player ping, and share pause-menu and weapon-selection behavior.
- GBA, Software and Vulkan remain available in multiplayer. Each player chooses their renderer and visual enhancements in Options → Graphics.
- Music and effects run locally. Co-op audio timing has been corrected without synchronizing audio between peers.

## Controls and menus

Options → Controls brings keyboard, mouse and controller configuration together. Rebind actions and adjust mouse sensitivity, stick sensitivity, dead zone, inversion and controller button labels.

Menu rows now share layout and input behavior. Percentage settings use range bars, toggles use yellow checkboxes, and right-click cycles choices backward. Map, campaign, mod and achievement lists scroll with a bar that disappears when it is unnecessary. Locked base-campaign levels stay hidden; custom campaigns can show their complete level lists.

## Classic gameplay and weapons

Extras separates **Weapons: Original / Enhanced** from **Gameplay: Original / Classic**. Classic gameplay takes its difficulty behavior from the first Serious Engine games, including changes to enemy behavior, damage and player health regeneration. Mental becomes available after completing the campaign on Serious. Gameplay mode is independent of the HUD style.

Classic explosions and werebull attacks apply horizontal knockback according to target size. Shotguns push small enemies more gently and do not push large enemies. Kamikaze chain reactions have been adjusted, and dying kamikazes keep their explosion animation in place. Bosses can be infected with Prion in Classic gameplay.

Weapon checks cover firing intervals, a shared projectile muzzle offset, sprite-sized projectile collision bounds and the player cannonball fuse. Ordinary blood-spray sprites are now twice as wide and high in Classic gameplay; chainsaw blood retains its original size. Keep corpses preserves enemy remains, while multiplayer player corpses are removed on respawn.

## Achievements

The Extras menu includes **22 achievements**, with individual pixel-art icons. **Eight are hidden** behind a shared grey icon and concealed text until unlocked. Challenges include campaign and boss milestones, weapon feats and secret discoveries. Eligible kill totals count your own co-op kills.

Achievement notifications use the game's menu artwork and appear one at a time, both in menus and during play. The Extras popup toggle hides notifications without stopping progress tracking. **Clear Data in Settings also clears achievements.**

## Rendering, loading and audio

- Singleplayer rendering improvements also apply to multiplayer. Work includes Vulkan postprocessing, CPU HUD caching and clearer ownership of completed frames. Simulation remains at 60 Hz, independently of presentation.
- Fade transitions no longer impose a separate rendering limit. Pausing ends an active transition, and returning from a session restores the menu correctly.
- Mod loading reports the current phase and more detailed progress for images, graphics and compilation. Cache handling avoids unnecessary rebuilding of unchanged content.
- Floor and ceiling stains use more varied placement, smaller patches and rounded tile contours, with matching edge artwork.
- Music options include XM when available. MIDI and SoundFont percussion mappings have been checked against the original instruments.
- The end-of-level completion message can be dismissed without waiting for its song to finish. Classic HUD NETRICSA entry counts have also been aligned more closely with their frame.

Performance varies with the renderer, scene, resolution, effects and hardware. These changes are not a promise of a particular frame rate. Automated checks cover the affected gameplay, menus, rendering and multiplayer paths; broader hands-on playtesting remains valuable.

## The website

The Hallmark redesign is now the main layout, keeping the original logo, game lettering and animated green menu background. The map explorer, graphics gallery, downloads and older reference pages remain available. Reduced-motion preferences keep the background still.

For the contents of the available download, read the [Beta 1 release notes](https://github.com/ZynChroMaTiK/ss-advance-decomp/releases/tag/v0.8.0-beta.1).
