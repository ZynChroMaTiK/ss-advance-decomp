# Slave Compound Gunrilla arrival - 2026-12-27

The rescue Gunrilla now produces standard enemy teleport particle5 (ROM animation89) and its usual sound0x64, once at the successful spawn position and floor. Failed/pending actor allocation does not emit it. Singleplayer uses the existing scoped particle API because the rescue runs after the main tick, outside the script VM held scope. Co-op uses its existing detached particle/audio capture callback, leaving effects local and outside canonical actor allocation. The normal full-particle-pool fallback is retained.

The second room door is sector89, centered at (1280,912), opposite ledge66 on the negative-Y side of room47. Both doors86 and89 now close and lock on spawn without restarting already closing movers or adding duplicate hazards. Death still unlocks/opens only closed selected doors86,4,8,20,25. Door89 is deliberately excluded and remains closed/locked after the kill. The prior mover-owned audio fix remains intact.

New original co-op packages use SSACOR16/rescue policy3. COR01..15 retain their previous representations and rules: COR14 has its original rescue, COR15 closes only door86, and neither acquires the new arrival effect or door89 closure. Descriptor lengths, packed fields, gameplay/network clocks, lobby/command layouts and saves remain unchanged. New hosts require updated peers.

Both Release executables rebuilt. Each build passes 61,466 rescue checks, 2,407 difficulty checks and 109,547 hidden-gameplay checks. New checks verify exactly one teleport particle at the Gunrilla in singleplayer, one matching particle/sound cue in each co-op observer, no repeated emission on the following tick, both doors closing/locking and only86 reopening after the fight. Existing all-difficulty, repeated route, all32 exit-door combinations, capacity retry, alternate spawn, pause, stale actor, 1/2/4/16-player and digest checks remain. The main original-campaign check passes420,876 assertions and all116 scripts.

Evidence, before/after sources/executables, scoped diff and door-location data are in build/slave-rescue-arrival-2026-12-27. The running user game was closed before replacing the main executable. All historical reports remain intact. This is controlled native validation, not physical display/listening/LAN, measured FPS or a full-engine sanitizer claim.

Protected files: changes observed and retained in achievements.dat, save.dat, scores.dat; all other protected files match.
