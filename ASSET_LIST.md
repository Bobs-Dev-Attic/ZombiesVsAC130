# What to generate

Everything has a stand-in, so the game runs with none, some or all of these. Do them in this order.

| # | What | Sheet (Content/Data) | Rows | Status |
|---|---|---|---|---|
| 1 | Training radio | training-radio.csv | 14 | done |
| 2 | Training crew voices | training-voices.csv | 25 | done |
| 3 | Sounds | training-sounds.csv | 34 | 12 left: `creak`, `burst_air`, `burst_inside`, `ignite`, `fire`, `debris_metal`, `debris_stone`, `metal_bend`, `dirt_rain`, `smoke_whoosh`, `rotor`, `truck_engine` |
| 4 | **Mission radio** | missions-radio.csv | 46 | to record, War Game Radio Traffic workflow |
| 5 | **Mission crew voices** | missions-voices.csv | 22 | to record, War Game Voices workflow |
| 6 | **Crew talk, radio** | crewtalk-radio.csv | 4 | to record, War Game Radio Traffic workflow |
| 7 | **Crew talk, voices** | crewtalk-voices.csv | 46 | to record, War Game Voices workflow |
| 8 | **Ghostrider sounds** | ghostrider-sounds.csv | 3 | to make: `gun30`, `missile_launch`, `bomb_release` |
| - | Squad and wave calls | squads-radio.csv | 21 | done, from the second radio2 pack |
| - | Extra radio calls | extra-radio.csv | 45 | done, from the radio1, radio2 and voices2 packs |
| 8b | **Ground forces radio** | allies-radio.csv | 20 | to record, War Game Radio Traffic workflow |
| 8c | **Mountain pass radio** | laos-radio.csv | 17 | to record, War Game Radio Traffic workflow |
| 8d | **Mountain pass crew voices** | laos-voices.csv | 14 | to record, War Game Voices workflow |
| 8e | **Mountain pass sounds** | laos-sounds.csv | 3 | to make: `jungle_night`, `river_flow`, `tree_fall` |
| 8f | **Opening flight briefings** | briefing-radio.csv | 18 | to record, War Game Radio Traffic workflow |
| 8g | **Opening flight sounds** | briefing-sounds.csv | 3 | to make: `space_drift`, `cloud_rush`, `plane_pass` |
| 8h | **Delta camp radio** | delta-radio.csv | 15 | to record, War Game Radio Traffic workflow |
| 8i | **Delta camp crew voices** | delta-voices.csv | 15 | to record, War Game Voices workflow. New voice: the loadmaster |
| 8j | **Delta camp sounds** | delta-sounds.csv | 4 | to make: `minigun_loop`, `minigun_tail`, `flare_pop`, `paddy_night` |
| 8k | **Grenada radio** | grenada-radio.csv | 17 | to record, War Game Radio Traffic workflow |
| 8l | **Grenada crew voices** | grenada-voices.csv | 9 | to record, War Game Voices workflow |
| 8m | **Grenada sounds** | grenada-sounds.csv | 2 | to make: `surf`, `transport_land` |
| 9 | Characters | training-models.csv, Kind = character | 5 | zombies and civilians done; **soldier** left |
| 10 | Aircraft | training-models.csv, Kind = aircraft | 1 | to make |
| 11 | Props | training-models.csv, Kind = prop | 11 | to make |

Record from these sheets, not from `Design/Missions`. Those were a proposal with different mission details and wording, and the game does not read them. 45 of the lines recorded from them fit the game and are in `Content/Voice/extra`; the rest describe things that do not happen here, such as dropping the bridge or a water tower.

Play each take before copying it in. Some of the last packs began with a few made-up words before the line, and those takes were left out.

## Audio (rows 1-9)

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
- `engine`, `gun25_loop`, `fire`, `rotor`, `truck_engine`, `jungle_night`, `river_flow` and `space_drift` are loops. The 25 mm switches from single shots to a real continuous burst once `gun25_loop` exists; make `gun25_tail` with it.

## Characters (row 10)

In the game now: three zombies (also used for runners and brutes) and four civilians. A type can have any number of models, and each new character picks one. The lists are in Project Settings > Game > Zombies vs AC130 Art.

For each new character, make:

- **One rigged FBX**, in centimetres, feet at the origin, T-pose, with Unreal bone names (`upperarm_l`, `thigh_l`, `calf_l`). Your civilian files are exactly right.
- **Its BaseColor PNG.** The colours come from this picture.
- Not needed: the GLB, the character sheet image, normal and ORM maps.

About 4,000 triangles is fine. The zombies are heavier, so `Tools/light_zombies.py` makes lighter copies with 16% and 5% of the detail for use at a distance.

| Model | Animations used now |
|---|---|
| zombie | Injured Run, Drunk Run, swipes and slam, Crawl once a leg is gone |
| runner | Running, Fast Run |
| brute | Shamble |
| civilian | Slow Run, Injured Run, and a run and a crouch made by `Tools/make_clips.py` |
| soldier | none yet. The zombie packs already hold rifle clips that could be transferred |

Death animations are not needed: physics does that.

**Not on GitHub.** The repo is public, and the zombie packs and running animations look like licensed Epic and Mixamo files, so they stay on this PC (listed in `.git/info/exclude`). Without them the game uses blocky zombies and the made-up run. Keep your own copies.

## Aircraft (row 11)

Static FBX, nose along +X, centimetres. It has a slot on the same settings page.

## Props (row 12)

There are no slots for these yet. Send me the first one and I will add them. Keep each car as separate body, doors, bonnet and wheels if your workflow can, so it can come apart.

## Not needed

- **Buildings, walls, roads, ground and debris.** They are built from bricks, studs, plywood, drywall and concrete in code, which is what lets them break. A solid building model could not.
- **Explosions, smoke, blood, craters and water.** Also made in code.
