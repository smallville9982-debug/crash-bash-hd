# Crash Bash HD — development history

Development milestones. Source snapshots through 0.3b have been synchronized; later entries describe local builds until their source snapshots are pushed.

| Version | Changes | Test status |
| --- | --- | --- |
| 0.2c | Static HD preview, 31,719 triangles | User confirmed menu and gameplay preview |
| 0.2d FIX1 | Textured preview and verified rebuild installer | User confirmed textures in game |
| 0.2e | HD character integration in Crate Crush; original movement and rotation | User confirmed rotation, jumping and no noticeable FPS loss |
| 0.2f | Adjustable height, brightness and yaw | User confirmed setup complete; preserve original proportions |
| 0.3a FIX1 | CPU skeletal deformation; procedural arm/head motion | User confirmed arm movement in game |
| 0.3b | Procedural idle/run and movement-speed integration | User tested; movement felt too slow and calm; procedural approach superseded |

| 0.3c | Capture original morph vertices during gameplay | User supplied a capture of 966 frames |
| 0.3d | Live transfer of head and torso rotations | User confirmed visible head/torso movement and brisk locomotion; limbs still static |
| 0.3e | Live alignment of eight limb segments | Experimental; user testing in progress; wrists and ankles inherit parent rotation |

## Asset policy

Do not commit commercial meshes, textures, rig data, disc images, compiled game executables or personal installation backups. Supply assets locally. The goal is original gameplay with HD rendering at 1920x1080 and 60 FPS; measured performance is not yet established.
