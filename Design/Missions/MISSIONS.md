# Mission designs

Four missions to follow training: clinic, bridge, town and convoy.

**Status: proposal.** This was written without access to the game's source, so it
has not been checked against the mission director, map or enemy code, and none of
the numbers have been play-tested. Where the game already does something
differently, the game wins.

Line IDs such as `clinic_brief` are rows in [mission-radio.csv](mission-radio.csv)
(HQ and people on the ground). IDs starting `crew_` are rows in
[mission-voices.csv](mission-voices.csv) (crew intercom).

## Rules shared by all missions

- **Enemies:** walkers, and runners that move about twice as fast. Runners appear
  only from the third wave onward, except on the bridge, in the town and in the
  convoy mission, where they start in the second.
- **Wave spawns:** each wave arrives over about 20 seconds. If the live-zombie cap
  is reached, the rest wait until there is room.
- **Friendly fire is real.** Your shells damage buildings, trucks and people. Being
  careful near friendlies is what makes each gun useful:

| Gun | Best at | Suggested danger-close distance |
|---|---|---|
| 25mm GAU-12/U | Runners, zombies close to friendlies | 10 m |
| 40mm Bofors | Groups, wrecks | 20 m |
| 105mm M102 | Hordes, structures | 45 m |

- **Rating:** one star for winning, two and three for the targets listed below.
- **Line priority:** win/lose, then friendly fire and breaches, then objectives, then
  waves, then crew chatter. A lower line is dropped, not queued, if a higher one
  is playing.
- **Repeats:** warnings that can fire often need at least 15 seconds between plays.

Crew lines for any mission: `crew_wave_incoming` (a wave with no line of its own),
`crew_runners` (first runners in a wave), `crew_danger_close` (105mm aimed near
friendlies), `crew_area_clear`, `crew_big_hit` (ten or more kills with one shot),
`crew_one_minute`, `crew_win`, `crew_lose`.

---

## 1. Clinic: defend the building, rescue the survivors

42 survivors are on the second floor. A helicopter makes three trips and takes 14
each time. The threat is as much your own guns as the zombies: destroying the
base of the clinic brings all of it down.

- **Length:** about 7:45. **Live-zombie cap:** 80.
- **Win:** the last lift leaves with at least 28 survivors rescued in total.
- **Lose:** the clinic collapses, or more than 14 survivors die.
- **Stars:** two for 35 rescued, three for all 42.
- **Breach:** each zombie inside kills one survivor every 4 seconds
  (`clinic_breach`).

| Time | Event | Walkers | Runners | Lines |
|---|---|---|---|---|
| 0:00 | Start | | | `clinic_brief`, `clinic_medic_intro`, `crew_clinic_start` |
| 0:30 | Wave 1, north | 30 | 0 | `clinic_wave_north` |
| 1:45 | Wave 2, east | 35 | 0 | |
| 2:30 | Lift 1 | | | see below |
| 3:15 | Wave 3, north and west | 40 | 6 | |
| 4:15 | Wave 4, south | 30 | 12 | |
| 4:45 | Lift 2 | | | |
| 5:45 | Wave 5, east and west | 45 | 12 | |
| 6:45 | Wave 6, all sides | 50 | 20 | |
| 7:00 | Lift 3 | | | |

**Total:** 230 walkers, 50 runners.

**Each lift:** `clinic_lift_inbound` 20 seconds before, `crew_clinic_lift_seen` as it
comes into view. It lands only if no zombies are within 40 m of the parking lot. It
waits up to 60 seconds, then goes around (`clinic_lift_waveoff`) and tries again 45
seconds later. Loading takes 45 seconds (`clinic_lift_loading`, then
`clinic_lift_away` if there is another lift to come). Later lifts are pushed back if
an earlier one is late.

**Reactions:** `clinic_danger_close`, `crew_clinic_ground_floor` (60% health),
`clinic_low` (35% health). **End:** `clinic_win` and `crew_clinic_all_out`, or
`clinic_lose`.

---

## 2. Bridge: hold it, then drop it

60 refugees cross in five groups of 12. For six minutes the bridge must survive.
Then the order flips, and you destroy it before the main horde gets over.

- **Length:** 7:00. **Live-zombie cap:** 100.
- **Win:** at least 40 refugees across, and the bridge down by 7:00.
- **Lose:** the bridge falls before the order, more than 20 refugees die, 25
  zombies reach the near bank, or the bridge still stands at 7:00.
- **Stars:** two for 50 refugees across, three for all 60 with no zombie reaching
  the near bank.

| Time | Event | Walkers | Runners | Lines |
|---|---|---|---|---|
| 0:00 | Start | | | `bridge_brief`, `bridge_engineer_intro`, `crew_bridge_start` |
| 0:30 | Wave 1, far road | 25 | 0 | |
| 1:00 | Group 1 crosses, then one group each minute until 5:00 | | | `bridge_group_crossing`, `crew_bridge_small_guns`, `bridge_group_safe` |
| 1:30 | Wave 2, far road | 35 | 5 | |
| 2:30 | Wave 3, along the riverbank | 30 | 10 | `bridge_flank` |
| 3:30 | Wave 4, far road | 45 | 10 | |
| 4:30 | Wave 5, road and riverbank | 50 | 15 | |
| 6:00 | Order to drop the bridge; wave 6, the horde | 120 | 20 | `bridge_drop_order`, `crew_bridge_release` |
| 6:40 | Reminder if it still stands | | | `bridge_drop_hurry` |

**Total:** 305 walkers, 60 runners.

Each group takes 50 seconds, so the last is across at 5:50. The bridge should take
three or four 105mm hits on its supports. At 6 to 10 rounds a minute, that is
roughly 12 to 30 seconds of clean shooting, which leaves room for a miss or two.

**Reactions:** `bridge_hit`, `bridge_low` (35% health, before the order only),
`bridge_leak`. **End:** `crew_bridge_falling` and `bridge_win`, or `bridge_lose`.

---

## 3. Town: hold until dawn

Three sites, one gunship. The shelter is the only one you must keep, but losing the
others makes the rest of the night harder.

- **Length:** 9:00, with the sky lightening over the last two minutes.
  **Live-zombie cap:** 100.
- **Win:** the shelter is standing at 9:00.
- **Lose:** the shelter is destroyed.
- **Stars:** two for the shelter and one other site, three for all three.
- **Water tower lost:** fires in town no longer burn out and can spread
  (`town_tower_lost`).
- **Substation lost:** streetlights go out, so the player needs thermal or fires to
  see by (`town_power_lost`, `crew_town_dark`).

| Time | Event | Walkers | Runners | Lines |
|---|---|---|---|---|
| 0:00 | Start | | | `town_brief`, `town_sheriff_intro`, `crew_town_start` |
| 0:30 | Wave 1, north to the water tower | 40 | 0 | `town_wave_tower` |
| 2:00 | Wave 2, east to the substation | 45 | 5 | `town_wave_substation` |
| 3:30 | Wave 3, west to the shelter | 45 | 10 | `town_wave_shelter` |
| 5:00 | Wave 4, north and east to the tower and substation | 60 | 15 | `town_wave_split`, `crew_town_split` |
| 7:00 | Wave 5, all sides to the shelter | 90 | 30 | `town_final` |
| 8:30 | First light | | | `crew_town_dawn` |

**Total:** 280 walkers, 60 runners.

If a wave's target is already destroyed, it goes for the shelter instead.

**Reactions:** `town_friendly_fire`. **End:** `town_win` or `town_lose`.

---

## 4. Convoy: six trucks to the gate

The thing you are defending moves. Two stops break the rhythm: a roadblock that you
clear, and a breakdown that you have to wait out.

- **Length:** about 8:15, longer if the roadblock takes a while.
  **Live-zombie cap:** 60 until the slow frame time in the convoy mission has been
  found and fixed, then 80.
- **Win:** at least four trucks get inside the gate.
- **Lose:** three trucks are lost.
- **Stars:** two for five trucks, three for all six.

| Time | Event | Walkers | Runners | Lines |
|---|---|---|---|---|
| 0:00 | Convoy sets off | | | `convoy_brief`, `convoy_intro`, `crew_convoy_start` |
| 0:45 | Wave 1, ahead on the right | 25 | 0 | `convoy_contact` |
| 1:45 | Roadblock of wrecks | | | `convoy_roadblock`, `crew_convoy_wrecks` |
| 2:00 | Wave 2, both sides of the roadblock | 35 | 5 | |
| 2:30 | Moving again, if cleared | | | `convoy_road_clear` |
| 3:15 | Wave 3, from behind | 20 | 15 | `convoy_rear` |
| 4:15 | Truck three breaks down for 90 seconds | | | `convoy_breakdown`, `crew_convoy_stopped` |
| 4:30 | Wave 4, all sides | 50 | 15 | |
| 5:45 | Repaired, moving again | | | `convoy_repaired` |
| 6:15 | Wave 5, ahead on the left | 30 | 15 | `convoy_contact` |
| 7:15 | At the gate, 60 seconds to get inside | | | `convoy_gate`, `crew_convoy_gate` |
| 7:20 | Wave 6, at the gate | 60 | 20 | |

**Total:** 220 walkers, 70 runners.

The convoy waits at the roadblock until the wrecks are cleared. Everything after it
is timed from when the convoy moves again, so a slow player is not hit by early
waves. If truck three is already lost, the next surviving truck breaks down. The
line then needs a different truck number, so skip `convoy_breakdown` and play only
`crew_convoy_stopped`.

**Reactions:** `convoy_truck_lost`, `convoy_friendly_fire`. **End:** `convoy_win` or
`convoy_lose`.

---

## Voice sheets

Both sheets use the same columns:

| Column | Use |
|---|---|
| `id` | Unique; suggested output file name |
| `mission` | `clinic`, `bridge`, `town`, `convoy` or `all` |
| `speaker` | Who is talking |
| `trigger` | When the game plays it |
| `text` | The exact words |
| `voice` | Description of the speaker, the same on all of their rows |
| `delivery` | How this line is said |
| `prompt` | Voice, delivery and words joined into one prompt |

- **Match the columns** to `training-radio.csv` and `training-voices.csv` before
  running them through the ComfyUI workflows. The layouts were not compared.
- **Reuse the training voices** for HQ and the crew, so they sound like the same
  people. The descriptions here are stand-ins if there are none.
- **Callsigns are left out** on purpose. People on the radio just say "gunship".
- **Radio prompts ask for a clean recording**, on the assumption that static and key
  clicks are added afterwards.

## Decisions for playtesting

- Whether the 40 m landing-zone rule is fair when bodies and crawlers remain.
- Whether one minute is enough to bring the bridge down.
- Whether the wave sizes suit each gun's rate of fire and reload.
