# GHOSTWIRE // 64

A cyberpunk squad-management and netrunning RPG for the Commodore 64, prototyped
on the PC and built for both (see [On the Commodore 64](#on-the-commodore-64)).
You are the netrunner: you ride out each job in a remote vehicle and
hack the building while your hired squad fights through it.

**[Play it in your browser](https://jedi12many.github.io/ghostwire64/)** (a test
version).

| Folder | Contents |
| :--- | :--- |
| `bit_jumper/` | The hacking minigame, playable (Phase 1). See its README. |
| `core/` | `procgen` (contracts), `campaign` (crew, rig, van, saves), `hub` (contracts, shops, hiring), `story` and `talk` (the fixers' stories and phone lines), `mission` (the job itself), `field` (the ground it is fought on) and `story_maps`. Portable C99. |
| `pc_shell/` | The HUD frame and icons (`hud`), the Dead Drop screens, the mission screen and the save file. |
| `c64_shell/` | What the same game needs to run on a Commodore 64: drawing, input, disk, and the tools that fit it into memory. |
| `tests/`, `tools/` | Tests and a sample-contract printer. |

## The Dead Drop

The hub: ring a fixer for a job, shop, fit out the van, patch the deck and hire a
crew.
It uses the Raylib copy in `bit_jumper/third_party/` (see that README).

```powershell
make run
```

The hub has a frame of its own: the list in the middle with an icon on
each row, your deck, crew and driver down the right, the log underneath. Home is
your phone, under a view of the bar (`pc_shell/deaddrop.c`): rain at the window,
the neon over the counter and Booth Four.

| At the Dead Drop | Keys | Mouse |
| :--- | :--- | :--- |
| Move and pick | Arrows (or W, A, S, D), Enter | Point, then click |
| Change a setting | Enter on it | Click it |
| Back | Esc | Click **BACK** |
| Job, Shop, Crew, Phone | J, M, C, P | Click the tabs |
| You, a merc, the driver | 0 to 5 | Click them along the foot |

Every page is pictures to pick from: fixers and mercs by their faces, jobs as pins
on a map of the city, gear as what it looks like, a job as its rooms in a row. Left
and Right go through them one by one, Up and Down to what is above or below, and Up
from the top row goes on to the tabs. The card on the right is about whatever you
are on: what it is, what it does, and what would change for whom. Under it is the
log, and along the foot are the crew with their health. The top line has who your
**job** is against, or NONE, and by it what you carry: frags, EMPs, repair kits and
the crate, which is how much is in your stash (red when it is full). A frame lit in yellow is
where you are, a blue panel is something to read, and warnings are red or orange
tags.

The C64 has the same pages, with shorter words where a tile is small.

Each tab has its own things:

| Tab | What is on it |
| :--- | :--- |
| **[J] Job** | The job you hold: the backdoor, the intel, roll out, drop it. With no job, it is the phone, with a fixer who has one picked out |
| **[M] Shop** | Shadow-Market, Sparky's Garage, Patch's Stall |
| **[C] Crew** | You, the crew, the deck, the driver, and Slick-Rick's to hire |
| **[P] Phone** | The fixers, the mercs and drivers you know, the scenes you have seen, wait a day, quit |

The phone is where the game starts you and brings you back after a job.

**Fixers** offer work when you ring them, up to three jobs each a day. The jobs
are their own and they pay for them: one price, out of which you pay the crew and
the driver. Mr. Zero pays best for the same work and Mama Zera least. Each has
a face, a way of talking and a story of their own:

| Fixer | Picks up at | Their jobs | Story, after their trust |
| :--- | :--- | :--- | :--- |
| Vex | Level 1 | SEC 1 to 6 | **Rust and Static**, after 3 jobs |
| Mama Zera | Level 3 | SEC 3 to 8, Vanguard when she can | **Cold Wetware**, after 4 jobs and Vex's story |
| Mr. Zero | Level 4 | SEC 5 to 10 | **Protocol Glass**, after 5 jobs and Zera's story |

Each story is three missions, with ordinary work between them if you like. With
all three told, level 5 opens the finale, **Ghostwire Override**, on Vex's line.
Ring someone too early and they brush you off.
A job in orange is risky for the crew you have, about even odds, and one in red is
too hard: the contract and Mission Prep say so too. More hands, levels, gear,
grenades and quick-hacks bring it down. A story job is starred, on the
fixer who brokers it. The words are in
[the fixer bible](ghostwire_64_fixer_story_arcs_finale_bible.md).

**Sparky's Garage** shows what you drive, with its mods fitted: the dish on the
roof, the racks, the mesh and the Loot-Mule beside it. Move to a mod or the next
vehicle to see it before you buy. The four vehicles and their mods are tables in
`pc_shell/garage.c`.

An open seat on the crew page takes you to Slick-Rick's. You can run four mercs
from the start: they make their own way to the job, and the van is only yours
and the driver's. Tab and Shift+Tab go
round the four tabs. Options and the netrunner creation
screen come before there is a game, so they have no frame. The game saves itself
to `savegame.dat` after every change.

### Faces

Every merc and driver has a face of their own, and a merc is dressed for their
trade. The netrunner's follows the handle. They show where one person is the
subject: a merc's, the driver's and your own page (0 opens yours, with the deck
loadout and deck swap), the dossier on a job, the highlighted name in the bar,
phone and crew lists, a **Level up** page in the ledger, and on the card of
whoever is up on a job. The crew strip and the mission cam keep their icons and
dots. A merc's cyberware shows on their
face, lit. The parts are in `pc_shell/portrait.c`.

## The window and a pad

**Options** on the title screen sets the look of the window: scanlines (off,
light or heavy), a curved CRT tube, a Commodore border that flashes with alarms,
and the size, 2x to 4x (F2 also steps it). The volume of everything is there too,
in tenths from 60% to start with; F9 and F10 turn it down and up on any screen.

Everything can be done from a gamepad:

| Pad | Does |
| :--- | :--- |
| Cross or left stick | Move, change a setting, pick a target |
| A, B | Pick, back (on a job, B also pauses) |
| Up, from the top of a page | On to the four tabs; A opens one, Down goes back. On a job Left and Right go along the orders |
| LB, RB | Previous and next tab, ledger page, or on a job target or crew member |
| Y, Start | On a job: look at your target, pause |
| LT, RT | On a job: slower, faster |
| X | At the deck, and in a Sys-Op fight: `AUTORUN.SH` |

A pad has no letters, so Left and Right on **Handle** pick a ready-made one.

### Title screen

Both screens in `ghostwire_64_pc_c64_title_screens.html` are drawn natively at
320x200: the PC shell one by default, the C64 one if you pick it under Options.
On either, 1 to 4 (or F1, F3, F5, F7) pick New, Load, Training and Options; W, S
and Space also work. **Training** is the two minigames on their own (see below).
Options sets the difficulty a new game starts with, the title tune, scanlines
and which title screen to show, and holds Quit. They are kept in
`savegame.dat.cfg`. Run the program with `--mute` for no sound.

The theme, `COBALT_WALK.SID`, plays there and around the Dead Drop. It follows
`cobalt_city_walk_sid_main_title_hub_theme_specification.md`: eight bars at 104
BPM through the SID filter, with the beat dropping out in bars 3-4 and again in
bar 8. The PC filter is an approximation, not a particular chip.

In a hack the deck plays its own tune. A new runner's starts with
`HANDSHAKE_9600.SID`, a modem dialling in. MUSIC on the deck's page changes it:
that one, `NEON_DRIFT.SID` and silence are free, and the rest are chips to buy or
win.

Some of the design's longer lines are shortened or split to fit 40 columns.

To try the later parts of the game quickly, use the debug build. F5 wins the job
you hold, F6 adds nuyen, F7 adds Street Cred, experience and every fixer's trust.
It writes to the same save file.

```powershell
make debug
```

## A job

Taking a contract opens **Mission Prep**. While you hold one, [J] takes you back
to it.

1. **Plant the backdoor.** A run of Backdoor Dash, or `AUTORUN.SH` does it for
   you. You get one go, and there is no rolling out without it.
2. **Read the intel, then kit up.** The report shows what the dash got you, who
   to bring. **The Cache** has all that can go along: what you have of it, the
   price, and Enter to buy one on the spot. From 50% of the dash, a star marks
   what is extra useful on this job and the card says why. Hire and equip under
   [C], then come back with [J] and pick **Roll out**.
3. **Watch the job.** The crew fights on its own, one turn at a time, moving from
   cover to cover. Each room opens paused. Pick a target and upload a
   quick-hack to it, then run the clock. Or press O and give the orders
   yourself (see "Running the crew").
4. **Debrief.** The after-action ledger: the money, the spoils and the crew.

Every merc has a trade, which goes with the name; the bar never offers two of
the same on one day. If none of the four suits you, **Wait a day** in the bar
brings others, with new drivers and new jobs. Strangers are level 1 or 2 until
you are level 4, then one or two levels below you, so the only level 5 mercs are
ones you brought up yourself. Their kit is sold at the Shadow-Market, is used by
whoever has the trade, and is gone after the job.

| Trade | What they do | Kit |
| :--- | :--- | :--- |
| Breacher | +3 damage to turrets, +1 armor pierce, gets through [a Sys-Op's pod](#the-pod) | `AP ROUNDS`: +3 more of each |
| Techie | +3 damage to machines | `SHOCK ROUNDS`: their hits drop a machine for a turn, bosses excepted |
| Heavy | A hit on a guard spills 3 onto a second; [carries 6](#what-they-carry), not 5 | `FRAG PACK`: two frags of their own |
| Medic | Runs to one downed merc and gets them back up, at half | `TRAUMA KIT`: a second time |
| Face | Halves damage to a story captive; +20% pay on VIP extractions | `ARMOR CLOAK`: 3 armor for the captive |

### Cyberware

Mercs get cyberware of their own as they level: one piece at level 2 and a
second at level 4. Which two is random and settled for the whole game, so TANK
can turn out differently every time you play. You cannot buy it, choose it or
move it. It goes with the merc, to your phone and back. The bar shows what a
stranger already has, their page says what it does, and the ledger's **Level
up** page shows what just came in.

| Cyberware | What it does |
| :--- | :--- |
| Target Eyes | +2 to hit |
| Reflex Wire | One turn in five, a second shot |
| Kill Chip | Critical hits on 17 to 20, not only on 20 |
| Skin Plate | Soaks 1 more from every hit |
| Second Heart | The first knockout of a job leaves them up with a quarter of their HP |
| Arm Blades | 9 damage, through any armor, to whoever attacks them hand to hand |
| Nano Blood | Back to full HP between rooms, not just a quarter more |
| Relay Port | +3 MU for your deck while they are on the crew |

### What they carry

A merc carries 5, and a Heavy 6. Armor weighs its own number, weapons weigh
nothing, and what is left is for two pockets. So armor 5 leaves no room, armor 4
leaves room for one piece, and 3 or less for two. The pips by the vest on the crew
page show it: white is armor, yellow is what is in the pockets, grey is room.

The Shadow-Market sells pocket gear, which always works like new:

| Piece | Weighs | On any job | Against a Sys-Op | Price |
| :--- | :--- | :--- | :--- | :--- |
| Rebreather | 1 | Half damage from blasts | Gas does nothing | 800 |
| Smoked visor | 1 | +5% aim | The lights do nothing, and nor do Aether's strobes | 1,300 |
| Jammer patch | 1 | Machines hit them 10% less often | Drones hit them 30% less often | 1,400 |
| Shield tap | 1 | +1 armor pierce | Their shots ignore shields | 1,500 |
| Breach charge | 2 | | 14 through any pod, from 5 spaces with a clear throw. Used up, and a pod takes only one | 900 |

**Prototypes** do the work of two of the first four and weigh 1. Nobody sells
them. One Sys-Op in four has one on them when they are beaten, and now and then
there is one in a safe on a job of SEC 4 and up. You get one you do not have yet
while there is one: Blackout Hood (mask and visor), Deadzone Mask (mask and
jammer), Iron Lung (mask and tap), Null Visor (visor and jammer), Hawk Lens (visor
and tap) and Static Lance (jammer and tap).

Heavier armor pushes out what no longer fits, into the stash. The same goes for
whoever takes over a seat. With two marks of data, the market stars what suits the
Sys-Op on your job. A crew on auto uses a charge at the first chance; with the crew
in hand, shoot at the pod. None of this is on the C64 yet, and a save with pocket
gear in it does not load there.

### The fight

Every room is a kind of place with its own ground: alley, garage, dock, lobby,
hallway, stairs, office, lab, hotel suite, server room, roof or vault. Each turn
everybody who can moves first, up to two cells, then shoots.

- **Tall things** (pillars, containers, racks) block sight. You cannot shoot
  what you cannot see.
- **Low things** (crates, cars, desks) protect whoever is behind them from that
  side. They crack as they soak up shots, and in the end they are gone. A frag
  chews up everything near the defenders.
- **Caught in the open**, a target is easier to hit. So is anyone below you on
  stairs or a platform.
- **Rushers** (hounds, brutes, ghost-blades, the juggernaut and the swordsmen)
  move further, only fight hand to hand, and hit harder when they get there.
  Bosses are slow.
- **Swordsmen.** From security 3 each corp can field one: the Iron Ronin, Mirror
  Blade, Bone Saber or Vault Duelist, in 4 or 5 armor, which most guns barely
  scratch. Breachers cut through it and frags ignore it. The intel report warns
  you once you have data.
- **Your crew** pick their own spots. Breachers and heavies push up, the medic
  and the face hang back, and after the first exchange they all press forward.
  Nobody gives up cover they can shoot from. A captive keeps out of sight.
- **Badly hurt.** At 35% health or less a merc gets into cover and holds their
  fire, and is harder to hit there, as long as somebody fitter is standing and
  there is cover in reach. A won room gets everyone still under half patched up
  to half, if the medic is on their feet.

The clock speed you choose is kept from job to job.

### Backdoor Dash

The netrunner always gets the backdoor in. How far along the databus they get
decides what comes with it, and each mark is kept as it is passed. You run as
the `.BIN` itself, on legs, and the bus ends at their system core: a wall from
the floor of the screen to the roof, with a socket to walk into.

| Reached | What you learn (each row adds to the ones above) | Quick-hack roll |
| :--- | :--- | :--- |
| Under 25% | The rooms, and the guards in each | +0 |
| 25% | Bots and turrets, and who to bring | +1 |
| 50% | The twist and what would help (the stars in the cache); quick-hacks cost half RAM | +2 |
| 75% | What is in the vault rack | +3 |
| Their core | Install a payload | +5 |

* **Push or pull.** Esc jacks out and keeps what you have. A crash keeps it too,
  and adds trace.
* **Head start.** The deck's CPU and program tier, the van and a driver's perks
  are worth 5% a point, up to 25%; a fair or junk deck takes some back. It
  never carries you to the core.
* **`AUTORUN.SH`** V1, V2 and V3 run to 25, 50 and 75%, never to the end.

The game's difficulty sets the pace of the dash too:

| Difficulty | Scroll | Time between Sys-Op moves |
| :--- | :--- | :--- |
| Easy | 12% slower | 30% longer |
| Normal | As tuned | As tuned |
| Hard | 10% faster | 16% shorter |
| Cyberpsychosis | 20% faster | 30% shorter |

You pick one edge with the netrunner, for the whole game. Your own page (0) shows
which you have:

| Edge | On backdoor runs | In a fight with a Sys-Op |
| :--- | :--- | :--- |
| Carrier Stabilizer | Longer platforms, so fewer pits | No damage through a guard |
| Rig-Jockey | +40 thrust | Power comes back faster |
| Latent Latency | The run scrolls 10% slower | The Sys-Op is slower |
| Big Buffer | +4 MU of RAM, on every mission | More power, and a round starts with all of it |

### Ghosts

You are in every room as a ghost, on a wire back to the van, and some rooms have
a Sys-Op in them who is one too. Ghosts go through walls and guns can't touch
them. Each has a bar over it: its signal. On a turn a ghost drifts up to four
spaces and does **one thing**, so it is the crew or the Sys-Op, not both:

* **Help in the world.** For you, a quick-hack. From beside its target a slow hack
  lands a turn sooner. The Sys-Op cuts a hack of yours, gets a turret or a guard
  going again, sets off something that blows up beside the crew, or blinds one of
  them for a turn. They mostly go for you, and turn on the crew more often when
  they are ahead. Clear the room while they still have the system, and they let
  another guard in, twice at most.
* **Attack in the net**, against the other ghost or its pod:

| Attack | RAM | Reach | Does |
| :--- | :--- | :--- | :--- |
| Jolt | 4 | 3 spaces | 7 and the deck's CPU, half of it beside their console |
| Snare | 6 | 3 spaces | They lose their next turn, and the next jolt does double |
| Shove | 3 | Beside them | 3, and throws them four spaces |
| Duel | None | Beside them | One round of the fight below: the loser drops half of a full signal |
| Melt | 5 | 3 spaces from the pod | The pod soaks 7 less from now on, twice at most |

It all comes out of the same RAM, at half the price in a mapped room. The
Sys-Op has the first four. They never turn a duel down. You can turn down theirs
for a tenth of your signal, and then they leave it for a while.

Take their signal to nothing and the system is yours, with 10 MU of their RAM:
hack as often as you like, nobody undoes it and nobody else comes in, but the
crew still has to clear the room. A better deck in
better condition has more signal, and each mark of data from the backdoor takes
5% off theirs.

Lose yours and you are locked out for the rest of the room, which hurts: no
hacks and no payload, two more guards come in, and the Sys-Op has the place to
themself, every turn. The job pays half and the vault stays shut. The crew fights on, and can still
win it.

#### The pod

You sit in the van. The Sys-Op sits in the room, in an armored pod at the
console, and whatever gets through to them in there comes off their signal. The
pod soaks 15 and the security level of every hit, which is all of a plain round,
a frag or an EMP. The number is under it.

* A Breacher's gun gets through 13 of that, and with AP rounds 19.
* A [breach charge](#what-they-carry) does 14, whatever the pod soaks.
* Melt it once and EMPs and frags start to tell. Melt it twice and every gun does.
* Left to themselves the crew deal with the guards first and then turn on the
  pod. With the crew in hand you can shoot it whenever somebody sees it.
* Break it while you are locked out and the fight is still on, and you are back
  in with a quarter of your signal, and back on full pay.

#### What they have in the room

Each Sys-Op has a defense of their own. Setting it off is their whole turn. The
first comes from the end of the second turn on, and the next at least six turns
later; the Architect starts at once and needs only two. There is
[gear](#what-they-carry) against each of them.

| Sys-Op | What it does | Your answer |
| :--- | :--- | :--- |
| Auditor | **Gas**, over as many of the crew as it can reach. It starts small, has spread a turn later and is gone after three. Whoever is in it when a turn ends loses 2 HP and a third of the security level, whatever their armor. The guards have masks. | Walk out of it, which they do by themselves on auto, or `VENT` it |
| Hive | **Drones**, two at a time and up to three times, in place of more guards. They fly over anything but a wall, so cover is no help. | Shoot them, or an EMP each, or `CRASH` them all at once |
| Bulwark | **Shields**, round every guard for three turns. Each takes 4 HP and the security level of whatever hits it. | Shoot through them, short them out with an EMP or a battery going up, or `BREAK` them all |
| Strobe | **Lights**, on the pod, for three turns. Whoever of the crew can see it has 20% off their aim, and the guards hit them 10% more often. Crates are no help. | Get a wall in between, or `DIM` them |
| The Architect | **All four**, one after another. What is already going keeps going. | `PURGE`, for everything at once |

The answers are all one program, for 5 MU from anywhere, and it is your ghost's
turn. It is on the menu only while there is something to use it on. Beat
the Sys-Op and all of it stops anyway. The map in Mission Prep shows what they have
beside the vault once you have two marks of data, and EMPs get a star for a job
with Hive, Bulwark or the Architect.

The Sys-Op is one more target: go to them with up and down (or click them) and
the icons are the five attacks. With the crew in hand they are under GHOST, along
with moving your ghost yourself, and happen at once.

On the clock your ghost does nothing by itself, so the clock stops for its turn
whenever there is an attack it could make. Pick one, or PASS, and it runs on. Or
go to a guard and upload a hack: that is its turn. Choose an attack before the
turn comes round and it goes ahead without stopping.

The C64 has the same ghosts, but not the pod or what they have in the room yet:
there a ghost still does one thing in the world and one in the net, and only ghosts
hurt ghosts. Yours is cyan, the Sys-Op is purple, and whoever is snared turns
yellow.

### The Sys-Op fight

You against a Sys-Op, on a grid, for 40 seconds. A duel between ghosts is one
round of it, and Training plays the best of three. There is no roll.

You meet one in Iron Manifest, Glass Signal and Doctor Thorne's Lab, in the last
room of about one contract in three from SEC 4 up, and in the finale. The
contract, Mission Prep and the fixer's list say who it is and how your deck
stands up to them: good, even or bad odds.

| Sys-Op | Works for | Known for |
| :--- | :--- | :--- |
| Bulwark | Kurogane | Sliding firewalls to shoot or jump |
| Strobe | Aether-Synth | Overclocks, and crosses your left and right |
| Hive | Vanguard | ICE bots that hunt you |
| Auditor | Omni-Bank | Opens the floor under you |
| The Architect | The finale | All of it |

| Move | Keys |
| :--- | :--- |
| Guard | Hold away from them (and down, against a sweep) |
| Punch, kick, sweep | Fire, toward and Fire, down and Fire |
| Jump kick | Up, then Fire |
| The attack program | Away and Fire: Pulse is quick, Pierce breaks firewalls, Arc is hard to jump |
| `GROUND_SLAM` | Down and Fire in the air |
| `PHASE_DASH` | Toward, twice: goes through them, and hurts |
| `CLOCK_SLIP` | Away, twice: slows them down |
| Hand over to `AUTORUN.SH` | R, pad X, or a click on the hint; any move takes it back |
| Hold, or pull out | Esc |

Fire is Space, F or Enter. The shot and the last three use power, the thin bar.

* **The deck is your fighter.** Its tier and condition are your health, the CPU
  your damage, and the RAM on board your power. A daemon has to be loaded,
  and a deck runs as many as in a dash: one on T1, two on T2 and T3, all from T4.
* **The backdoor counts.** Each mark of data takes 5% off the Sys-Op's health.
* **Between rounds**, on the C64, the crew holds the door for one to three turns,
  longer after a long round, so a slow win costs them blood.
* **`AUTORUN.SH`** fights with the same deck and can lose. V2 and V3 are smarter.
* **They learn.** Hit them the same way over and over and they see it coming.

The rules are in `core/duel.c` and the picture in `pc_shell/duel_draw.c`. Both
sides run on one brain, which presses the same buttons as you.

### Training

On the title screen: Backdoor Dash or a fight with any Sys-Op, with no job and no
crew. It has three pages:

* **Minigames**: the dash, the five Sys-Ops, the security level and the
  difficulty.
* **Deck**: a loaner of any tier in any condition, or your own from the saved
  game.
* **Programs**: any attack, daemon, `AUTORUN.SH` or tune, owned or not. What is
  loaded stays loaded from deck to deck, as far as the deck has room for it.

What you have set is along the bottom of the screen. Quick-hacks and payloads
are not there, since neither minigame uses them. A fight goes straight from
round to round. Nothing earned or lost there counts, and it never writes to your
save.

### Payloads

A full dash installs one, from those the deck owns. Set it off on any turn: no
RAM, no upload, no roll, once. It cannot reach an air-gapped room. A new
netrunner owns `BLACKOUT`; Patch sells the rest.

| Payload | Effect |
| :--- | :--- |
| `BLACKOUT` | Every guard in the room is blind for 3 turns |
| `KILLSWITCH` | Every machine and the turret freezes for 3 turns |
| `TURNCOAT` | The turret is yours for the rest of the room, with no burnout |
| `TRAUMA_DROP` | Every merc gets half their health back, the downed included |
| `LOCKDOWN` | One guard a room is sealed out from here on, and no sweep or reinforcements come |

### The driver

The driver waits in the car with you, and only ever helps: none of their habits
make a job harder than having no driver at all. They take a cut of each job,
level from 1 to 5 like the crew, and Slick-Rick has three others looking for
work each day, at the levels strangers on the crew come in at. You see a perk
when you hire; flaws show at levels 2 and 4, and more perks arrive at 3 and 5.
Hire someone else and the old one goes into your phone.

| Perk | What it does |
| :--- | :--- |
| Best parking | 10% head start on the dash, +4 MU |
| Drives casual | 5% head start, 25% less trace |
| Spoofs plates | 5% head start, +2 MU, 15% less trace, eats one fumble, machines shoot worse |
| Hot extract | Pulling the crew out still pays a quarter of the fee |
| Chop-shop kin | A quarter off vans and mods |

| Flaw | What it costs |
| :--- | :--- |
| Skims a cut | Takes another 5% of the pay |
| Pads expenses | Bills you 150 after every job |
| Nods off | Their head start is gone |
| Lead foot | Their trace cover is gone |

### Scenes

The story stops now and then for a scene: a picture over most of the screen and
what is said typed out under it. Enter, a click or the joystick's button shows
the whole line and then goes on to the next; Esc skips to the end. There are
twelve:

| Scene | When |
| :--- | :--- |
| The Wire | A new game starts |
| Booth Four, No Sign, Two Zeroes | You ring Vex, Mama Zera or Mr. Zero for the first time |
| Two Glasses, The Kettle, Personnel | You ring them once they trust you, and their story opens |
| The Route, The Lead Case, Seven Names | You are home from the end of their story |
| Last Orders | You ring Vex once the finale is open |
| Morning | You are home from the finale |

Each fixer's last one ends in a choice, and Esc does not get you out of it:

| Fixer | The kind way | The other way |
| :--- | :--- | :--- |
| Vex | Let it go: his jobs pay 6% more from then on | Make him pay: 3000 nuyen now |
| Mama Zera | Lay it to rest: her jobs pay 6% more | Take the rig: 2 more MU on every job |
| Mr. Zero | Open it: its jobs pay 6% more | Keep the key: 8000 nuyen now |

What they say on the phone follows it from then on, and Last Orders and Morning
go the way you chose with each of them. The choices are in the save. **Scenes**
on the phone plays any you have seen again, the way it went.

A saved game from before there were scenes picks them up where it is: if a
fixer's story is over, they have something to tell you when you next ring.

The scripts are in `core/reels.c`, the player is `pc_shell/cutscene.c`, and the
pictures are painted by `pc_shell/cut_art.c`, in the C64's sixteen colours. They
are on Windows and in the browser, not on the C64 yet; a game saved there forgets
which ones you have seen and what you chose.

### Your phone

Anyone who has worked for you stays in it, with their level and XP. Press P, or
an open squad slot when somebody would come.

* **Mercs.** **Replace** on a merc's page shows everyone who could have their
  seat: the mercs on your phone, marked with a dish, and tonight's faces at the
  bar, marked with a glass. Pick one and they swap. The better weapon and armor
  stay in the seat, and the others go to your stash. **Just let go** leaves the
  seat open instead. Whoever leaves is on your phone, to call back any time.
* **Laid up.** A merc who goes down on a job goes home for a week. Every
  day counts, whether you spend it on a job or waiting, and **Wait for** under
  **Mercs you know** skips to the day the first of them is well.
  Their gear goes to your stash for whoever stands in; if the stash is full, it
  goes with them. Hiring costs nothing up front and the bar restocks daily, so a
  wiped crew can always be replaced.
* **Drivers.** The ones you have dropped keep the perks and flaws you saw.
* **Fixers.** At the top, with how much work each has, or the level they pick
  up at. None of them calls you yet.

The phone holds 12 mercs and 6 drivers; past that, the greenest number is lost.
When the intel wants a trade you have a number for, it says **CALL**.

| Quick-hack | Target | Cost | Upload | Effect |
| :--- | :--- | :--- | :--- | :--- |
| `IFF_FLIP` | Turret | 12 MU | 2 turns | Fires on the defenders for 3 turns, then burns out |
| `OPTIC_GLITCH` | One human | 5 MU | 1 turn | Blinded for 3 turns |
| `SERVO_LOCK` | One machine or the turret | 6 MU | 1 turn | Frozen for 3 turns |

An upload holds its RAM until it lands, then rolls 1d20 plus the deck and the
backdoor bonus. A miss gives back half. Up to three can be on the way at once, one
to each target. Bosses take a turn longer. RAM comes back at 1 MU a turn, or 2
with a tier 3 deck. A new netrunner starts with `IFF_FLIP` only, which needs a
turret; buy the other two at Patch's Stall.

| On the job | Keys | Mouse |
| :--- | :--- | :--- |
| Change target | Up, Down (or W, S), Tab | Click a defender |
| Choose and give an order | Left, Right (or A, D), Enter | Click its icon |
| Pause and run | P or Esc | Click PAUSED / RUNNING |
| Clock speed, 1/2x to 4x | +, - | Click the speed |
| Site map, crew, pull out | M, C | Click **More** |
| Back to the cam | V, Enter or Esc | Click the page |
| Dossier on the deck, crew, driver | 0 to 5 | Click them under the room |
| Dossier on your target | E | |

The orders are a row of icons under the room, with the one you are on spelled out
beneath. The card at the top right is about whatever you are pointing at: a defender,
the odds of a hack, or, with the crew in hand, who is up and what the order would
do. Under it is the log, the latest line lit. You, the
driver, the crew and their health are below the orders.

**Pull them out** takes two presses. You keep nothing from the contract, but a
crew member still standing needs no medic. The clock also holds while another
page is up.

On the cam, everyone is a dot with a name, and you watch them cross the room:
in through the door, up to cover, and out the far side when it is clear. Only
turrets, bosses, the Sys-Op's console and the vault get icons. Damage numbers, splinters,
casings and scorch marks show where the fight has been.

At the deck, Up jacks in, Esc backs out before you jack in (and jacks out
after), and A runs `AUTORUN.SH`. Some story missions have a rule of their own, in
the last room: a time limit, a Sys-Op to beat, a captive to walk out, vats that
heal the defenders until the Sys-Op who runs them is beaten, an air-gapped vault,
and a mech with the Architect behind it.

### Running the crew

O takes the crew over, or puts them back on auto, at any time. The game
remembers which. It works the same on the C64, with the joystick alone.

There is no clock now. Each of the crew can move once and then do one other
thing, in any order you like; when all of them have, the defenders have their
turn. Up and Down change who is up; your deck is one of the orders. (On the C64,
Left and Right change who is up, with your deck after the last of them.)

| Order | What it does |
| :--- | :--- |
| Shoot | Aims at the best target in sight. The card shows the chance to hit and the damage. Things that go off are targets too, see below |
| Move | Up to two spaces, to any that is lit. The card says how many will see them there, and from how many they have cover |
| Throw | A frag (14) or an EMP (18, machines only, frozen for 2 turns), up to five spaces to somewhere in sight. It hits everything within one space of where it lands |
| Keep down | 3 harder to hit until their next turn |
| Let them decide | What they would do on their own, except that they will not hit each other with a throw |
| Your deck | Quick-hacks, gadgets and the payload. Before the first order of a turn, a one-turn hack lands ahead of the crew |

A frag hurts your own people as well, less their armor. The card warns
you in red and the order asks twice if it would, and the same goes for shooting at
something beside them. On auto, throws work as they always have: a frag reaches
every defender in the room.

| With the crew in hand | Keys | Mouse |
| :--- | :--- | :--- |
| Take over, or back to auto | O | Click the order |
| Next of the crew | Up, Down, Tab | Click them, in the room or under it |
| Next target | Left, Right; Down goes to the icons, Up comes back | Click it |
| Another space, for a move or a throw | Arrows; Down past the last one goes to the icons, Up comes back | Click it |
| Go ahead | Enter | Click it again |
| Swap frag and EMP | Tab | Click the order |
| Back | Esc | Click **Back** |
| Skip ahead | Enter | Click the cam |

### Things that go off

Some of the cover in a room is worth shooting at. Aim at it and everything it
would reach lights up, along with anything it would set off in turn. The
card counts who is caught.

| Thing | Where | What it does |
| :--- | :--- | :--- |
| Car, fuel drum or battery | Cars in the motor pool, drums in the open, batteries indoors | 10 damage to everyone within one space, less armor for your crew. Defenders lose 2 armor, and cover next to it is damaged |
| Fuse box | Only where there are machines or a turret | Machines and the turret within two spaces freeze for 2 turns. People are not hurt |
| Coolant | Indoors | Blinds everyone within one space. Your crew aim 4 worse on their next turn; for defenders it is an optic glitch, for 2 turns |

One good hit does it. They are easy to hit, but a shot at somebody crouched
behind one can chip it like any cover, and when that breaks it, it goes off. So
can a frag. Afterwards the cover is gone.

The defenders know this too: they will shoot one that would catch two or more of
your crew and none of theirs. When you move, the card warns you if
the space is next to one that can blow up. A crew on auto uses them as well, but
never when one of their own would be caught.

### Hidden loot

Every merc has **Search** and **Locks**, 0 to 6: a knack that goes with the name,
plus a point at levels 2 and 4. Both show on their page, at Slick-Rick's, on the
phone and in the dossier.

About two rooms in five hide something. When a room is won the crew turn it
over, and the best searcher still standing rolls d20 + Search, needing 15: 30%
with no eye at all, 60% with a 6. Nobody who is down can look. A room that has
nothing and a search that missed read the same.

| Found | Opened by | What it holds |
| :--- | :--- | :--- |
| Locker (about two in three) | The best Locks standing, d20 + Locks, needing 11. One try | Cash, a fair gun or vest, or a grenade, kit or battery |
| Safe | You: **Crack the safe**, 6 MU (3 if the site is mapped), at your quick-hack odds. One try; a miss leaves more trace | More cash, mint gear, software, and now and then, past the first room, gear a tier above the job, or [a prototype](#what-they-carry) |

What comes out is yours when the job is won, or if you pull the crew out. If
they all go down, it goes down with them. A job hides the same things in the
same places however the fight goes.

### After the job

The ledger has three pages: the money, the spoils and the crew. A page of finds
joins them when something came out of hiding, and one of faces when anyone goes
up a level. Enter reads through them, and Left and Right turn them.

* **The money.** Contract pay, the vault, any story bonus and siphon, less the
  crew's cut and the driver's (never over 75% together) and Medivac. The fixer has something to
  say about it, in the log.
* **The spoils.** The vault rack holds one thing, fixed when the contract is
  rolled: cash (60%), salvaged gear (25%) or software (15%). Gear goes to the
  stash, or is sold if that is full. Software you already run pays the cash
  instead. If you have no RAM left to siphon it, a Loot-Mule brings half the
  cash and nothing else.
* **The crew.** Everyone on a won job, you included, earns XP and Street Cred
  equal to the security level.

| Story mission | Bonus | Comes with it |
| :--- | :--- | :--- |
| Dead Man's Tape | ¥2,400 | `BLACK_ICE.SID`, the second district |
| Iron Manifest | ¥3,600 | A mint tier 2 deck |
| Pier Zero Burn | ¥5,000 | **Street Ear:** the first room is known without a dash. The third district |
| Clinic Raid | ¥4,800 | Two trauma kits |
| Vat Grown Ghosts | ¥7,500 | `ZERO_COOL.SID` |
| Doctor Thornes Lab | ¥10,500 | **Zera Trauma Care:** Medivac at half price. The fourth district |
| Glass Signal | ¥6,800 | `GHOST_DUB.SID` |
| Silent Boardroom | ¥10,200 | `AUTORUN.SH v3.0` |
| Ledger Zero | ¥16,000 | **Zero Day Cache:** 4 more MU |
| Ghostwire Override | ¥50,000 | The campaign is complete |

Every day that passes cools the trace by 25, whether you spent it on a job or
**Wait a day**. The ledger of the finale says how many days the campaign took,
and the fewest is kept for each difficulty, on the page where you start a new
game.

Older saves still load. Acts already finished count as the nearest point in the
fixers' stories, a story job in hand is torn up, and jobs already won count
toward each fixer's trust.

### Balance

`make balance` prints win rates for a bot netrunner, and ends with a table of
how often the fight goes to each of the twelve places and how hard each one is.
`build/test_mission.exe --balance 1` to `7` print a part each, and can run side by
side.

On NORMAL, a crew of four
geared to the job's security level wins 99 or 100 times in 100, which is
easier than the design's 75 to 85. With gear a tier behind, it wins 82 to 99 times
from SEC 3 up. The bot fights Sys-Ops itself, about as well as somebody who
has got the hang of it: between `AUTORUN.SH` V2 and V3. Part 7 is the jobs with a
Sys-Op in them. The crew wins 99 in 100 of those at matched gear, and the ghost is
locked out in 6 to 19 of them, on the way to less money.

The numbers on the ghosts aim for three things. Beating the Sys-Op takes about as
long as clearing the room, 4 to 7 turns, so it is worth doing. Each way of doing it
has its point: duels are the quickest and the riskiest, a snare before each jolt is
the slowest and safest, and jolts alone are in between. And leaving the Sys-Op alone
is the worst of them: that locks the ghost out of three rooms in four, and the job
pays in 61 of 100. With gear a tier behind, or on HARD, they win a good deal more.
`test_mission` checks the first of these and the risk. Holding matched gear to the design's figure made HARD and
above nearly unwinnable, so this is a middle setting. The knobs are at the top of
`core/mission.c`. The warning on jobs too hard for a
crew (`core/risk.c`) comes from a table of the bot's results, and `test_mission`
fails if a change to the fighting leaves it behind.

### Whole campaigns

`make campaign` has a bot hire, shop, pick contracts and play until the finale is
won, 200 times on each difficulty. It takes a job when its crew's level and gear
tier add up to the security level, so it is a brisk player and not a careful one.
It works for whichever fixer's story is next, and calls people back from its
phone before hiring strangers. It buys the daemons its deck can run, and while a
better deck is to be had it leaves jobs with bad odds against the Sys-Op. It never waits for anyone who is laid up.

| Difficulty | Finished | Jobs won | Days to finish | Story missions it loses most |
| :--- | :--- | :--- | :--- | :--- |
| Easy | 100% | 99% | 26 | None |
| Normal | 100% | 97% | 29 | Iron Manifest 12% |
| Hard | 100% | 90% | 33 | Iron Manifest 52%, Doctor Thorne's Lab 28%, the finale 11%, Pier Zero Burn 6% |
| Cyberpsychosis | 100% | 74% | 57 | Iron Manifest 87%, the finale 41%, Doctor Thorne's Lab 27%, Pier Zero Burn 22% |

Leaving every duel to `AUTORUN.SH` works too. On Normal, V1 and V2 finish in 31
days and V3 in 30. On Cyberpsychosis they take 64, 61 and 57.

The bot's dash reaches the core one time in seven and gets past halfway most of
the others; a real player's numbers will differ. The campaign is easier than the
five-act one was (the bot won 74% of jobs on Hard then). Hidden loot made it
easier again, most on Cyberpsychosis (from 60 days to 50), and strangers kept
below your own level took that back (59 days). A week laid up, where it was two
jobs, made it 67 for a crew that never waits; one that always does wins more
of its jobs and takes far longer. The crew's cyberware and easier console retries
brought it down to 47, and the Sys-Op fight, which could lose you the job at first, put it
at 63. It is 59 with the ghosts as they are. Going broke costs nothing beyond what you have:
the medics take it and you can still work.

Some rooms in the story sites have fewer guards or turrets than the fixer bible
gives them, because the bot lost those missions far too often.

### Placeholders to review

The design documents do not cover these, so they are stand-ins:

| What | Current value |
| :--- | :--- |
| Patch's prices | 600 to 6,000, in `core/hub.c` |
| Driver cut | 4, 5, 6, 8, 10% by level |
| Driver perks and flaws | The two tables under The driver |
| Selling gear | Half price; handout kit is worth nothing |
| Cyberware | The table under Cyberware; the numbers are in `core/mission.c` and `core/campaign.h` |
| Pocket gear | Weights in `core/campaign.c`, prices in `core/hub.c`, what each does in `core/mission.c`. `test_mission --balance 9 SEC 2` (3 for Cyberpsychosis) prints jobs won with each |
| Recruit and driver levels | 1 or 2, then one or two below the netrunner from level 4 |
| Districts | The second after Dead Man's Tape, the third after Vex's story, the fourth after Zera's |
| What a fixer offers | Vex 85%, Mama Zera 82% and Mr. Zero 90% of what a job of that security level is worth, in `core/hub.c`, for story jobs too |
| Story sites | The ground in each room, and the trimmed guards, in `core/story_maps.c` |
| Ground and breathers | Cover is +4 to hit one of the crew and +1 to hit a defender; in the open is +3 for the crew and +1 for defenders; high ground +2; mercs recover a quarter of their HP between rooms (the simulator has none of this). The maps are in `core/field.c` |
| Enemy strength | A per-security-level percentage evens out the simulator's swings |
| Captive (Vat Grown Ghosts) | One captive with 18 HP, not three, only in the last room, and no merc gives up a seat |
| Slow-crew penalty (Dead Man's Tape) | Trace goes up after 12 turns; no reinforcements arrive |
| Swordsmen and the wounded | Their numbers in `core/procgen.c`; when the hurt hide, at the top of `core/mission.h` |
| Hidden loot | The chances, rolls, safe cost and contents, at the top of `core/mission.h` and in `hide_stash()` |
| Turned turret | Fires on its owners for 3 turns, then burns out |
| Quick-hack costs, upload times, RAM trickle | The table above; the documents give a RAM pool but no upload times |
| Deck heat | Not used in missions |
| Netrunner levels | Earned and shown, but they change nothing yet |
| Trace cooling | 25 a day |

Not yet done from the design: the Omni-Bank turret's twin gatling, Tactical
Weave's bonus against melee, New Game+ or an endless mode after the finale, and
each corporation's signature loot. Patch also sells some chips that stories and
vaults award.

## In a browser

The same game, as a web page. It needs [Emscripten](https://emscripten.org/) and
the web build of Raylib:

```powershell
bit_jumper\fetch_raylib.ps1 -Web
```

```powershell
make web
```

If `emcc` is not on the path, name it: `make web EMCC=C:/path/to/emcc.exe`. That
leaves three files in `build/web/`, to be put on any web server. A browser will
not run them straight from the disk; to try them here:

```powershell
python -m http.server 8064 --bind 127.0.0.1 --directory build/web
```

How it differs from the Windows version:

- The page sizes the picture, so there is no window option, and no Quit.
- Saves are kept by the browser (`pc_shell/web.c`), one game to a browser.
- On a touch screen there are buttons under the picture. In a Sys-Op fight OK is
  Fire, and tapping the hint at the bottom hands over to `AUTORUN.SH`.

The page itself, with the instructions for players, is `web/shell.html`.

## On the Commodore 64

The same rules and the same screens, compiled for the C64 with a RAM expansion.
It is made for a **C64 Ultimate** with its turbo on. It needs a **REU of 1 MB or
more**; without one it says so and stops.

To build it you need [cc65](https://cc65.github.io/), Python, and VICE (for
`c1541`, and to run it) on your PATH.

```powershell
make c64
```

That leaves in `build/c64/`:

| File | What it is |
| :--- | :--- |
| `ghostwire.crt` | Everything, as a cartridge: the quickest way in. It starts in a few seconds with the turbo, and in most of a minute without |
| `ghostwire.d81` | Everything, on a 1581 disk image, and the disk that games are saved on. `LOAD"*",8,1` starts it too, but from a drive that takes 13 minutes |
| `ghostwire.prg`, `ghostwire.reu` | The program and the REU's contents, for a machine that can load a REU image itself |
| `ghostwire.cfg` | The settings a C64 Ultimate needs: the REU on, and the turbo under the game's control |

On a C64 Ultimate, keep them in one folder. Choose **Mount Disk** on the `.d81`,
so that there is somewhere to save, and then run the `.crt`. Without a disk the
game plays, but says SAVE FAILED!

From firmware 1.2.0 the Ultimate applies the `.cfg` with the same name first, so
if you rename one, rename them all. Those settings stay until the Ultimate is
switched off or loads others.

**Building again makes a new disk image and wipes any save on the old one.** Copy
`ghostwire.d81` somewhere else to play from.

VICE has no Ultimate. The nearest thing to its turbo is a 20 MHz SuperCPU:

```powershell
make c64-fast
```

An ordinary C64 with a REU works too, but it is slow:

```powershell
make c64-run
```

In both, the numeric keypad is the joystick.

| Control | Joystick in port 2 | Keyboard |
| :--- | :--- | :--- |
| Move and pick | Stick, fire | Cursor keys, RETURN |
| Back out | | Left arrow or RUN/STOP |
| The four buttons on the right | Push right from the list, then fire; left goes back | Their letters, or the cursor keys |
| Previous and next tab | | F5 and F7 |
| Run the crew yourself, or put them back on auto | Pick it in the menu, on the cam | O |
| Jump and thrust, slam, slip, dash | Up, down, left, right | W, S, A, D or the cursor keys |
| Fire the blaster | Fire | SPACE, F or RETURN |
| Hand a Sys-Op fight to `AUTORUN.SH` | | R |
| Put a Sys-Op fight on hold | | Left arrow or RUN/STOP |

The letter keys are the same as on the PC. Where right already does something, it
does that first: on a job on the C64 it goes through the targets, then on to the buttons,
and on a row with a `< value >` it changes the value, so move off that row first.

How it differs from the PC:

- Each 8x8 block of the picture holds two colors, and sprites add more only
  where they matter most. The rooms and the Dead Drop have art of their own, in
  `c64_shell/tiles.txt` and `c64_shell/bar.txt`.
- In the Sys-Op fight the fighters are sprites, and each Sys-Op has a painted
  place of their own behind them. The rules, moves and odds are the same.
- There are no window, scanline or CRT options, and no volume: that is the knob on
  the monitor.
- Saves go to the disk the game came from. They are not meant to move between PC
  and C64: the two store text in different character codes.

It is tested in VICE, and the cartridge has been played on a C64 Ultimate. How it works, how
fast it runs and what is left are in [c64_port_notes.md](c64_port_notes.md).

After adding or moving much code, work out again which parts load together:

```powershell
make c64-layout
```

## Tests

```powershell
make test
```

```powershell
make campaign
```

```powershell
make contracts
```

`make check6502` compiles the core for the C64 and checks that a PC run and a
6502 run give the same results. The mission comparison stands in for the deck
and leaves out the story text (`tests/trace_deck_stub.c` and
`trace_story_stub.c`), because it no longer fits a 64K machine with them. It
also runs as 65C02 code with static locals, which is smaller; the other
comparisons are plain 6502.

The design lives in the `ghostwire_64_*` documents. The balance simulator
(`ghostwire_64_milestone_1_simulation_harness.html`) supplies the combat numbers.
