# Architecture and scope

## 0.1 vertical slice (source-only)
Single-player offline C++ prototype. The empty engine map is populated by the authoritative game mode at runtime. Engine primitive meshes replace final art, avoiding external asset downloads. This is intentionally a graybox, not the finished visual experience.

- NightShiftMode: store generation, customer lifecycle, deterministic per-encounter evidence, adaptive weighted anomaly selection, clock, reset.
- NightShiftPawn: local first-person input, checkout and CCTV actions.
- NightShiftHUD: clock, status, controls, scan progress.
- ShiftRules: pure rules and automation test.

## Loop
Arrive -> shop -> checkout -> inspect -> scan / accept or reject -> leave -> next encounter.
Six consecutive correct decisions win. Wrong decisions reset the clock. First encounter is normal. After that, anomaly selection is weighted and fixed throughout each encounter. CCTV-only evidence is accessible by toggling the camera.

## Next milestones
1. Local compile / run validation; collision, exposure, movement, camera and route polish.
2. Replace primitive store with licensed or original models, signage, materials and lighting. Add real human skeletal meshes, animation and pathfinding.
3. Data-driven customer profiles, visual/audio anomalies, evidence checklist, difficulty and accessibility.
4. Menus, localization, save data, soundscape, performance, playtesting, packaging and store release.

No external LLM, tracking service, or internet dependency. Final narrative is not included in this public prototype.
