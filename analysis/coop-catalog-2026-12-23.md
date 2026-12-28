# Loaded co-op campaign catalogue — work in progress

The loaded custom-campaign selector is implemented. **The complete requested
feature is not finished:** the Advance Remake Egypt/Rome entries currently have
names and level lists only, and cannot start a co-op session. The choice between
original campaign behavior and adapted remakes is awaiting the user's answer.
Do not describe these entries as playable or this task as complete.

## Implemented behavior

Multiplayer > Host > Co-op offers Campaign, Start level, Players (2–16),
Friendly fire, UDP port and Create lobby. It uses enabled campaigns already
admitted by the mod library. The host selects all game options. Join automatically
matches the host's content and starting level against the guest's own enabled
catalogue; it does not open a ZIP picker or transfer assets. Missing content
prevents readiness and tells the guest to enable the matching campaign and rejoin.

An admitted runtime campaign is reopened and its identity is checked before
constructing a launch. Its map and audio bytes stay unchanged. Additional players
receive deterministic nearby starts validated by the existing co-op clearance,
separation and reserved-area checks, plus a short native collision walk. The walk
rejects blocked routes, hazardous/moving/exit sectors, excessive floor steps,
scenery collisions and reserved actor areas. All campaign maps must support the
chosen roster. Preparation fails without replacing a previous valid launch when
that roster cannot be placed.

Private SSACSP02 spawn metadata binds the host's starting level into the existing
content identity. SSACSP01 still accepts its original reserved-zero header. No
lobby, checked-transport or gameplay packet layout changes. A lobby launch checks
that the selected map agrees with the admitted package. Existing direct package
APIs remain available to tools and fixtures.

Refreshing loaded content invalidates a previously sealed launch, so disabled or
replaced campaigns cannot silently remain available to guests. Campaign selection
survives refresh when its kind, title and identity still match.

## Base campaign decision

The existing co-op session supports authored custom campaigns; it explicitly
rejects the original ROM script interpreter. The existing editor importer in
`editors/slade-ssa/backend/original_maps.py` calls its output geometry drafts and
states: “This is not a behavioral level converter.” It changes some geometry and
omits original script/encounter semantics. Using those drafts as the original
campaign would silently change the requested experience.

The pending question is whether Advance Remake means original Egypt/Rome
encounters and scripts in co-op, or explicitly adapted remake campaigns. The
former needs a native original-campaign co-op adapter; the latter needs validated
remake content and progression. Neither is implemented by the catalogue entries.

## Validation and preservation

Evidence is under `build/coop-catalog-2026-12-23`. Its `before/` directory preserves
953 files and its protected-input manifest covers 524 ROM, installed mod and
profile inputs. Earlier reports and failed diagnostics remain untouched.

Main Release/all targets, isolated acceptance, and a fresh SSA_VULKAN=OFF frontend
build pass. Each native catalogue fixture passes 540 checks including selected
maps, immutable campaign bytes, deterministic package construction, cancellation,
and loaded Karnak rosters of 2/4/8/16 players with 120 neutral simulation ticks.
Both native frontends pass automatic loaded Karnak matching and 120 synchronized
ticks, plus starting at the second level of an authored campaign.

The broader gate in `regression-01/validation.json` passes: eight multiplayer
renderer cases, 38 CTests, pause/menu/fade checks, four Vulkan synchronization
suites, exact before/after GBA/Software/Vulkan captures, and six fresh campaign
teams. The 2/4/16-player teams with both Friendly fire settings finish in 3,208
ticks with matching peers (44 processes); FF-on teams also exercise packet faults.

Linux ASan/UBSan/leak checks in `sanitizer-01/validation.json` pass all 540 native
catalogue checks. This is component coverage, not full-engine sanitizer coverage.
After the broad gate, the base-entry failure message was clarified and a native
frontend regression was added for disabling previously matched guest content.
The final main/all, no-Vulkan and isolated acceptance rebuilds pass in
`finish-checks-01/validation.json`. Both package fixtures pass 540 checks again.
Both frontends pass the disabled-content regression: refresh discards the old
package, the guest remains unready, and host Start cannot launch the team.
Re-enabling the campaign makes it available for preparation again. Both also
check the explicit unavailable-base message without losing a valid loaded launch.

`analysis/coop-catalog-validation.json` records this as a partial implementation,
with passing loaded-campaign work and pending base-campaign support. The current
sources and binaries are copied to `after-loaded-catalog/`; the milestone manifest
and preservation checks are retained in the dated evidence directory. Reproduce
the focused Windows checks with `finish-checks.py` after changing its output to a
fresh directory, and the component checks with `run-sanitizer.py` in Ubuntu/WSL
using a fresh output directory. The broad gate is
`scripts/verify-multiplayer-render-path.py` with a new `--evidence-dir`, the dated
`--no-vulkan` Release directory and preserved `--before` executable.

No physical display/LAN, listening or universal FPS claim.
