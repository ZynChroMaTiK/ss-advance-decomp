# Classic difficulty menu offset

Moved the Classic difficulty list from Y=56 to Y=72: two 8-pixel tile rows lower.
The five-choice layout retains 16-pixel spacing. When Mental is unlocked, all
six choices use 14-pixel spacing so the final 16-pixel glyph fits at Y=142..157.
Drawing and mouse hitboxes share that spacing; Mental unlocking and blinking
remain unchanged. Original difficulties and co-op settings retain their layout.

Release game and native menu checker rebuilt successfully. The existing menu
suite passes 76,648 checks, including locked/unlocked Mental pointer selection
and blinking. Before copies and logs: `build/classic-difficulty-offset-2026-12-26/`.
