Crash Bash HD 0.3a — Skeletal Engine / diagnostic prototype

Requires the working 0.2f installation (C:\Dev\CrashBashHD and C:\Dev\CrashBashGame).
1. Close the game and extract the entire archive.
2. Run UPDATE_AND_PLAY.cmd. It backs up 0.2f, builds, runs existing CTest tests,
   checks the new executable marker and hashes, installs the rig, and starts the game.
3. Play as Crash in Crate Crush / Jungle Bash.

Expected: arms are lowered and move gently, head turns periodically. Legs remain
in bind pose; run, jump, attack and game-state-dependent animations are NOT implemented.
Current height, light and yaw settings in START_HD_CHARACTER.cmd are preserved.
START_HD_BINDPOSE.cmd (in game folder) disables test animation for comparison.
RESTORE_02F.cmd restores the saved source header, executable and launcher.
The static GLB is not overwritten. The new rig file is harmless after rollback.
If the update fails, send UPDATE-03A.log. The game files are restored on a failed update.

Technical: CPU linear-blend skinning, 151 weighted joints of the 224 source DAE joint
nodes, 18,874 indexed vertices, up to 8 influences per vertex, 31,719 triangles,
5 unchanged embedded textures. Original geometry, indices, and texture binary data
are unchanged; helper joints not referenced by the skin are folded into the bind
transforms. Diagnostic shoulder and head rotations are procedural, not game clips.
The original movement/physics hooks are untouched; only the HD render header changes.

Offline verification: GLB structure and bind matrices checked; CPU deformation math
compiled and tested with actual rig data over 41 sampled frames. Full game compilation
with SDL3/cgltf and actual Windows/D3D12 render testing remain unverified here.
