# Backdoor Dash

Built in the PC version. It replaces Bit Jumper's part in
taking a job, and adds a new kind of program.

## The rule

You run as the `.BIN` itself, on legs. The bus ends at their system core, a wall
to the top of the screen with a socket in it: nothing is past it.

The game's difficulty sets the pace: Easy scrolls slower with a lazier Sys-Op,
Hard and Cyberpsychosis faster with a busier one. Normal is as first tuned.

Every job starts with a run. The netrunner always drops the backdoor and always
comes away with something. The further along the databus they get, the more they
learn and the bigger the bonus. Reaching the end lets them install a payload to
set off during the mission.

## What the distance is worth

| Reached | What you learn (each row adds to the ones above) | Quick-hack roll |
| :--- | :--- | :--- |
| Under 25% | The rooms, and the guards in each | +0 |
| 25% | Bots and turrets, so who to bring | +1 |
| 50% | The twist (boss, captive, sweep timer, air gap) and what to pack. Quick-hacks cost half RAM | +2 |
| 75% | What is in the vault rack | +3 |
| 100% | Install a payload | +5 |

Distance alone decides it. There is no die roll on the run, so what you see is
what you earned.

**Push your luck.** Each mark is banked as you pass it. Jacking out keeps it and
costs nothing. Crashing keeps it too, but raises your trace (as a wipeout does
now). The screen should show the next mark and what it is worth.

## Three kinds of program

| Kind | Used | Cost | Chance | Reach |
| :--- | :--- | :--- | :--- | :--- |
| Run software (attacks, daemons) | During the dash | Bought once | None | Gets you further |
| Quick-hacks | During the mission, as often as RAM allows | RAM and upload turns | Rolled | One target |
| Payloads (new) | Once, during the mission | A full run | Never fails | The whole room or crew |

## Payloads

One per job. You pick it at the end of the run, from those you own, with the
intel in front of you. Set it off on any turn: no RAM, no upload, no roll.

| Payload | Effect |
| :--- | :--- |
| `BLACKOUT` | Every human in the room is blind for 3 turns |
| `KILLSWITCH` | Every machine and the turret freezes for 3 turns |
| `TURNCOAT` | The turret is yours for the rest of the room, with no burnout |
| `TRAUMA_DROP` | Every merc gets back half their health, the downed included |
| `LOCKDOWN` | The doors seal: one guard a room is shut out from here on, and no sweep or reinforcements come |

A new netrunner owns `BLACKOUT`. Patch sells the rest. A payload cannot reach an
air-gapped room.

## What the die roll used to do

| Now | Becomes |
| :--- | :--- |
| Deck CPU, program tier, van and driver perks add to the roll | Each +1 counts as 5% further, up to 25%, for the data only |
| A fair or junk deck takes from the roll | Each -1 counts as 5% less |
| Driver who nods off loses the roll bonus | Loses the head start |
| Natural 20 skims a quarter of the fee | Gone |
| Natural 1 traces you and adds guards | Gone; crashing costs trace |
| `AUTORUN.SH` V1, V2, V3 skip the run and roll | Run for you to 25%, 50%, 75%. Never the end |

A head start never earns a payload: that takes actually reaching the end.

Inside a mission there is no dash: since 2026-12-28 a console is a fight with its
Sys-Op (see the README). The backdoor's marks take health off them.

## Build order

1. The new name, distance-based intel and the milestones on screen.
2. Payloads: choosing, installing and setting them off.
3. `AUTORUN.SH`, Patch's stock and a balance pass with the campaign bot.

The C64 version waits, as before.
