# Pause and menu presentation after Vulkan gameplay

The pause screen and return-to-menu path correctly updated their CPU images,
but left Vulkan presentation and used a GDI window blit. The window could keep
showing its last gameplay frame, making working menus appear frozen. Earlier
rendering checks covered device frames and CPU captures separately, without a
launcher pause/resume/quit sequence on the active Vulkan presentation path.

The launcher now retains Vulkan as the window presenter once it has presented a
Vulkan frame. Pause, quit confirmation, main menus, notices, fades and other
overlays still use their existing CPU drawing. Their complete offscreen image,
including GDI text and bars, is uploaded through the same swapchain. A scene
renderer change does not discard the window presenter: Software and GBA/Original
continue to generate their own CPU pixels. Sessions that start with those modes,
and Vulkan-disabled builds, retain their GDI presentation path. Vulkan failure
still falls back to GDI; device-loss recovery is not expanded by this fix.

This avoids normal window-level API switching. The
[Win32 Vulkan surface documentation](https://docs.vulkan.org/refpages/latest/refpages/source/VK_KHR_win32_surface.html)
notes that successive uses of a native window by different graphics APIs can
interfere. No shader, geometry, interpolation, gameplay clock, weapon, muzzle,
fuse, asset, save or wire changes are involved. `App` remains in static storage.

## Regression

`ssa_menu_presentation_win32_check` embeds the actual launcher and sends native
keyboard messages. For Software, GBA/Original and Vulkan, with VSync off and on,
it enters pause, changes selection, resumes and verifies gameplay progression,
pauses again, confirms quit and returns to the main menu. It checks menu input,
notices, resize, scene-renderer changes and windowed/fullscreen transitions.
Game ticks stay frozen during pause. On Vulkan, each CPU UI frame must be passed
to the real swapchain presenter, with the exact composed pixels. The test uses
hidden windows and does not claim a physical-monitor observation.

The new regression failed before the fix at the first Vulkan pause presentation:
the swapchain-present count did not advance. The failure log is retained in
`build/menu-presentation-2026-12-20/regression-before.log`.

The fixed native regression passes 1,136 checks across six renderer/VSync cases,
64 presented frames and 24 CPU-composed Vulkan UI uploads. The Vulkan-disabled
run passes 700 checks across four legacy-renderer cases and 36 presented frames,
with no Vulkan uploads. Synchronization validation reports no errors.

Run `python scripts/verify-gpu-effects.py --menu` after main Release, isolated
co-op acceptance and `build/menu-presentation-2026-12-20/no-vulkan` Release builds.
The Vulkan-disabled build also needs `ssa_menu_presentation_win32_check`; its
`--no-vulkan` mode covers both legacy renderers. The gate runs the new transition
test with synchronization validation and retains both earlier rendering gates,
fresh co-op teams, native comparisons and component sanitizers. Its evidence is
[menu-presentation-validation.json](menu-presentation-validation.json). Preserve
the two before executables and historical rendering reports. `--resume` retains
the existing source/binary/log checksum requirements.

This is a UI presentation correction, not a new performance claim. The existing
timing pairs are regression measurements. Ordinary audio failed-close ownership
and the stale legacy transitive audit remain separate open items.

The final `--menu` gate passed: both earlier rendering gates, 30 focused CTests,
component sanitizer suites, exact image comparisons, frontend resize and six
fresh campaign teams in each prerequisite gate. Post-run verification matched
all 453 source/binary/input entries, three prerequisite reports and 51 recorded
run logs. The main Release executable and the Vulkan-disabled game were rebuilt;
no installed pack, save or historical validation report was overwritten.
