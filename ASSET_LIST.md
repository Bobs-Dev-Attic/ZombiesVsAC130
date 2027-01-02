# What to generate

Everything has a stand-in, so the game runs with none, some or all of these. Do them in this order.

| # | What | File | Rows | Status |
|---|---|---|---|---|
| 1 | **Radio and crew voices** | [voice-lines.csv](Content/Data/voice-lines.csv) | 322 | to record. Rows 1-217 are radio, rows 218-322 are crew voices |
| 2 | **Sounds** | [sounds.csv](Content/Data/sounds.csv) | 0 | all done |
| 3 | Characters | training-models.csv, Kind = character | 5 | zombies, civilians and soldiers done |
| 4 | Aircraft | training-models.csv, Kind = aircraft | 1 | to make |
| 5 | Props | training-models.csv, Kind = prop | 3 | eight in the game. Car, pickup and army truck to remake |

## The two sheets

- `Content/Data/voice-lines.csv` and `Content/Data/sounds.csv` hold only what still needs recording. Use these in ComfyUI.
- `Content/Data/all-voice-lines.csv` and `Content/Data/all-sounds.csv` are the full lists. The game reads its subtitles from the first one, so do not remove rows from it.

After copying recordings in, run `python Tools/recordings.py`. It rewrites the two short sheets, so finished rows drop off. Do not edit those two by hand: new rows go in the full lists.

Record from these sheets, not from `Design/Missions`. Those were a proposal with different mission details and wording, and the game does not read them. 45 of the lines recorded from them fit the game and are in `Content/Voice/extra`; the rest describe things that do not happen here, such as dropping the bridge or a water tower.

Accents: the crew and headquarters are American everywhere. Soldiers and drivers who belong to a place sound like it, in English: British in London, Russian in Moscow, Egyptian at Giza, Chinese at the Great Wall, Tibetan in Tibet and Australian in Sydney. The Voice column says which.

Play each take before copying it in. Some of the last packs began with a few made-up words before the line, and those takes were left out.

## Audio (rows 1 and 2)

In each workflow, change three things:

1. CSV Column Reader: pick `voice-lines.csv` or `sounds.csv` from `Content/Data`.
2. ROWS loop, `max_iteration`: the number of rows. Speech needs two runs, because radio and crew voices use different workflows: War Game Radio Traffic for the rows whose Sound column says "radio filter", then War Game Voices for the rows that say "a quiet room".
3. The output folder text, now `audio/m1_abrams/...`: use `audio/ac130/radio/`, `audio/ac130/voices/` or `audio/ac130/sfx/`, so these do not mix with your other game.

Copy the MP3s in as they are, numbers included (`vo_trn_001_bastion_00001_.mp3`):

- radio and voices go in `Content/Voice`
- sounds go in `Content/SFX`

Subfolders are fine. There is nothing to import. If several takes are there, the game picks one at random, so delete the takes you do not like. WAV works too.

- Leave the tone, static and click nodes **on** for radio. The game plays those files untouched.
- Leave them **bypassed** for voices, as they are now. The game adds the intercom sound itself.
- The Voices template ends with "in a calm, conversational voice". Several crew lines are urgent, so shorten that to "speaking in [LANGUAGE]" for this sheet.
- `engine`, `gun25_loop`, `fire`, `rotor`, `truck_engine`, `jungle_night`, `river_flow` and `space_drift` are loops. The 25 mm switches from single shots to a real continuous burst once `gun25_loop` exists; make `gun25_tail` with it.

## Characters (row 3)

In the game now: a zombie, a runner and a brute of your own (Walker, Sprinter, Hulk), three zombies from the packs, 25 civilians and the soldiers. A type can have any number of models, and each new character picks one. The lists are in Project Settings > Game > Zombies vs AC130 Art.

For each new character, make:

- **One rigged FBX**, in centimetres, feet at the origin, T-pose, with Unreal bone names (`upperarm_l`, `thigh_l`, `calf_l`). Your civilian files are exactly right.
- **Its BaseColor PNG.** The colours come from this picture.
- Not needed: the GLB, the character sheet image, normal and ORM maps.

About 4,000 triangles is fine. The zombies are heavier, so `Tools/light_zombies.py` makes lighter copies with 16% and 5% of the detail for use at a distance.

| Model | Animations used now |
|---|---|
| zombie | Injured Run, Drunk Run, swipes and slam, Crawl once a leg is gone |
| runner | Running, Fast Run |
| brute | Shamble. Yours has a lumber, a pound and a crawl |
| Walker, Sprinter | shamble, jog, swipe and crawl, and a sprint for the runner, made by `Tools/make_clips.py` |
| civilian | Slow Run, Injured Run, and a run, walk, hobble and crouch made by `Tools/make_clips.py`. Any build works: the game varies age, height and weight itself |
| soldier | none yet. The zombie packs already hold rifle clips that could be transferred |

Death animations are not needed: physics does that.

**Not on GitHub.** The repo is public, and the zombie packs and running animations look like licensed Epic and Mixamo files, so they stay on this PC (listed in `.git/info/exclude`). Without them the game uses blocky zombies and the made-up run. Keep your own copies.

## Aircraft (row 4)

Static FBX, nose along +X, centimetres. It has a slot on the same settings page.

## Props (row 5)

`Tools/make_props.py` turns a GLB into a small text file in `Content/Data/models`, and the game builds the model from that. In the game: pine, dead tree, bush, boulder, street light, water tower, crate and sandbag wall.

Still to make:

- **Car, pickup and army truck.** The first ones were too wide (the car was 4.5 by 4.1 m) and in one piece. Ask for about 1.8 m wide, 2.5 m for the truck, with separate body, doors, bonnet and wheels, so it can come apart.
- **The AC-130.** The first one had two engines and a thin tail. Ask for four propeller engines, a high straight wing and a thick body.

## Not needed

- **Buildings, walls, roads, ground and debris.** They are built from bricks, studs, plywood, drywall and concrete in code, which is what lets them break. A solid building model could not.
- **Explosions, smoke, blood, craters and water.** Also made in code.
