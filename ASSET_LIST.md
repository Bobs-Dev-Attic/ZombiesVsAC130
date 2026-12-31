# What to generate

Everything has a stand-in, so the game runs with none, some or all of these. Do them in this order.

| # | What | Sheet (Content/Data) | Rows | Workflow |
|---|---|---|---|---|
| 1 | HQ and ground radio | training-radio.csv | 14 | War Game Radio Traffic |
| 2 | Aircraft crew voices | training-voices.csv | 25 | War Game Voices |
| 3 | Sounds | training-sounds.csv | 32 | War Game Sounds |
| 4 | Characters | training-models.csv, Kind = character | 5 | your image to FBX workflow |
| 5 | Aircraft | training-models.csv, Kind = aircraft | 1 | same |
| 6 | Props | training-models.csv, Kind = prop | 11 | same |

## Audio (rows 1-3)

In each workflow, change three things:

1. CSV Column Reader: pick the sheet.
2. ROWS loop, `max_iteration`: the number of rows above.
3. The output folder text, now `audio/m1_abrams/...`: use `audio/ac130/radio/`, `audio/ac130/voices/` or `audio/ac130/sfx/`, so these do not mix with your other game.

Copy the MP3s in as they are, numbers included (`vo_trn_001_bastion_00001_.mp3`):

- radio and voices go in `Content/Voice`
- sounds go in `Content/SFX`

Subfolders are fine. There is nothing to import. If several takes are there, the game picks one at random, so delete the takes you do not like. WAV works too.

- **Make the first three sound rows before the radio lines.** `war_radio_static`, `war_radio_key_on` and `war_radio_key_off` are the files the Radio Traffic workflow mixes in, not game sounds. Pick the best take of each in that workflow's three Load Audio nodes (they currently point at `.wav` files with the same names).
- Leave the tone, static and click nodes **on** for radio. The game plays those files untouched.
- Leave them **bypassed** for voices, as they are now. The game adds the intercom sound itself.
- The Voices template ends with "in a calm, conversational voice". Several crew lines are urgent, so shorten that to "speaking in [LANGUAGE]" for this sheet.
- `engine`, `gun25_loop` and `fire` are loops. The 25 mm switches from single shots to a real continuous burst once `gun25_loop` exists; make `gun25_tail` with it.

## Characters (row 4)

`training-models.csv` has an image prompt, real size and triangle limit for each model.

- One skinned mesh each, FBX, in centimetres, feet at the origin, A-pose or T-pose.
- Use **Mixamo or Unreal bone names**. Losing arms and legs works by bone name (`LeftArm`, `LeftUpLeg`, `LeftLeg`, or `upperarm_l`, `thigh_l`, `calf_l`).
- Gaps between arms, legs and body matter most in the source image. Fused limbs cannot be rigged or blown off cleanly.
- Flat colours in one material. Thermal view replaces the material, so nothing important should exist only in a texture.

| Model | Animations (looping, in place, no forward movement) |
|---|---|
| zombie | shamble, idle sway, attack |
| runner | sprint, idle, attack |
| brute | heavy walk, idle, attack |
| civilian | panicked run, idle cower |
| soldier | jog, rifle idle, rifle firing |

No death animations: physics does that. Import them into `Content/Imported` with "create physics asset" on, then choose them in Project Settings > Game > Zombies vs AC130 Art.

## Aircraft (row 5)

Static FBX, nose along +X, centimetres. It has a slot on the same settings page.

## Props (row 6)

There are no slots for these yet. Send me the first one and I will add them. Keep each car as separate body, doors, bonnet and wheels if your workflow can, so it can come apart.

## Not needed

- **Buildings, walls, roads, ground and debris.** They are built from bricks, studs, plywood, drywall and concrete in code, which is what lets them break. A solid building model could not.
- **Explosions, smoke, blood, craters and water.** Also made in code.
