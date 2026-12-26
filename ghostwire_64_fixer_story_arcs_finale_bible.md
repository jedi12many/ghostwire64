# GHOSTWIRE // 64 — FIXER STORY ARCS AND FINALE BIBLE

---

## 1. VEX — THE STREET BROKER

### Character Sheet
* **Age:** 41
* **History:** Former pirate radio and magnetic-tape bootlegger out of the Rust Sprawl. Lost two fingers on his left hand to a Kurogane dock-clamp twenty years ago and switched from hauling iron to brokering street jobs from a corner booth at The Dead Drop.
* **What He Wants:** Enough clean Nuyen to buy a decommissioned freighter berth and get his sick younger sister out of the Docklands smog before her lungs give out.
* **What He Hides:** He sold a dead netrunner's routing logs to a Kurogane customs inspector three months ago to pay off a gambling debt, and that same dead netrunner's cassette just washed back ashore.
* **How He Talks:** Clipped, raspy, cynical, chain-smoker cadence. Uses tape-deck and street slang. Short sentences. Always counts the angle and the Nuyen first.
* **Feelings About the Others:** Respects Mama Zera because she stitched up his hand on credit years ago, though he thinks her heart makes her sloppy. Suspects Mr. Zero is an Omni-Bank trap or a ghost in the wires and refuses to share a booth with anyone running Zero's jobs.

### 32x32 Pixel Portrait Description (16 C64 Colors)
* **Background:** BLACK (`0`) with a narrow vertical strip of BROWN (`9`) wood-paneling on the left edge.
* **Hair & Head:** Receding, messy DARK GREY (`11`) hair over a weathered ORANGE (`8`) skin tone, shaded with BROWN (`9`) under the cheekbones and jaw.
* **Eyes & Expression:** Narrowed, tired eyes in WHITE (`1`) and BLACK (`0`) under heavy GREY (`12`) brows; perpetual half-smirk.
* **Signature Detail:** A crooked cigarette held in the corner of his mouth in LIGHT GREY (`15`) with a single glowing LIGHT RED (`10`) ember pixel and two pixels of CYAN (`3`) smoke rising upward.
* **Collar:** Rumpled BLUE (`6`) synth-leather jacket collar with a LIGHT BLUE (`14`) highlight pixel.

### Phone Lines (Max 2 Lines of 26 Characters)

#### Greeting as a Stranger
1. `VEX HERE. TALK FAST.`
   `CLOCK IS RUNNING.`
2. `YOU GOT CRED OR`
   `JUST WASTING MY AIR?`
3. `NEW VOICE ON THE LINE.`
   `MAKE IT WORTH MY CUT.`
4. `DEAD DROP BOOTH FOUR.`
   `STATE YOUR BUSINESS.`

#### Greeting Once Trusted
1. `GOOD TIMING, RUNNER.`
   `GOT FRESH TAPE FOR YOU.`
2. `VEX ON THE WIRE.`
   `YOUR CREW STILL BREATHING?`
3. `POURED TWO DRINKS.`
   `WE GOT WORK TO DO.`
4. `MY FAVORITE GHOST.`
   `READY TO EARN SOME YEN?`

#### Brush-Off (Level Too Low)
1. `TOO GREEN FOR MY LIST.`
   `COME BACK WITH SCARS.`
2. `MY JOBS EAT ROOKIES.`
   `GET SOME CRED FIRST.`
3. `WRONG NUMBER, KID.`
   `TRY THE DOCK BOARDS.`
4. `NO CRED, NO CONTRACT.`
   `CLICK.`

#### Good Job
1. `CLEAN WORK. YEN WIRED.`
   `MY FIFTEEN IS TAKEN.`
2. `NOT BAD AT ALL.`
   `KEPT THE HEAT OFF ME.`
3. `SMOOTH EXTRACTION.`
   `SAME BOOTH TOMORROW.`
4. `YOU EARNED YOUR CUT.`
   `DRINKS ARE ON ME.`

#### Job Went Badly
1. `SLOPPY. REAL SLOPPY.`
   `CORPS ARE SNIFFING AROUND.`
2. `YOU BURNED THE BLOCK.`
   `DONT CALL FOR A DAY.`
3. `LOST THE EDGE OUT THERE.`
   `FIX YOUR CREW.`
4. `BAD FOR BUSINESS.`
   `MY CUT STILL STANDS.`

### Trust & Loyalty Perk
* **Trust Progression:** Starts treating the netrunner like disposable street muscle, measuring every word. By job two, he shares cigarette smoke and tips off patrol routes. Once trusted at three jobs, he drops the tough-guy act and admits the Rust Sprawl is being squeezed from the top down.
* **Loyalty Perk:**
  * **Perk Name:** `STREET EAR`
  * **Effect:** `REVEALS ONE ENEMY ROOM`

---

### Vex Story Arc: RUST AND STATIC (3 Missions)
*(Unlocks at Netrunner Level 1 after completing 3 ordinary jobs for Vex.)*

#### Mission 1: `DEAD MANS TAPE`
* **Target Company & Security Level:** Kurogane Heavy Industries — Security Level 2
* **Briefing:**
  `A DEAD RUNNER WASHED UP AT PIER 9.`
  `HE SWALLOWED A MAGNETIC CASSETTE.`
  `KUROGANE CUSTOMS HAS THE CIPHER KEY.`
  `RAID SHED FOUR BEFORE SWEEPERS`
  `TORCH THE WHOLE DOCK BLOCK.`
* **Fixer Line:** `VEX: GRAB THAT KEY AND RUN.`
* **Rooms:**
  1. `PIER NINE GATE` (loading yard) — 2 Dock Guard (1), 1 Welder-Bot (1) — Turret: NO
  2. `CUSTOMS LOCKUP` (server room) — 2 Dock Guard (1), 1 Welder-Bot (1) — Turret: YES
* **Special Rule:** `TIMED SWEEP` (Reinforcements arrive if the crew takes more than 10 combat ticks across the raid.)
* **Reward:** `2400 YEN` and `BLACK_ICE.SID` soundtrack chip

#### Mission 2: `IRON MANIFEST`
* **Target Company & Security Level:** Kurogane Heavy Industries — Security Level 3
* **Briefing:**
  `THE TAPE LISTS OFF-BOOK CARGO.`
  `CRATES MARKED HUMAN BIO-FREIGHT.`
  `ALL SIGNED BY KUROGANE DOCK BOSSES.`
  `HACK THE RAIL OFFICE MANIFEST`
  `AND TRACE WHERE THE TRAINS GO.`
* **Fixer Line:** `VEX: THEY ARE SHIPPING PEOPLE.`
* **Rooms:**
  1. `SWITCHYARD ALLEY` (alley) — 2 Dock Guard (1), 1 Riot Enforcer (2) — Turret: NO
  2. `FREIGHT DISPATCH` (office) — 1 Riot Enforcer (2), 1 Loader-Mech (2) — Turret: YES
  3. `MAINFRAME ARCHIVE` (server room) — 2 Riot Enforcer (2), 1 Loader-Mech (2) — Turret: YES
* **Special Rule:** `UPLINK` (Hold the archive console for 2 consecutive ticks while it dumps the rail manifest.)
* **Reward:** `3600 YEN` and `T2 STREET-MK2 DECK (MINT)`

#### Mission 3: `PIER ZERO BURN`
* **Target Company & Security Level:** Kurogane Heavy Industries — Security Level 4
* **Briefing:**
  `KUROGANE KNOWS WE HAVE THE LOGS.`
  `THEY SENT FOUNDRY HIT-SQUADS`
  `TO WIPE THE DOCKLAND RELAY.`
  `BLOW THEIR FUEL TANKS FIRST`
  `AND STEAL THE ROUTING MASTER.`
* **Fixer Line:** `VEX: BURN THEIR IRON TO ASH.`
* **Rooms:**
  1. `SMELTER APPROACH` (loading yard) — 2 Riot Enforcer (2), 1 Loader-Mech (2) — Turret: YES
  2. `COOLANT HALL` (hallway) — 2 Riot Enforcer (2), 2 Loader-Mech (2) — Turret: NO
  3. `RELAY COMMAND` (server room) — 2 Riot Enforcer (2), 2 Loader-Mech (2) — Turret: YES
* **Special Rule:** None
* **Reward:** `5000 YEN` and `STREET EAR` loyalty perk

---

## 2. MAMA ZERA — THE SHADOW-DOC

### Character Sheet
* **Age:** 58
* **History:** Former lead neuro-surgeon at a Vanguard Bio-Arms orbital clinic twenty years ago. Walked out the night she realized her neural-stabilizer implants were being used to wipe memories and turn debtors into compliant wetware cores. Runs a back-alley clinic two doors down from The Dead Drop.
* **What She Wants:** To dismantle Vanguard's human-harvesting pipeline and rescue the missing netrunners wired into their basement racks.
* **What She Hides:** Her own son was one of the first netrunners taken by Vanguard during a prototype trial; she keeps his burned-out neural rig locked in a lead case under her operating table.
* **How She Talks:** Steady, warm, unhurried, like a surgeon checking a pulse. Calls crew members "child" or "runner." Never raises her voice, even when ordering an execution.
* **Feelings About the Others:** Treats Vex like a stubborn nephew who smokes too much and keeps him alive on discounted stims. Distrusts Mr. Zero deeply—she suspects Zero was born inside the very same wetware network Vanguard built.

### 32x32 Pixel Portrait Description (16 C64 Colors)
* **Background:** BLUE (`6`) clinic wall with a single CYAN (`3`) medical cross pixel in the upper right corner.
* **Headwrap & Hair:** High, neatly folded PURPLE (`4`) headwrap accented with two horizontal pixels of YELLOW (`7`).
* **Face & Skin:** Rich BROWN (`9`) skin tone with warm ORANGE (`8`) highlights across the forehead and cheekbones; calm, steady eyes in WHITE (`1`) and BLACK (`0`).
* **Signature Detail:** Thin SILVER/LIGHT GREY (`15`) cyber-optic monocle lens over her left eye glowing with one CYAN (`3`) pixel.
* **Shoulders:** Clean WHITE (`1`) surgeon coat collar over a DARK GREY (`11`) scrub shirt.

### Phone Lines (Max 2 Lines of 26 Characters)

#### Greeting as a Stranger
1. `MAMA ZERA SPEAKING.`
   `KEEP YOUR HANDS STEADY.`
2. `YOU CALL MY CLINIC`
   `ONLY WHEN IT BLEEDS.`
3. `STATE YOUR NAME, RUNNER.`
   `MY TIME SAVES LIVES.`
4. `I FIX MEAT AND WIRE.`
   `WHAT DO YOU NEED?`

#### Greeting Once Trusted
1. `BLESSINGS, CHILD.`
   `THE CLINIC DOOR IS OPEN.`
2. `GOOD TO HEAR YOUR PULSE.`
   `READY FOR A MERCY RUN?`
3. `TEA IS WARM, RUNNER.`
   `VANGUARD MADE A MISTAKE.`
4. `MY FAVORITE SURGEONS.`
   `LET US SAVE SOME SOULS.`

#### Brush-Off (Level Too Low)
1. `YOU ARE NOT READY, CHILD.`
   `COME BACK ALIVE LATER.`
2. `VANGUARD WILL EAT YOU.`
   `BUILD YOUR CREW FIRST.`
3. `TOO YOUNG FOR MY TABLE.`
   `EARN MORE CRED.`
4. `CALL ME WHEN YOUR HANDS`
   `STOP SHAKING.`

#### Good Job
1. `CLEAN INCISION, RUNNER.`
   `YOUR CREW IS PATCHED.`
2. `WELL DONE, CHILD.`
   `MY CUT COVERS THE STIMS.`
3. `NOBODY LEFT BEHIND.`
   `THAT IS HOW WE WORK.`
4. `THEIR HEARTS STILL BEAT.`
   `YEN IS IN YOUR ACCOUNT.`

#### Job Went Badly
1. `TOO MUCH BLOOD TODAY.`
   `BRING THEM TO MY TABLE.`
2. `A MESSY OPERATION.`
   `DO NOT RUSH NEXT TIME.`
3. `YOU LOST YOUR NERVE.`
   `REST YOUR CREW.`
4. `VANGUARD LAUGHS TONIGHT.`
   `WE DO BETTER NEXT RUN.`

### Trust & Loyalty Perk
* **Trust Progression:** Initially keeps a clinical distance, treating the netrunner like another bruised client. After two contracts, she lowers her fees and checks on crew vitals personally. Once trusted at four jobs, she opens her private back room and entrusts them with the truth about Vanguard's wetware racks.
* **Loyalty Perk:**
  * **Perk Name:** `ZERA TRAUMA CARE`
  * **Effect:** `HALVES ALL MEDIVAC FEES`

---

### Mama Zera Story Arc: COLD WETWARE (3 Missions)
*(Unlocks at Netrunner Level 3 after completing 4 ordinary jobs for Mama Zera.)*

#### Mission 1: `CLINIC RAID`
* **Target Company & Security Level:** Vanguard Bio-Arms — Security Level 4
* **Briefing:**
  `VEXS RAIL LOGS POINT TO FOUNDRY`
  `SUB-CLINIC SEVEN.`
  `VANGUARD IS SEDATING RUNNERS`
  `AND HARVESTING NEURAL CORES.`
  `PULL THE PATIENT INDEX NOW.`
* **Fixer Line:** `ZERA: FIND WHERE THEY TOOK THEM.`
* **Rooms:**
  1. `INTAKE GARAGE` (garage) — 2 Lab Security (1), 1 Bio-Trooper (2) — Turret: NO
  2. `STERILE HALL` (hallway) — 1 Bio-Trooper (2), 2 Cyber-Hound (2) — Turret: YES
  3. `COLD STORAGE LAB` (lab) — 2 Bio-Trooper (2), 1 Cyber-Hound (2) — Turret: YES
* **Special Rule:** None
* **Reward:** `4800 YEN` and `2x MED-STIM PACKS`

#### Mission 2: `VAT GROWN GHOSTS`
* **Target Company & Security Level:** Vanguard Bio-Arms — Security Level 6
* **Briefing:**
  `THREE CAPTIVE NETRUNNERS ARE`
  `WIRED INTO VANGUARD ICE RACKS.`
  `THEY ARE ALIVE IN NUTRIENT VATS.`
  `CUT THEIR NEURAL LEADS CLEAN`
  `AND WALK THEM OUT ALIVE.`
* **Fixer Line:** `ZERA: BRING MY CHILDREN HOME.`
* **Rooms:**
  1. `BIO-CONTAINMENT` (lab) — 2 Bio-Trooper (2), 1 Toxin Guard (3) — Turret: YES
  2. `NEURAL RACK BAY` (server room) — 1 Toxin Guard (3), 1 Vat-Brute (3) — Turret: YES
  3. `DECON EXIT` (hallway) — 2 Toxin Guard (3), 1 Vat-Brute (3) — Turret: NO
* **Special Rule:** `VIP` (Escort the rescued netrunner captive out of Room 2 through Room 3 alive; VIP occupies 1 squad slot with 18 HP and no weapon.)
* **Reward:** `7500 YEN` and `ZERO_COOL.SID` soundtrack chip

#### Mission 3: `DOCTOR THORNES LAB`
* **Target Company & Security Level:** Vanguard Bio-Arms — Security Level 7
* **Briefing:**
  `WE HAVE THE MAIN FRAME LOCATION.`
  `VANGUARD IS BUILDING A CITYWIDE`
  `NEURAL CONTROL VIRUS FOR OMNIBANK.`
  `PURGE THEIR SYNTHESIS VAT`
  `AND BURN THE RESEARCH SERVERS.`
* **Fixer Line:** `ZERA: CUT THIS ROT OUT.`
* **Rooms:**
  1. `FOUNDRY STAIRWELL` (stairs) — 2 Toxin Guard (3), 1 Vat-Brute (3) — Turret: YES
  2. `SYNTHESIS CORE` (lab) — 1 Toxin Guard (3), 1 Vat-Brute (3), 1 Apex Bio-Juggernaut (4) — Turret: YES
* **Special Rule:** `WETWARE SURGE` (New Rule: While the lab server is active in Room 2, enemy Bio-Troopers and Vat-Brutes regenerate 3 HP per tick until the netrunner hacks the server console.)
* **Reward:** `10500 YEN` and `ZERA TRAUMA CARE` loyalty perk

---

## 3. MR. ZERO — THE SCRAMBLED VOICE

### Character Sheet
* **Age:** Unknown (Voice pattern dates back to an abandoned 2069 Aether-Synth mainframe)
* **History:** Never seen in the flesh. Contacts runners exclusively through encrypted payphones and Channel 00 terminal relays. Rumored to be a surviving ghost-fragment of an early experimental AI that escaped into New Cobalt City's fiber grid during the Blackout of '74.
* **What It Wants:** To prevent Omni-Bank and Aether-Synth from activating "Protocol Glass," a citywide neural overwrite that would erase every rogue consciousness—human and digital alike—in the grid.
* **What It Hides:** Zero itself was compiled from the stolen neural engrams of the original Ghostwire architects; unlocking Omni-Bank's central vault will also free Zero from its quarantine partition.
* **How It Talks:** Precise, rhythmic, stripped of pronouns and small talk. Uses telemetry metaphors, timestamps, and cold logic. Never angry, never warm—just inevitable.
* **Feelings About the Others:** Views Vex as a noisy but useful analog router. Treats Mama Zera with quiet deference, recognizing her as one of the few humans who refused to sell human minds to the Spire.

### 32x32 Pixel Portrait Description (16 C64 Colors)
* **Background:** BLACK (`0`) void with a thin 1-pixel LIGHT BLUE (`14`) terminal frame border.
* **Silhouette:** Hooded, featureless head and shoulders rendered in DARK GREY (`11`) and BLUE (`6`) scanline bands.
* **Face Area:** Pitch BLACK (`0`) mask bisected horizontally by a jagged CYAN (`3`) and LIGHT GREEN (`13`) oscilloscope waveform where the eyes and mouth should be.
* **Glitch Accents:** Four scattered single-pixel static blocks in WHITE (`1`) and PURPLE (`4`) floating near the hood edge.

### Phone Lines (Max 2 Lines of 26 Characters)

#### Greeting as a Stranger
1. `CARRIER DETECTED.`
   `IDENTIFY OR DISCONNECT.`
2. `CHANNEL ZERO IS OPEN.`
   `STATE CAPABILITY.`
3. `ANOMALY LOGGED.`
   `DO YOU SEEK CONTRACT?`
4. `NO NAMES ON THIS LINE.`
   `ONLY BANDWIDTH.`

#### Greeting Once Trusted
1. `NODE RECOGNIZED.`
   `UPLOADING TARGET DATA.`
2. `SIGNAL CLARITY: OPTIMAL.`
   `NEXT VECTOR IS READY.`
3. `WELCOME BACK, GHOST.`
   `THE SPIRE IS LISTENING.`
4. `SYNCHRONIZED.`
   `PROCEED TO BRIEFING.`

#### Brush-Off (Level Too Low)
1. `INSUFFICIENT CLEARANCE.`
   `TERMINATING LINK.`
2. `PROBABILITY OF SURVIVAL:`
   `BELOW THRESHOLD.`
3. `UPGRADE HARDWARE FIRST.`
   `CARRIER DROPPED.`
4. `ACCESS DENIED.`
   `RETURN AT HIGHER TIER.`

#### Good Job
1. `OBJECTIVE VERIFIED.`
   `FUNDS TRANSFERRED.`
2. `CLEAN EXECUTION.`
   `TRACE SIGNATURE: ZERO.`
3. `ANOMALY CONTAINED.`
   `STANDBY FOR NEXT NODE.`
4. `EFFICIENCY EXCEEDS`
   `PROJECTED PARAMETERS.`

#### Job Went Badly
1. `SUBOPTIMAL OUTCOME.`
   `TRACE ELEVATED.`
2. `PARAMETERS COMPROMISED.`
   `RECALIBRATE CREW.`
3. `NOISE DETECTED ON BUS.`
   `PURGING LOCAL LOGS.`
4. `FAILURE LOGGED.`
   `DO NOT REPEAT.`

### Trust & Loyalty Perk
* **Trust Progression:** Treats the netrunner purely as an expendable packet-delivery tool during early runs. By job three, Zero begins sharing encrypted fragments of corporate telemetry. Once trusted at five jobs, Zero drops its cold telemetry mask for a single line, admitting it needs a human crew to survive what is coming.
* **Loyalty Perk:**
  * **Perk Name:** `ZERO DAY CACHE`
  * **Effect:** `PLUS 4 STARTING DECK RAM`

---

### Mr. Zero Story Arc: PROTOCOL GLASS (3 Missions)
*(Unlocks at Netrunner Level 4 after completing 5 ordinary jobs for Mr. Zero.)*

#### Mission 1: `GLASS SIGNAL`
* **Target Company & Security Level:** Aether-Synth Media — Security Level 5
* **Briefing:**
  `AETHER-SYNTH EMBEDS COMPLIANCE`
  `LOOPS INSIDE CITY NEURAL FEEDS.`
  `VANGUARD WROTE THE CODE.`
  `INFILTRATE THEIR MIDTOWN RELAY`
  `AND INJECT MY COUNTER-CARRIER.`
* **Fixer Line:** `ZERO: BREAK THE CARRIER WAVE.`
* **Rooms:**
  1. `BROADCAST LOBBY` (lobby) — 2 Optic Agent (2), 1 Pulse-Bot (2) — Turret: YES
  2. `MIXING SUITE` (office) — 1 Optic Agent (2), 2 Sonic Trooper (3) — Turret: NO
  3. `TRANSMITTER ROOF` (roof) — 2 Sonic Trooper (3), 1 Strobe-Walker (3) — Turret: YES
* **Special Rule:** `UPLINK` (Hold the transmitter console for 2 consecutive ticks while Zero injects the counter-signal.)
* **Reward:** `6800 YEN` and `GHOST_DUB.SID` soundtrack chip

#### Mission 2: `SILENT BOARDROOM`
* **Target Company & Security Level:** Aether-Synth Media — Security Level 7
* **Briefing:**
  `SERAPHINA VANCE MEETS TONIGHT`
  `WITH OMNIBANK EXECUTIVES.`
  `THEY ARE SIGNING OVER THE GRID.`
  `BUG THE PENTHOUSE SUITE`
  `AND EXTRACT THE MASTER KEY.`
* **Fixer Line:** `ZERO: RECORD EVERY WORD.`
* **Rooms:**
  1. `VIP ELEVATOR` (stairs) — 2 Sonic Trooper (3), 1 Strobe-Walker (3) — Turret: YES
  2. `SKYBRIDGE HALL` (hallway) — 1 Sonic Trooper (3), 1 Strobe-Walker (3), 1 Ghost-Blade Assassin (4) — Turret: YES
  3. `EXECUTIVE SUITE` (hotel suite) — 2 Sonic Trooper (3), 1 Ghost-Blade Assassin (4) — Turret: NO
* **Special Rule:** None
* **Reward:** `10200 YEN` and `AUTORUN.SH V3.0`

#### Mission 3: `LEDGER ZERO`
* **Target Company & Security Level:** Omni-Bank Global — Security Level 8
* **Briefing:**
  `OMNIBANK FUNDED ALL OF IT.`
  `KUROGANE IRON, VANGUARD VATS,`
  `AND AETHER-SYNTH MIND LOOPS.`
  `CRACK THEIR SUB-BASEMENT VAULT`
  `AND STEAL THE OVERRIDE CIPHER.`
* **Fixer Line:** `ZERO: OPEN THE COLD VAULT.`
* **Rooms:**
  1. `BULLION CHECKPOINT` (lobby) — 2 Vault Sergeant (3), 1 Bipedal Sentry (3) — Turret: YES
  2. `LASER CORRIDOR` (hallway) — 1 Vault Sergeant (3), 2 Bipedal Sentry (3) — Turret: YES
  3. `COLD STORAGE VAULT` (vault) — 2 Bipedal Sentry (3), 1 Apex Guard Captain (4) — Turret: YES
* **Special Rule:** `AIRGAP` (Room 3 cannot be pre-scouted before entry; the netrunner must breach it live or use a Physical Breach-Tap Spike.)
* **Reward:** `16000 YEN` and `ZERO DAY CACHE` loyalty perk

---

## 4. SHARED FINALE: `GHOSTWIRE OVERRIDE`
*(Unlocks at Netrunner Level 5 once all three fixer arcs—RUST AND STATIC, COLD WETWARE, and PROTOCOL GLASS—are completed.)*

* **Target Company & Security Level:** Omni-Bank Global — Security Level 10
* **Briefing:**
  `PROTOCOL GLASS IS LIVE.`
  `OMNIBANK IS WIPING EVERY MIND`
  `IN NEW COBALT CITY AT MIDNIGHT.`
  `RIDE THE SPIRE TO THE ROOF`
  `AND UPLOAD THE LIBERATION WORM.`
* **Fixer Lines:**
  * `VEX: DOORS ARE BLOWN. MOVE FAST.`
  * `ZERA: SAVE THIS CITY, CHILD.`
  * `ZERO: UPLINK OPEN. EXECUTE.`
* **Rooms:**
  1. `SPIRE ATRIUM` (lobby) — 2 Vault Sergeant (3), 2 Bipedal Sentry (3) — Turret: YES
  2. `ORBITAL ELEVATOR` (stairs) — 2 Bipedal Sentry (3), 2 Apex Guard Captain (4) — Turret: YES
  3. `TETHER ROOFTOP` (roof) — 2 Apex Guard Captain (4), 1 Oni War-Mech (4) — Turret: YES
* **Special Rule:** `BOSS` (Room 3 begins against the Director's prototype Oni War-Mech and Apex Guard Captains; once the War-Mech falls, the netrunner enters a final Security Level 10 live duel against Omni-Bank's Black-ICE Architect to upload the liberation worm.)
* **Reward:** `50000 YEN`, `NEW COBALT LIBERATED` ending, and unlocks `CYBERPSYCHOSIS` Endless Mode

---

## 5. NEW GAME FEATURES NEEDED

Only **two** small features are needed beyond existing mechanics to support everything above:

1. **Fixer Trust & Arc Unlock Tracker (`campaign.h`):**
   * Track `jobs_completed[3]` and `arc_stage[3]` per fixer (`Vex`, `Mama Zera`, `Mr. Zero`), plus loyalty perk flags (`STREET EAR`, `ZERA TRAUMA CARE`, `ZERO DAY CACHE`) and the shared finale unlock check (`level >= 5 && all_arcs_complete`).
2. **`WETWARE SURGE` Room Modifier (Mama Zera Mission 3):**
   * A simple per-tick flag in Room 2 of `DOCTOR THORNES LAB` that restores `+3 HP` (up to `max_hp`) to living enemy biological units (`is_tech == 0`) at the end of each combat tick until the netrunner completes a live quick-hack on the lab's synthesis console.