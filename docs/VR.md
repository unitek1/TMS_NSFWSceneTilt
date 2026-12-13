# VR terrain and camera alignment

The VR extension keeps the player's terrain correction after VRIK rebuilds the body. In fixed first person (`lockHmdToBody = 1`, `lockPosition = 2`), it also moves the view by the same carrier transform, without changing raw tracking poses, view rotation, body size or saved VRIK settings. OAA client offsets remain part of the existing stage composition.

The camera correction is removed before the next native player VR pass and recomputed from a fresh baseline after that pass. Stage invalidation prevents stale reapplication. Third-person and scene exit release owned translation at the next player pass. Pre-load release and post-load reference discard are separate; foreign per-axis writes are preserved.

This implementation currently requires Skyrim VR 1.4.15 and the verified VRIK build 80700 binary (file, PE and CodeView identity checked). A foreign hook or unsupported binary is not overwritten. The player-pass call at VR `+649FD3` is validated before installation. SE/AE do not install the VR hooks. No SexLab P+ patch changes are required by this extension.

Normal logging follows the original INI/MCM log level. Stage application reports pitch and roll. VR frame sampling, matrix dumps, forced debug mode, periodic callback totals and runtime code collection are absent. Essential unavailable-hook and bounded correction-failure warnings remain.

The camera algorithm was tested in-game in local v24. This cleaned build removes diagnostic observers and logging; it still needs an in-game regression check. A deterministic test of the production camera window is available with `python3 tests/test_vr_view_window.py` (requires g++). It covers 90,000 heading/scale frames, cleanup, original-call preservation, stage invalidation and foreign-axis ownership. It does not simulate engine scheduling or prove rendered alignment.

Build using the existing CommonLibSSE-NG multi-runtime CMake path; the extension does not add a new runtime dependency. The fingerprinted VRIK private body callback remains intentionally version-specific.
