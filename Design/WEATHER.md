# Weather

**Status: steps 1 to 4 are built (wind, fog, heat, rain, storms, lightning, low cloud, snow and cold). Dust storms are still a plan.**

Weather should change how you fly and shoot, not only how the sky looks. Each kind takes one thing away and leaves a way round it.

## Three rules

1. **Every kind has an answer.** Another sensor, another weapon, a lower orbit, or waiting for a gap. It never just makes the player miss.
2. **You are told.** The briefing gives the forecast, Bastion or the sensor operator calls changes about 15 seconds ahead, and a small line on the screen shows the wind and how far you can see.
3. **It is the same for the dead and the living.** Mud, snow and wind act on zombies, squads and vehicles too.

## The kinds

| Weather | What you see | What it does | The way round it |
|---|---|---|---|
| **Fog** | Ground fades with distance, thickest over water | Day camera nearly blind. Very thick fog also dulls thermal | Thermal, and squads marking targets with strobes |
| **Low cloud** | Grey banks slide under the aircraft | Hides part of the ground for 5-15 seconds, on both cameras | Fire through the gaps, or drop to a lower orbit: clearer view, smaller area in the picture. The AC-130U also has a radar that shows vehicles and buildings through cloud |
| **Rain** | Streaks, dark wet ground, splashes | Thermal contrast drops as everything cools. Fires die sooner. Dirt roads turn to mud and slow vehicles | Day camera, and the burning wreck you made earlier |
| **Storm** | Heavy rain, dark sky, thunder | Rain, gusts and lightning together. The aim shakes | Short bursts, and heavy shells between gusts |
| **Lightning** | The whole ground is lit for a moment | A free look at night. Thermal whites out for half a second. Can hit a mast or start a fire | Use the flash to find targets |
| **Wind** | Smoke, dust and trees lean one way | Shells drift, slow and light ones most. Smoke blows off the target, or across it | Aim upwind, or use guided weapons |
| **Snow** | Falling flakes, white ground | Less to see by day, slower walking, tracks left behind. Zombies stand out on thermal | Thermal, and following the tracks |
| **Heat** | Shimmer, pale sky | Ground and walls are as warm as bodies, so thermal is poor by day and recovers after dark. Guns overheat sooner | Day camera, shorter bursts |
| **Cold** | Clear air, frost, breath and exhaust | Best thermal picture. Guns cool faster. Ice carries people but breaks under shells | Break the ice under them |
| **Dust storm** | A brown wall crosses the map | Both cameras almost blind while it passes, 20-40 seconds | Use the time before it arrives. Guard the last known position with the 40 mm |

## Wind and aim

The aircraft circles about 530 m from its target, so a shell is in the air for only 0.5 to 1.1 seconds. Real wind would hardly show over that distance, so the drift here is larger than life on purpose. Starting numbers for a strong 10 m/s wind, growing evenly with the wind:

| Weapon | Time in the air | Drift |
|---|---|---|
| 7.62 mm | 0.6 s | 3 m |
| 20, 25 and 30 mm | 0.5 s | 1.5 m |
| 40 mm | 0.6 s | 2.5 m |
| 105 mm | 1.1 s | 4 m |
| Small glide and small diameter bombs | longer | they steer against it |
| Griffin and Hellfire | longer | none, they follow the laser |

Four metres matters next to a school and hardly at all in an open field.

**The year matters.** This follows [ERAS.md](ERAS.md):
- 1965-72 aircraft: no help. The crew watches where the first rounds land, and you correct.
- 1983-89 aircraft: the fire control computer takes out half of the steady wind.
- AC-130U and AC-130J: it takes out all of the steady wind. Only gusts are left.

Gusts last 2-4 seconds and can be seen first in smoke and trees.

## How it changes during a mission

Each mission has a forecast: a start, an end, and up to two changes at set moments in the story. In **fixed** weather it is always the same, so scores can be compared. An option, **Weather: as planned / random / clear**, lets the player replay a mission under another sky. Random only picks what fits the place: no snow in the delta, no dust storm in London. Random and clear scores are kept apart from the planned ones.

## Where it fits

| Mission | Weather |
|---|---|
| Training | Clear, then a short optional lesson in wind |
| Delta 1965 | Monsoon rain with low cloud. Flares light the cloud from below |
| Laos | Cloud sliding through the pass |
| Grenada | Fast tropical showers, a few minutes each |
| An Loc | Heat by day, smoke from the town |
| Panama | Warm and damp, light river mist |
| London | Fog (built), with wind opening gaps late on |
| Moscow | Snow that gets heavier, hard cold and river ice (built) |
| Iraq convoy (planned) | Heat, then a dust storm across the road |
| Shah-i-Kot (planned) | Snow, cloud on the peaks and strong mountain wind |

These are game choices for each place, not a record of the real weather on those dates.

## Keeping it smooth

- Rain and snow are one sheet of streaks close to the camera, not thousands of drops over the map.
- Cloud banks and the dust wall are a few large soft shapes, with a fixed limit.
- Wet and snowy ground is a colour change on the ground we already have.
- Wind is one number for the whole map, used by shells, smoke, debris and trees.
- Effects set to low in Options halves the particles but never changes what can be seen, so nobody gains by it.

Target: no more than 1 ms a frame on the laptop's GTX 1650.

## New recordings

About 20 lines (forecast, changes, wind calls, lost sight and found again) and 7 sounds: rain on the aircraft, rain on the ground, near thunder, far thunder, strong wind, dust storm, cracking ice.

## Order to build

1. **Wind and sight. Built.** One weather state, wind on shells, smoke and debris, the screen line, the computer's help by year, and a tested fog and heat model for both cameras.
   - Flown now: Mercy has dawn fog that lifts, Stonewater and the crash site get a strong wind part way, Three Lights has hot ground that blinds thermal, Laos and Salines have a fresh wind, Panama has river mist, and London's fog opens as the wind rises.
   - Gusts show in smoke, flames, flares and dust running along the ground about a second before shells feel them. Trees do not sway yet.
   - Left for later: the wind lesson in training and the strong wind sound.
2. **Rain, storm and lightning. Built**, with mud and dying fires. First used in the delta.
   - The delta starts in rain, a thunderstorm crosses it from about one to two and a half minutes in, then it eases. Salines gets one hard shower.
   - Lightning lights the whole ground for about a second, lets the camp's guns see, and whites out thermal. About one bolt in three comes down in view, never near people or buildings, and leaves a small fire.
   - Mud takes up to 28% off the speed of everyone on dirt and grass, and of convoys on dirt roads. It builds up in about half a minute and dries slowly.
   - Options has a soft setting for lightning, with no sharp flashes.
   - Left for later: flares lighting the cloud from below, and bolts hitting masts.
3. **Low cloud** and the lower orbit. **Built.** First used in Laos.
   - Up to sixteen banks drift with the wind between the aircraft and the ground. At their thickest they hide about a third of the ground, for five seconds at a time on average and never more than fifteen.
   - C (or the right stick) takes the aircraft down under them in seven seconds, and back up. The turn is a little over half as wide and high, so things look bigger, but the sight reaches 185 m from the middle instead of 300 m. The height keeps clear of hills and tall buildings.
   - Laos starts with a few banks, closes in after about a minute and breaks up again at two and a half. Random weather can bring cloud to every mission but training and the delta.
   - Left for later: the AC-130U's radar that shows vehicles and buildings through cloud.
4. **Snow and cold**, with river ice. **Built**, together with Moscow.
   - Flakes are one sheet near the camera. Heavy snow hides about a third of the day picture and almost nothing on thermal.
   - Snow settles on ground, roofs, trees and wrecks in about a minute and thaws in a little over three. Walking through it is up to 20% slower. Roads and ice stay quicker.
   - Everyone leaves a trodden line in the snow. The oldest marks go first.
   - In hard frost guns overheat later.
   - The frozen river carries people. A 105 opens a hole about 17 m wide and a 40 one of about 7 m, and steady 25 mm fire gets through too. Whoever stands there goes under, our own people included. A hole is walked round, and carries weight again after 46 seconds.
   - Random weather brings snow to Moscow and the north woods. Never to the tropics.
   - Left for later: breath and exhaust in the cold, and vehicles on the ice.
5. **Heat and dust storm.** Built together with the Iraq convoy.

Each step is its own update. The test player gets the same wind and poor sight as a person, and each mission must still be winnable with shaky aim and lost by doing nothing.
