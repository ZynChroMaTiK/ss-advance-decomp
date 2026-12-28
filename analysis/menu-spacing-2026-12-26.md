# Menu spacing, checkbox colors and pointer cycling ? 2026-12-26

Range controls now leave eight pixels below the bar. Controls rows containing
ranges occupy 24 pixels; other rows retain 16. The shared viewport computes visible
rows, scrolling limits, thumb size/position and pointer placement from row heights.
Drawing derives its viewport without changing navigation. Ordinary level/campaign/
mod/binding indexes retain seven rows and their original track rounding. The main
Settings sound-volume/Clear Data positions also leave a full tile after each range.
Range margins are not interactive.

Shared checkboxes use yellow outlines and filled marks. White focus borders and gray
unavailable controls remain. Right-click submits the same LEFT action as the keyboard
for adjustable Settings/Graphics/Extras/Controls and multiplayer numeric/rule/choice
values; text fields, navigation/action buttons and map selectors do not activate.
Reverse range clicks decrement instead of setting the absolute slider position.
The Win32 menu route handles the real right-button message; binding capture keeps
priority and records Mouse2. Gameplay input bindings remain owned by the controls
adapter. The public pointer API documents hover/activate/reverse as 0/1/2.

Multiplayer and Host game button groups are centered in the body below their fixed
titles, snapped to eight pixels with an eight-pixel gap. The optional Arena row
participates in centering. Join game uses centered, stacked labels and editable
values, with separate eight-pixel gaps and its Connect action below. Shared row-origin
and hit-height helpers drive drawing and pointer behavior. Host deathmatch/co-op
forms and menu titles retain their positions.

Both Release games rebuild. Eight focused suites pass in each build: 77,018 general
menu checks, 1,024 controls-menu checks, 95 injected-input frontend checks, multiplayer
menu/list and arena-selector suites, 46,217 settings checks, 23,905 Windows settings
checks, and presentation (1,288 main / 784 no-Vulkan checks). New assertions cover
margin clicks, variable-height wheel bounds, reverse values, inactive right-clicks
on buttons, real right-button routing, Mouse2 capture, yellow checks, and centered
button hitboxes with/without custom arenas. The old empty-footer pointer coordinate
was updated after recentering; its initial failed expectation remains in the logs.

333 menu captures per build match exactly, with output sentinels and readonly
navigation/palette checks. Preview was visually inspected. The preceding menu audit's
2,108 sealed artifacts remain unchanged. Evidence and before/after files are under
build/menu-spacing-2026-12-26; seal.py --check is read-only.

No gameplay, simulation/network clocks, renderer backends, assets, save/wire formats
or audio implementation changed. Focused validation only; no full-suite/campaign,
physical-controller/display/LAN/listening, sanitizer or FPS claim.
