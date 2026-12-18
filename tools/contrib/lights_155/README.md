# Light corrections by RolKovacs (GitHub #155)

Contributed in tcplanes/Tu154M-fs#155 by **RolKovacs** on 17/12/2026 for MSFS 2024:

- beacons: bigger halo, spot beams so they no longer bleed into the cabin
- own white navigation light effect (`T154_NAVWhite`) for the wingtip, tail and nose signal lights
- cockpit and cabin lights as spot lights so they no longer shine outside the fuselage
- logo lights aligned on the fin
- wing inspection, landing and taxi lights no longer point into the fuselage
- engineer panel floods, overhead floods and landing light beams reworked

Files:

- `effects/*.fx`: the contributed MSFS 2024 effects, unchanged
- `lightdefs_155.cfg`: the contributed `[LIGHTS]` lines that differ from RC-40
- `apply_lights_155.js`: applies both to a `systems.cfg` and effects folder of MSFS 2024 or 2020

Integration notes (see the PR):

- The white wingtip lights keep their own dimmers (potentiometers 70 and 71): the systems module flashes them per side.
- The wing inspection lights keep the contributed positions and angles. Each switch now lights its own wing: the left
  switch (59) drives the lights on the left side.
- MSFS 2020 gets the same per-simulator scaling as the rest of the 2020 package (`tools/fx2020.js`,
  `tools/fx_ext_tune.js`). The 2020 overhead floods stay at Intensity 2.7.

18/12: applied to MSFS 2024 only. MSFS 2020 keeps the RC-40 lights, and both simulators keep the RC-40 beacons
(`beacon_top` / `beacon_belly` and `T154_Beacon.fx` are skipped by `apply_lights_155.js`; the contributed files stay here).
