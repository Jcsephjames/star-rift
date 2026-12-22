# Rift Wars

A top-down space shooter built with [raylib](https://www.raylib.com/) (C++17). Choose **New campaign** for a persistent expedition or **Arcade** for the original Star Rift modes.

## Campaign

Choose **New campaign** or pick an empty slot under **Campaigns**, then choose a faction, a commander and a lead ship. Your first wing pilot takes the other ship. **Start campaign** creates the save and opens the [free research list](docs/campaign/research-first.png) before your first flight. Back out at any point before confirming to leave the slot empty.

- **The Relay** pairs the Cinder Kestrel (100 hull) with the Dispatch (75 hull). Mara Voss flies whichever ship you leave in the second berth.
- **The Foundry** pairs the Black Draft (120 hull) with the Soot Moth (75 hull). Rook flies the other ship.
- **[The Outcasts](docs/campaign/outcasts-selection.png)** start with the Magpie salvage tug (105 hull) and the Shrike raider (70 hull). Pick one as your lead ship. Kit Ravel flies the other.

**Every faction can salvage scrap.** Downed fighters drop the same base amounts as in Arcade. A regular fighter leaves 20 scrap, a rare fighter 44 and an elite 76. Bring your lead ship or a living escort within 85 m of the amber pickup, or 180 m if that ship has a tractor beam. Extract to keep it. Four regular drops and a rare give you 124 scrap, enough for your first refit if you have the credits and any other materials.

**Outcasts** can fill all four berths from the start. A crewed Magpie also recovers up to three wrecks per sortie for **40 extra scrap and 50 CR each**. Only wrecks brought home count towards the faction goal. Spending scrap leaves that progress intact.

At [Breakers' Yard](docs/campaign/outcasts-hangar.png), a Shrike costs 175 CR and 100 scrap, a Magpie 250 CR and 140 scrap, a [Jackdaw interceptor](docs/campaign/outcasts-shipyard.png) 325 CR and 200 scrap, and a Rook heavy hauler 400 CR and 240 scrap. [See all four models](docs/campaign/outcasts-3d.png) or [watch them rotate](docs/campaign/outcasts-3d.mp4).

**Fighting the Outcasts** means facing packs of light raiders. [In flight](docs/campaign/outcasts-flight.png), look for the Magpie's claws, ringed radar contact and **SALVAGER** label. Enemy Magpies can recover wrecks from either side to rebuild up to three Shrikes per sortie. You can still rescue a pilot after the Outcasts strip their ship.

The [Bridge](docs/campaign/missions-bridge.png) opens with **Missions** selected. Press **Enter / controller A** to see the suggested rescue, then confirm **Launch mission** to fly. If you started a project, the opening flight already counts towards it.

Use A/D, the arrows, the D-pad or the mouse to pick a station. Esc, Backspace, controller B or right-click goes back. All five save slots remember unfinished rival turns, pending defences and research offers.

- **Missions** shows [one briefing](docs/campaign/missions-opening.png) with the objective, difficulty, pay and territory at stake. Click the rift on the Bridge to jump to your home rescue.
- **Fleet** brings together the Hangar for ships, equipment and upgrades, and Barracks for hiring, assigning and recovering pilots.
- **Research** opens the [shared tree](docs/campaign/research-shared.png) and your faction’s own tree. Research and learned blueprints survive ship losses.
- **Market** lets you trade supplies and buy equipment for your lead ship. Press **M / controller X** on the Bridge, then **M / controller Y** for the [Equipment shop](docs/campaign/equipment-shop.png).
- **Commander** shows your service record and lets you change your commander. Open **Strategy** here or in Missions with **M / controller RB**.

### Raider Hunt

Click **Raider Hunt** on the [Bridge](docs/campaign/raider-bridge.png) or press **H / controller RB**. Check the [squadron briefing](docs/campaign/raider-briefing.png), then press **Enter / controller A** to launch. All three factions can take this optional contract. **Missions** still opens the territory campaign.

Survive five 15-second waves in the [wrapping Arcade arena](docs/campaign/raider-hunt.png). Watch the portals for the size and entry point of each squadron. Groups grow to **six raiders**. Clearing them quickly can bring in a third group during a wave. If the arena is crowded, reinforcements wait or arrive in smaller numbers.

**Aim at a group to direct your escorts.** They guard your ship from any direction at close range. Farther out, they line up shots on raiders ahead of you. Raiders usually pursue the commander, so turn away after a pass. Fighters gain armour from wave three and against larger crews. Group leaders, alternate flankers and rear bombers carry repairs. Ramming a fighter leaves scrap but destroys its repair.

**Captain Vex, the Scrap King**, [cuts into your radio](docs/campaign/vex-radio.png) before his guard arrives. This rogue Outcast mechanic built his Jackdaw from other pilots’ wrecks. His [two salvage drones](docs/campaign/vex-salvage.png) collect loose scrap and carry it back to repair up to 60 HP per delivery. Grab the scrap first, shoot down a loaded drone to reclaim its cargo, or keep Vex in your sights at firing range to focus your squadron on him. He can’t touch scrap already in your hold.

The hunt ends when Vex falls or your lead ship goes down. Press **Enter / controller A** to skip his final call. The debrief shows how many drones you destroyed and how much hull they restored.

Your campaign lead and available crew fly their equipped ships. Trained escorts lead moving targets more accurately and fire more often. Miners and Magpies collect loose scrap. Friendly ships bounce apart on contact. Light bumps are harmless, but a fast crash damages both ships. Shields absorb impacts. Each laser bolt can deal damage, and enemy fighters split their attack power across the bolts of a volley. A recent laser hit gives no protection against a ram. An occasional lone asteroid can hit either side. Break it for scrap.

The **Scrap** counter tracks your haul. **Draft** tracks progress towards the next temporary Arcade upgrade. Choosing a card leaves your haul intact. Upgrades from cards expire after each hunt. Combat equipment, tractors and salvage processors work here. There are no mining sites in the arena.

Victory pays **500 CR** plus your haul, including the captain's scrap. Defeat pays half the scrap. Leaving early pays nothing. Disabled ships and their gear always return. Only credits and scrap change in your save. The war, research clock, pilot records and Arcade progression stay where you left them. From the debrief, press **Enter / controller A** to replay, **F / controller X** for the Hangar or **Back** for the Bridge.

Run `bash tests/run_raider_hunt.sh` for the headless combat and reward checks.

### Trading resources

The [Marketplace](docs/campaign/marketplace.png) trades in whole lots. With no trading stations, buying a lot costs four times what you earn by selling it. Every station you control makes buying cheaper and selling more profitable. The displayed prices already include these bonuses.

- **20 Scrap** starts at 60 CR to buy and 15 CR to sell. Each station cuts the cost by 2 CR and adds 1 CR to the payout.
- **50 Aether** starts at 40 CR to buy and 10 CR to sell. Each station cuts the cost by 1 CR and adds 1 CR to the payout.
- **1 Veilstone** starts at 160 CR to buy and 40 CR to sell. Each station cuts the cost by 5 CR and adds 3 CR to the payout.

Click a price or use **Up / Down** to choose a resource and **Left / Right** to select Buy or Sell. Adjust the number of lots with **Q / E** or the controller bumpers. **X** selects the maximum you can trade. Check both balances under **After trade**, then confirm with **Enter / controller A** or click the confirmation button. Each trade saves immediately and costs no turn.

### Mothership research

The [free project list](docs/campaign/research-first.png) shows what each available technology gives you and how many rounds it will take. Use **Up / Down** or the D-pad to choose, then **Enter / controller A** to start for free. With a mouse, select a row and click **Start free**. **Decide later** leaves the lab idle and saves your choice.

The Bridge and Missions show the active project and rounds remaining. When it finishes, [choose your next project](docs/campaign/research-complete.png) as soon as control returns to you. A paid rush brings up the list immediately. Buying another technology while a project runs keeps that project active.

Choose **View full tree** with **T / controller LB** from the list. You can also select **Research** on the [Bridge](docs/campaign/missions-bridge.png), click the research panel in Missions or press **T** on either screen. Switch between **Shared** and your faction with **Q / E**, **controller LB** or the tabs. Follow each row from left to right. Click a missing requirement to jump to its branch.

- **Free research** advances at the end of each round, even if you lose a mission. You can run one project at a time. Shared technologies take 3, 5 and 8 rounds at the base rate. Faction technologies take 10, 15 and 20. **Enter / controller A** starts free research in both views. **R / controller RB** also works.
- **Buy immediately** in the research tree with **F / controller Y**. **Tab / controller X** switches between Aether and Veilstone. Shared tiers cost 500, 1,750 and 3,500 Aether or 3, 9 and 17 Veilstone. Faction technologies cost twice as much to buy. Rushing the active project charges only for the work left. Starting or paying for research saves immediately without spending your turn.
- **Find a rift relic** on round 3 and every fourth round after that (7, 11, 15 and so on). Each region has one gold diamond during these rounds. Research shows when the next signals will appear. Fly through the [gold star](docs/campaign/rift-relic.png) and extract to finish your active project. If no project is running, the relic unlocks a random available technology. After you complete all 12 shared and six faction technologies, each relic pays 500 Aether.

#### Shared research

- **Navigation** expands your survey range from three regions to five, seven and finally all ten. Survey beacons also add one defence point.
- **Industry** increases extracted Aether by 25% and adds one research point per round through the Refinery. Stone sifters add one Veilstone when you bring some back. Salvage teams pay 150 CR per new capture and teach the salvage processor design.
- **Crew** halves pilot retrieval fees, opens any locked fourth berth and boosts pilot grade by one up to Grade 4, then halves recruitment fees.
- **Engineering** starts with Basic engineering, which teaches reinforced plating and opens each faction’s specialist branch. Mining adds 50 Aether per successful mine operation. Cargo compression unlocks a blueprint for carrying more home.

#### Faction research

**Blueprints** let your fleet manufacture new copies of a design once it appears in the Hangar catalogue. Learning the design gives you no free units. The salvage processor is the first researchable module available to build. Other designs stay in your research record until their equipment is added. Fleet bonuses, economic improvements and abilities take effect when research finishes. Earlier saves keep their completed research and any project in progress.

- **[Relay](docs/campaign/research-relay.png)** earns 100 extra CR per rescue, gains one defence point and unlocks free pilot retrieval plus half-price recruitment. Linked targeting adds five percentage points to dispatch success, capped at 95%. Combine it with the Refinery to learn the **arc cannon** blueprint. Shield network and the arc cannon lead to the phase cloak.
- **[Foundry](docs/campaign/research-foundry.png)** earns 100 extra Aether per successful mine operation, gains two defence points and cuts new ships’ credit prices by 25%. Armoured convoys bring back one extra Veilstone per successful mine operation. Combine them with Stone sifters to learn the **directional shield** blueprint. Fortifications and the directional shield lead to the siege cannon.
- **[Outcasts](docs/campaign/research-outcasts.png)** earn an extra 50 CR per wreck and one Veilstone per hostile capture. Reconstruction adds 250 CR per hostile capture and rebuilds one lost escort hull when you extract with three wrecks. Scrap sorting adds 20 scrap per recovered wreck on extraction. Combine it with Triage to learn the **Salvage drones** blueprint for allied repairs. This project and Raiding crews lead to the salvage shield. Every faction can buy the ship’s own repair drones directly from the shop.

### Your first turn

1. **Pick a free project or decide later.** Survey beacons opens two more regions. Refinery speeds up future research. Either choice takes you to the Bridge without spending your turn.
2. **Fly the suggested rescue.** Open Missions and select **Launch mission**. Press Enter or controller A to skip [squadron travel](docs/campaign/player-movement.mp4). Backspace or controller B cancels before arrival without spending a turn. Fly through the purple rift, circle the distress beacon and return through the rift to bring the crew home.
3. **See what changed.** Choose **View map** at the debrief. Captured areas take your faction’s colour. [Hold six of the ten areas](docs/campaign/missions-progress.png) to control a region.
4. **Watch the [other fleets move](docs/campaign/fleet-movement.mp4).** Routine moves advance automatically. Enter or controller A skips movement. Battles and changes in regional control pause for review. A [raid](docs/campaign/defence-options.png) always waits for your decision.

### Choosing your next mission

After a capture, Missions suggests a low-difficulty unclaimed area in the same region when one is available. Use **A/D** to change region and **W/S** to change mission, or click a diamond. **Tab / controller LB** opens [all ten missions](docs/campaign/missions-list.png). Selecting a row opens its briefing. **I / controller Y** shows facility bonuses, turn order and the flight roster.

Hollow diamonds are unclaimed. A coloured diamond belongs to a faction. Revisit your own sites for supplies or challenge their owners elsewhere. **F / controller X** finds the next contested mission. If you fail or abort there, the challenger takes the area.

All three motherships stay at their starting positions. You can capture sites in a rival’s home region without damaging its mothership. Open **Strategy** for [faction relations, fixed bases and assault progress](docs/campaign/faction-relations.png). Navigation research opens more regions. Regions where you hold a site remain accessible.

You move first. The Outcasts move next, then the remaining fleet. If you play as the Outcasts, the Foundry moves second and the Relay moves last. Defenders win ties between rivals. Browsing the map or visiting the Bridge costs no turns.

### Defending a site

**Defend personally** to fly the contract and keep the site and pay on successful extraction. **Send squadron** to deploy your ready escorts at the displayed odds. Failure costs the site and one crewed escort, and the pilot needs recovery. **Cede area** gives the site to the attacker while keeping your fleet safe. Only a personal flight pays the contract reward.

### What a captured site gives you

- **Trading stations** pay 25 CR and **Aether mines** supply 35 Aether each per completed round. Up to four of each pay out after both rivals have moved. All ten trading stations count towards [market prices](#trading-resources). Losing a station removes its price bonus immediately.
- **Shipyards** take 10% off new ships’ credit prices each, up to three yards. Controlling at least one **research station** adds one research point each round, stacking with the Refinery.
- A **military outpost** strengthens local defence. A **rescue station** adds five percentage points to squadron defence odds in that region, up to the 95% limit.
- A **comms array** shows a likely raid in Missions. Your next action can change the prediction.

Rival patrols cover the whole region. At 1, 4, 7 and 10 areas the main rival fields one, two, three and four extra fighters respectively. Three consecutive rounds in control add another. Taking areas cuts those patrols down, and breaking a majority resets the timer. More friendly areas also reduce the force you face when defending.

**The Relay and Foundry are at war.** On equal fronts they prioritise each other, including when you command the Outcasts. The Foundry usually builds up its strongest foothold and scouts every fifth round. The Relay scouts every third round. Both can raid every fourth round. Once the Outcasts control a region, the Relay prioritises them on rounds 8, 20, 32 and so on, and the Foundry on rounds 12, 24, 36 and so on.

**The Outcasts are hostile to both fleets.** They seek contested fronts, trading stations, mines and shipyards. They can raid every third round and move on to a new region as soon as they have a majority.

**Both rivals can attack you in the same round.** You choose how to respond to each attack separately, so you can fly two defences back to back. Income and research advance once both rivals have acted.

### Winning the campaign

**Motherships are Threat 10.** To unlock the assault, hold **six regions**, or hold **four regions** and meet your faction goal. Open **Strategy** from Missions or Commander to see both routes and the leading rival.

- **Relay** needs five rescue stations. Each region has one. You can take the fifth station without capturing its whole region.
- **Foundry** needs ten Aether mines. Each region has two or three.
- **Outcasts** need 75 recovered wrecks across the campaign. A full haul is three wrecks, so this takes at least 25 successful sorties. Launch with a Magpie in the squadron to recover wrecks.

Choose **Assault mothership** to fly [Last Stand](docs/campaign/last-stand.png) against the leading rival, even beyond survey range. **Guard strength** ranges from 2 to 4. Capturing sites in the target's region can lower the guards' armour. The mothership stays at Threat 10.

Destroy three shield pylons (440 HP each), break the exposed core (1,170 HP) and extract. When a red circle appears ahead, bank away before it detonates **1.7 seconds** later. Each pulse deals 55 damage. Once the core opens, it marks both your current position and your projected path, so keep moving as you turn. Overlapping zones hit only once. Guard waves arrive every 5.5 seconds during the shield phase and every 4.4 seconds after it. If the assault fails, you can try again when you meet the requirements. You can also win by controlling **all ten regions** without launching an assault.

After victory, rival expansion stops and contracts stay playable. Existing saves keep their ships, berth capacity, research, resources, territory and last saved mothership positions. Campaign-14 saves convert **one old scrap to 20 new scrap** once when upgraded. Earlier saves start with zero scrap. The neutral opening applies to new campaigns.

### Buying ships and recruiting pilots

Choose **Fleet** on the [Bridge](docs/campaign/missions-bridge.png). You can buy ships and recruit pilots in either order. A new campaign starts with two ships, one wing pilot and no credits. Complete a mission to earn your first payment.

The Relay and Foundry begin with three berths. Flight drills open the fourth. The Outcasts start with four. In the Hangar, select another ship and press **L / controller RB** or choose **Take command** to fly it. Its pilot takes your old ship and fitted systems stay on each hull. Pilots keep their training when they change ships.

1. **Buy a ship.** Prices below are before discounts. Select an [empty berth](docs/campaign/hangar.png) in the Hangar. Click **+ Browse ships** or press Enter / A. Use the arrows to [preview a ship](docs/campaign/shipyard.png) and confirm **Buy ship**. Dispatch and Soot Moth cost 200 CR and 160 scrap each. Cinder Kestrel and Black Draft cost 250 CR and 220 scrap. Boiler Lance and Cinder Hauler cost 400 CR and 320 scrap. The Relay and Foundry each offer three models. The Outcasts offer four.
2. **Recruit a pilot.** Before research, the [Barracks](docs/campaign/barracks.png) offers a Grade 2 recruit for 150 CR or a Grade 3 recruit for 300 CR. Confirm **Recruit pilot**. This is a one-time fee. You can keep the pilot in reserve or select **Choose ship**.
3. **Assign a pilot.** In Barracks, select a hired pilot and **Choose ship**. [Pick an escort](docs/campaign/assign.png) and confirm **Assign pilot**. If both pilots already have ships, they exchange seats. A new hire sends the previous pilot to reserve. Select a pilot's current ship to unassign them.

Check your [pilot roster](docs/campaign/assigned.png) in Barracks or your flight roster under **Missions → Details**. Up to three escorts can [fly alongside you](docs/campaign/flight.png). The top-left rows pair each pilot's portrait with their ship and a live hull bar. Uncrewed ships stay in the Hangar until you assign a pilot. If a pilot ejects, their row shows **Recover** until you pick them up, then **Aboard**.

Each pilot gains one grade every two successful returns, up to Grade 4. Each grade above the first adds 10 hull and 2 damage per laser shot to that pilot's ship.

### Upgrading a ship

[Drag a ship to inspect it](docs/campaign/rotate-ships.mp4) in the Hangar or Shipyard. Drag sideways to turn it and vertically to tilt it. Release to hold the angle, or press **R** to reset. The upgrade markers hide during a drag and return in their new positions when you let go.

Select an occupied berth in the **Hangar**. Click a [system marker](docs/campaign/ship-systems.png), its label or the ship's body for the hull. Check the [next level and price](docs/campaign/relay-refit.png) before selecting **Fit upgrade**. With a keyboard or controller, press **U / X**, browse with the arrows or D-pad and confirm with **Enter / A**. Backspace, B or right-click returns to the berth.

Every campaign ship can upgrade the same six systems. Each of the first three levels gives the following benefits.

- **Engine** increases cruise and boost speed by 8% of the ship's base speed.
- **Hull** adds 20 HP.
- **Bomb bay** adds one bomb per sortie to that ship's own supply.
- **Radar** shortens your lead ship's sweep by 0.75 seconds. On other ships it extends target detection by 75 m.
- **Lasers** add 3 damage per shot. This is the upgrade previously called Optics.
- **[Reactor](docs/campaign/ship-reactor.png)** adds 1 power for fitted modules. All factions can upgrade a reactor three times.

**All factions use the same recipes.** Levels 1, 2 and 3 cost **200, 350 and 500 CR** respectively, plus the materials below. An [Outcast hull refit](docs/campaign/outcast-refit.png) costs 200 CR, 100 scrap and 1 Veilstone at level 1.

- **Hull and bomb bay** use 100, 200 or 300 scrap and 1, 2 or 3 Veilstone.
- **Lasers and radar** use 100, 200 or 300 scrap and 250, 500 or 750 Aether.
- **Engines** use 20, 40 or 60 scrap and 250, 500 or 750 Aether.
- **Reactors** use 100, 150 or 200 scrap, 250, 500 or 750 Aether and 1, 2 or 3 Veilstone.

**Level 4** costs **650 CR** plus materials. The Relay can fit [level 4 lasers](docs/campaign/relay-refit.png) and radar for 400 scrap and 1,000 Aether each. The Foundry can fit a [level 4 hull](docs/campaign/foundry-refit.png) and bomb bay for 400 scrap and 4 Veilstone each. Its level 4 engine uses **80 scrap and 1,000 Aether** and adds 3% of base speed and 20% more boost capacity. The Outcasts have lower ship prices in scrap and can field a full squadron earlier.

Purchases save immediately, including on uncrewed ships. Two identical ships can have different upgrades. The equipment stays with the ship when pilots transfer and is lost if that escort is destroyed. Older saves keep the lead ship's Engineering upgrades.

### Equipment shop

Every ship has **four universal slots**. Buy any combination of the four shop items for credits alone. All factions can fit a full set on their starting ships without research or reactor upgrades. Duplicates stack.

Open **Market → Equipment shop** on the Bridge to equip your lead ship. To work on another ship, open **Fleet → Hangar**, select its berth and press **M / D-pad Up** or click **Gear shop**. The [shop screen](docs/campaign/equipment-shop.png) shows the fitted models and a preview of the selected change.

- **[Repair drones](docs/campaign/repair-drones.png) · 250 CR** deploys four tiny drones around the ship. Every six seconds they restore 4 hull HP per fitted kit, up to full health. Extra kits increase the repair amount while the formation stays at four drones.
- **Extra laser · 300 CR** adds 20% of the stock volley damage per unit, including upgrades and pilot training. The extra bolt carries the combined bonus, rounded once.
- **Basic shield · 350 CR** adds 25 shield HP per unit. After five seconds without a hit, the shield recovers 5 HP per second.
- **Tractor beam · 250 CR** collects scrap, repairs and bomb pickups within 180 m. Each additional beam extends that range by 60 m. Recovering wrecks still requires a Magpie.

Pick an item with **Up / Down** and a slot with **Left / Right** or **1–4**. You can also click an item and a numbered slot. **Enter / controller A** confirms the displayed action. **Buy & fit** installs the item immediately. If a spare is in storage, **Fit spare** uses it for free. Swapping returns the previous item to storage. The next free slot is selected automatically.

Use **X / controller Y** to store the selected slot’s item, or **F / controller X** to buy a spare. Your fleet shares storage. All purchases and changes save immediately and take no campaign turn. Gear stays with the hull through pilot transfers. Losing an escort in the territory campaign also loses its fitted gear. Spare items stay safe.

### Workshop

Switch tabs with **Q / E** or **LB / RB** to build specialist equipment. The same slots accept these items. A locked recipe has a **View research** button. Press **T / controller X** to open the relevant project. An owned spare always fits without learning its recipe if you have enough power.

- **Mining laser** costs 300 CR, 120 scrap and 350 Aether. It uses 2 power. A pull takes 0.45 seconds instead of 0.70, divided by the number of mining lasers. The squadron shares six pulls per Veil Tear.
- **Salvage processor** costs 300 CR, 200 scrap and 150 Aether after **Industry → Salvage teams**. It uses 3 power. Each processor adds 25% to the scrap its ship collects from fighter drops. Wreck salvage pays the usual amount.

Shop items use 1 power each. Light, medium and heavy hulls start with 4, 5 and 6 power respectively. Each reactor upgrade adds 1 power, up to three upgrades. Older saves keep installed equipment, spares and reactor upgrades and gain an empty fourth slot.

### Ship roles and live orders

In the Hangar, select an occupied escort berth and press **A / Enter** on [Change role](docs/campaign/change-role.png). Choose a [ship role](docs/campaign/roles.png) and confirm. The role stays with the ship when pilots transfer.

- **Wing** guards you, even when you send the rest of the squadron away. Your first companion starts here. Assigning a new Wing makes the previous one an Escort.
- **Escort** flies in formation and engages nearby threats. Newly purchased ships start here.
- **Miner** automatically seeks Veil Tears, [collects Aether](docs/campaign/mining.png) and rejoins you when the supply runs out. Miners share the same six pulls per tear with you. Their cargo counts towards Violet Harvest and is banked on successful extraction.

After entering a sector, tap **D-pad Up** or **Up Arrow** to slide [four orders](docs/campaign/orders.png) into the bottom-left corner. [Flight continues at full speed](docs/campaign/orders.mp4). Keep steering with the stick or A/D. Tap a direction once to give an order, or **B / Backspace** to dismiss the list without changing anything.

- **↑ Attack** sends Escorts and Miners out to hunt hostiles.
- **← Mine** sends them to gather Aether from remaining Veil Tears.
- **↓ Follow me** recalls them and keeps them near you.
- **→ Defend** guards your current position, or the nearest extractor on Contested Ground.

Open the list and press **Y / R** to resume the roles set in the Hangar. Every sortie starts with those roles. Dimmed commands need an available Escort or Miner, and Mine also needs a live Veil Tear. If you have only your starting Wing, you can change its role in the Hangar before the next flight.

On **level 3–5 patrols**, pilots following you cover threats within 175 m of your ship and targets ahead of you. Use **Attack** to send Escorts and Miners after fighters on your flanks. Your Wing keeps guarding you. Outside Last Stand, your crew takes at least 0.35 seconds between volleys.

### Flying a contract

All three factions share the campaign screens and flight HUD. Your first visit to Missions highlights **Broken Signal** in your home region. After launch, fly through the jagged purple **Star Rift** to enter the selected area.

On rescue, cargo, harvest and patrol flights, two fighters cross your path as you come through the rift. On PS Vita, the Campaign camera zooms in by 20%. Watch for portals on either flank. They give you **1.5 seconds** to line up a shot or turn away. Waves advance every 15 seconds, bringing more fighters and a greater chance of meeting bombers or aces. Once you finish the objective, only light interceptors join the chase. No new portals open in the last kilometre home.

Get behind a fighter to deal **triple laser damage**. Shoot down fighters for drifting repairs worth 5, 10 or 15 hull on levels 1–2 and in Last Stand, or 3, 5 or 8 hull on levels 3–5. Ramming a fighter to finish it leaves scrap but no repair. During impact recovery, ploughing into another fighter deals no damage to it.

Fly close to a repair to pull it in. At full hull you can leave it for another pass. Bombers also drop a spare bomb to refill your rack. Repairs last 24 seconds in Campaign and Raider Hunt and 30 seconds in Rift Fight and Wing Leader Challenge. Scrap lasts 28 seconds and bomb refills last 32.5 seconds.

**Pip** speaks for Relay HQ and **Voss** for Foundry HQ. They brief you as you enter the sector, warn you at 30% hull, call out escape pods and confirm recoveries. Once the objective is complete, they direct you back to the rift. A separate call confirms extraction or reports a failed mission. Captions stay on when audio is muted.

- **Broken Signal** — Follow the green marker and circle the distress beacon to rescue the crew.
- **Lost Cargo** — Follow the radar markers, collect all three cargo pods and extract.
- **Violet Harvest** — Harvest 900 Aether from Veil Tears. Draining two Veil Tears always gives enough.
- **Unwanted Guests** — [Watch the opening dogfight](docs/campaign/dogfight-preview.mp4). Destroy 12 hostiles while your ship is inside the patrol zone. Your squadron’s kills count too. Expect reinforcements when you enter the ring and again at six kills.
- **Contested Ground** — Select a **Control** quest such as **Aether Mine** in the Shallows. Fly with your existing squadron against waves of rival fighters. Each takes one or two hits. [View the map](concepts/aether-mine/contested-ground.png), [watch the tactical preview](concepts/aether-mine/contested-ground.mp4) or [see the opening fight](concepts/aether-mine/flight.mp4).

At the mine, fly through an uncontested ring to claim A, B or C. Your escorts can claim rings too. Rival ships need 1.5 seconds alone inside a ring to take it. When your squadron gets close, they use the same stalking, pursuit and firing runs as Rift Fight. Every 12 seconds, the side holding at least two extractors earns one shipment. The first to five wins. Return through the Star Rift to bank the listed credit reward and 500 Aether.

Your ship keeps moving. Brake or turn in tight circles inside a site until the rescue or harvest finishes. The Star Rift stays open behind you. Fly back through it after completing your objective to bank your cargo and collect your pay. **Returning early fails the mission** and forfeits the cargo and pay from that sortie.

The **Orbit radar** in the top right sweeps 1,050 m around your ship every five seconds before upgrades. Triangles track hostile fighters live. Chevrons on the rim point towards fighters beyond radar range. Outcast markers are pink, with a ring around each nearby salvager. Other hostile fighters appear in red. Orange triangles fade from the last position where the sweep spotted a creature. Your heading, escorts and mission guidance stay live. The green diamond marks the objective and the purple lightning bolt marks the rift. At the mine, A, B and C show who holds each extractor. A white ring highlights your next target. The pink arc shows hull and the blue arc shows boost. The gold tick marks the 100 boost needed to dodge or roll. Below the radar, the bomb icon shows remaining bombs and capacity between the hull and boost percentages.

- Use W/S or the arrow keys to browse, Enter to select and Backspace to go back. You can also click a row to select it or right-click to go back. On a controller use the left stick or D-pad, A and B.
- Campaign, Rift Fight and Asteroids share ship sizes, hitboxes and laser mounts. Hits follow the visible hull through turns and barrel rolls. Lasers leave the guns on the sprite, and wide pairs angle slightly inward to meet about 250 m ahead. See the hitboxes and laser mounts for the [first five ships](docs/campaign/ship-hitboxes-1.png) and [remaining five ships](docs/campaign/ship-hitboxes-2.png).
- In the Dispatch, press **Ctrl** or controller **Y** to turn 180 degrees. With the orders list open, Y restores squadron roles. The Black Draft now has the same cruise and boost speeds as in Arcade.
- On keyboard, use A/D or Left/Right to turn and Q/E for tighter turns. Shift boosts, S brakes, Z/X roll left and right, and P pauses.
- On a controller, steer with the left stick or D-pad. Hold **LT** for tighter turns, **LB** to boost or **RB** to brake. On PS Vita, use **Square**, **L** and **R** respectively. Start pauses the game. Y opens flight controls on the bridge and on pause. Start on the main menu opens the exit dialog.
- In every mode, **flick the right stick** to dodge 90 m in that direction on screen. A flick within 45 degrees of the ship’s tail makes you brake, turn and fly in the new direction instead. Both moves last 0.5 seconds and cost 100 boost. Centre the stick between flicks and allow another 0.5 seconds to recover.
- In Campaign, press Space or controller A to drop a bomb behind your ship. It stays where you dropped it. Fly clear before it explodes or the blast can damage your ship.
- Before upgrades, the Cinder Kestrel and Black Draft each start a campaign sortie with two bombs. The Dispatch and Soot Moth carry one each. The Boiler Lance and Cinder Hauler carry four each. Pickups refill the rack up to its current capacity.
- Your squadron’s bombs have gold warning rings and explode in yellow. Enemy bombs have red warning rings and explode in red. A bomb arms after a quarter of a second, then explodes when an opponent enters its trigger radius or when the two-second fuse runs out. **Both fleets take damage from their own bombs**, including the ship that dropped them. A direct blast deals 40 base damage to opponents and 20 to allies, with less damage at the edge. Enemy friendly fire gives you no kill or patrol credit. A dropped bomb stays live even if its pilot goes down.
- **Ramming a friendly ship can damage both hulls** once you enter the sector. Faster impacts hit harder. Light brushes and the approach to the rift are safe. Escorts steer away from impending collisions, but give them room when you turn. In formation, the three escort positions respond to your manoeuvres after 0.5, 0.6 and 0.7 seconds.
- Fly over blue shards for Veilstone. Stay inside the violet marks around a **Veil Tear** to draw 75–100 Aether every 0.7 seconds, or every 0.45 seconds with a mining laser. Six pulls drain the tear for 450–600 Aether in total. You can move or turn while harvesting. Leaving cancels only the unfinished pull. Pulsing amber circles warn of Volatile blasts.
- Destroyed escorts leave an empty berth, even if you abort the sortie. The Outcasts can rebuild one hull with Reconstruction on a successful salvage flight. If a pilot was aboard, fly over their escape pod to rescue them. Otherwise finish another sortie or pay 100 CR for retrieval under **Fleet → Barracks** (50 CR with Triage or free with Lifeline). The pilot keeps their experience. Buy a replacement hull in the Hangar or assign the pilot to a different ship.
- Extraction banks cargo, mission credits and pilot progress. Older saves convert automatically at 250 Aether for every 3 old units. Failed and aborted missions lose unbanked rewards. Closing the game mid-flight discards that sortie.
- Campaigns use `campaign_1.txt` through `campaign_5.txt`, independently of Arcade's `starrift_save.txt`. Slot 1 can import the original `relay_save.txt`. Deleting that campaign leaves the original file intact and creates `relay_save.txt.dismissed` to prevent it from reappearing. Run `bash tests/run_campaign.sh` for headless flight and profile checks.

### Replaying the balance tests

Run `bash tests/run_playtest.sh 4 17 29 43 61 72 88 142 167 203 300 303 > flights.csv` for the 12 starting layouts used in the balance pass. Use `bash tests/run_playtest.sh --conquest 17 61 303 > conquest.csv` to skip Last Stand and play to ten regions. Omitting seeds runs layout 17. Each seed runs all three factions twice. The runner keeps profiles in memory and writes a per-flight CSV to standard output and summaries to standard error.

- **Focused** uses the first starter, seeks relics, spends spare research resources and dispatches escorts when the displayed chance is at least 80%.
- **Alternate** flies the other starter, prioritises contested sites, relies on timed research and incidental relics and flies every defence personally.

Run `bash tests/run_playtest.sh --assault` to compare fully upgraded fleets against both possible rivals. Each faction flies 24 assaults per tactic. One pilot flies straight at the objectives, one ignores every fourth pulse and one responds to every warning. The two evasive pilots wait at least 0.35 seconds before turning.

Run `bash tests/run_playtest.sh --equipment > equipment.csv` for 1,512 matched flights across the three factions. Each fully upgraded squadron flies with empty slots, lasers, shields, lasers and shields together, that pair with tractors, repair drones alone, and all four shop items together. Compare patrols and direct or evasive assaults by extraction, time to clear the pylons, damage absorbed, hull damage and escort losses. A zero pylon time means the squadron never cleared all three.

The two campaign pilots dodge pulse warnings and use normal steering, braking and boost, revisiting decisions ten times per second at 60 simulation frames per second. They leave escorts on their assigned roles. Each flight ends on extraction, failure or a four-minute abort. Runs stop after 90 rounds. The runner exits unsuccessfully if a campaign fails to reach its goal. Reported time counts flight simulation only, excluding menus, map animations and player deliberation.

## Arcade

Choose **Arcade** from the main menu. Esc, Backspace, right-click or B takes you back one screen. Fight through escalating rift waves, draft run upgrades from scrap, survive asteroid fields, defeat faction bosses and the opposing flagship, then spend credits on ships and cosmetics.

Two members of your fleet [walk around the landing pad](concepts/crew-design/hangar-crew.mp4) on Open Deck. Click either person or press **P** or **LB** (**L** on Vita) for a [close-up beside the ship](concepts/crew-design/ward-in-game.png). Use **Left / Right** to switch between them. Press **Esc** or **B** to return to the deck. Changing the ship brings in a new pair. Paint and custom names preserve the crew.

On PS Vita, Rift Fight and Asteroids use 20% zoom. A faint blue line marks the edge of the arena. The camera stops there while your ship can keep flying. Cross the line and your ship and camera move to the opposite side. Shots keep travelling beyond the visible area until they hit something, reach their range limit or leave the arena.

### Flight Academy

Open the **Command Terminal** on the right of the Arcade hangar and select **Flight Academy**. Choose any of the six missions to launch straight into a loaner Cinder Kestrel. Your ship and Launch Bay assignment stay on the deck.

Practise turning and wrapping in **First Flight**, then learn how to dodge and recharge in **Evasive Manoeuvres**. **Target Practice** marks a firing lane behind an unarmed fighter. **Salvage Operations** takes you from a damaged hull to your first scrap draft. In **Engineering Trial**, combine Impact Shield with Orbital Blades and try Juggernaut. **Final Examination** is a solo duel against Lt. Elias Krail.

After a lesson, retry it, continue to the next one or return to the Academy. Pause with **Esc / Start** to leave early. Your Arcade profile saves completed lessons. Training earns no credits, scores, ship records or fusion discoveries.

### Rift Fight equipment cards

On [ship selection](docs/arcade/faction-passives.png), use **X** (**Square** on Vita) or **Tab** to change faction and **Left / Right** to browse ships. Press **LB / RB** (**L / R** on Vita), press **P**, or click the panel below the stats to switch between [faction bonuses](docs/arcade/factions.md) and [ship details](docs/arcade/ship-passives.png). Both apply together. Switching the display keeps your selected ship and flight.

Choose your flight at the [Command Terminal](concepts/flight-deck/command-terminal.png) on the right of Open Deck. **Compare ships** lets you browse hulls and set difficulty with **Y** or **W / S**. The game remembers your last choice between Rift Fight and Classic Rift Fight.

Only [Boiler Lance, Cinder Hauler and Rook](docs/arcade/bomber-loadouts.png) launch with bombs in Rift Fight, Wing Leader and Asteroids. Each carries two and keeps its dodge and roll.

- **Rift Fight** and **Wing Leader** use equipment cards. Bombers start with a level 1 Bomb Bay in the first of four slots, on **A** (**✕** on Vita or **1** on keyboard). You can upgrade it or replace it with captured gear. Other ships can draft Bomb Bay. The first two cards in each [draft](docs/arcade/equipment-draft.png) are ordinary upgrades. Once you own equipment, the third has a 50% chance to offer a relevant equipment upgrade when one is available. Choose one card or take Full Repair underneath.
- **Classic Rift Fight** offers [three upgrades from the original pool](concepts/flight-deck/classic-upgrades.png). Pick one with **1–3** or take Full Repair with **4**. The equipment rack, bombs and captured technology are disabled for this flight.
- **Asteroids** has no drafts, so only bombers can drop bombs.

You have **four equipment slots**. The rightmost card cycles through the shared items in random order, with Plasma Laser available to ships with stock lasers and Interceptor Deployment available to Relay and Outcast pilots. See the [Arcade faction guide](docs/arcade/factions.md). **Once all four slots are filled, the rightmost card always upgrades gear you own.** It offers an [item-specific upgrade](docs/arcade/equipment-upgrades.png) that matches the draft rarity. Captured gear can also gain levels here. If you've maxed out every matching upgrade, the card adds levels to an existing item.

Active items take **A → B → X → Y** in pickup order, **✕ → ○ → □ → △** on PS Vita or **1 → 2 → 3 → 4** on keyboard. Each card previews its button. Repair Drones and Plasma Laser show **AUTO** and leave the next button free. For example, picking Repair Drones, then Blades, then Bomb Bay puts Blades on A and Bomb Bay on B. The [bottom display](docs/arcade/equipment-flight.png) shows your bindings, levels, timers and ammo. Drafts and pauses freeze all timers.

- **Orbital Blades** cut ships and asteroids for 2 seconds at level 1. Melee upgrades increase blade damage. Recharges in 8 seconds.
- **Impact Shield** blocks collision damage for 2 seconds at level 1. You can still deal ram damage. Lasers and explosions still hurt. Recharges in 10 seconds.
- **Decoy Beacon** drops a stationary cyan beacon behind you. Regular fighters within 520 m chase and attack it for 3 seconds at level 1. Wing leaders and bosses ignore it. The 12-second recharge starts when the signal ends. Higher levels extend the broadcast. **Beacon Cycling** cuts recharge by 15%, **Signal Amplifier** adds 100 m of range and **Long Broadcast** adds a second of duration.
- **Missile Swarm** launches six homing missiles at ships within 600 m. They split evenly, with the nearest ships getting any extras. If a target goes down, its missiles seek another nearby ship. The 14-second cooldown starts on launch. With no target in range the launcher stays ready. Each missile deals 10 damage at level 1 and gains 2 per extra level. **Rapid Reload** cuts cooldown by 15%, **Long Range Radar** adds 100 m of range, **Heavy Warheads** adds 25% damage and **Twin Launchers** adds two missiles.
- **Scrap Drone** collects loose scrap for 4 seconds at level 1 and recharges in 12 seconds. The one-time Rare **Pickup Drone** upgrade gives priority to repairs when your hull is damaged, then bomb refills when you have room, then scrap. It leaves unneeded drops in place. Pickup range, healing and scrap bonuses apply.
- **Repair Drones** take one equipment slot and automatically restore 4 hull HP every 6 seconds at level 1. Each extra level adds 1 HP per pulse.
- **Overdrive Boost** is a passive that doubles the speed gained above cruise while boosting, adds 25% boost capacity and extends standard rolls and dodges to 120 m. Higher levels speed up boost regeneration. **Reserve Cells** adds 10 percentage points of capacity, **Vector Jets** adds 10 m of roll and dodge distance and **Afterburners** adds 0.25× to the speed gain. Overdrive Boost and Fortress Hull are mutually exclusive. Lifeline retains its 135 m slide.
- **Gravity Well** pulls fighters within 360 m toward a fixed point behind you for 3 seconds, then recharges for 14 seconds. Higher levels extend the pull. Leaders resist it and the station stays fixed. **Flux Capacitor** cuts recharge by 15%, **Event Horizon** extends the radius by 60 m and **Time Dilation** adds 1 second.
- **Proximity Mines** drops three mines across your wake. They arm after 0.35 seconds, expire after 10 seconds and recharge in 8 seconds. An enemy within 48 m triggers a 100 m blast that hits enemies for 24 damage plus 4 per extra level. **Quick Release** cuts recharge by 15%, **Blast Radius** adds 20 m and **Shaped Charges** adds 25% damage. Drop mines alongside Gravity Well to pull pursuers into the middle mine.
- **Flamethrower Exhaust** leaves a 32 m wide trail while boosting. Your own flames hurt you if you cross back through them. Flames linger for 1.5 seconds and hit ships and asteroids for 5 damage every 0.25 seconds, plus 1 damage per equipment level above the first. **Hot Fuel** adds 20% damage, **Wide Nozzles** adds 8 m of width and **Slow Burn** adds 0.5 seconds of burn time. **Sticky Flames** keeps asteroids and ships, including yours, burning for 3 seconds after leaving the trail. Contact refreshes the burn without stacking damage. Works with Overdrive Boost and excludes Fortress Hull.
- **Plasma Laser** replaces your main guns with one continuous forward beam at one-quarter of your normal laser range. It pierces regular fighters and stops at rocks, wing leaders, bosses and the station. Laser upgrades still apply. Higher equipment levels improve beam damage.
- **Sniper Laser** fires an instant forward shot on its own equipment button while your main guns keep firing. It reaches the arena edge and can hit off-screen. The shot stops at the first ship or asteroid, deals 48 base damage at level 1 and recharges in 8 seconds. Higher levels increase damage. **Quick Chamber** cuts its cooldown by 15%, **Capacitor Bank** adds 25% damage, **Piercing Shot** lets it pass through the first regular fighter, and **Kill Confirm** refunds 2 seconds of cooldown when a shot kills a ship.
- **[Bomb Bay](docs/arcade/bomb-bay.png)** holds two charges at level 1 on any ship. Each extra level adds one to capacity and gives you one more bomb. Tap its assigned button to drop a bomb behind you. Collect refills from bombers and bosses. Bomb Bay uses ammo and has no cooldown.
- **Interceptor Deployment** calls in two full-size allied ships from the top of the arena. They fly independent attack runs with their normal hull health and guns. At level 1 they break off after 6 seconds and fly out. The 18-second recharge starts when they break off.

Common, Rare, Epic and Legendary equipment cards add **1, 2, 3 and 4 levels** respectively. Repeats keep the same slot and preserve its timer. Higher levels extend the blades, shield, scrap drone and interceptor support with diminishing returns. Blades also hit harder. Your equipment lasts through survival cycles and resets on a fresh run.

Item-specific upgrades include extra blades, faster repairs, stronger shielded rams and a wider scrap collection radius. In equipment runs, **Blast Lining, Blast Shielding, [Spare Bomb Rack](docs/arcade/bomb-upgrade.png), Expanded Bomb Bay and [Siege Payload](docs/arcade/equipment-legendary.png)** only appear after you acquire Bomb Bay. Three upgrades benefit multiple items.

- **Rapid Recharge** cuts all equipment cooldowns by 10%, including automatic repairs. Percentage reductions stack up to 50% per item.
- **Extended Operation** adds 15% to the duration of timed equipment, including captured gear.
- **Overclocked Systems** takes one second off equipment cooldowns other than Phase when blades, a Siege Field pulse, Arc Relay or Siphon Array destroy a ship. Ram kills also count while Impact Shield or Siege Drive is active.

#### Captured technology

Defeat the **wave 10 captain** or **wave 15 admiral** in Rift Fight with Equipment cards enabled to [capture their technology](docs/arcade/captured-technology.png). This reward leaves your scrap and next draft target intact.

- **Install** the item at level 4 in a free slot. With four slots full, [choose an item to replace](docs/arcade/captured-replacement.png). Its level and button carry over. Its unique upgrades and timers are lost. Replacing automatic Repair Drones assigns the unused button and leaves your other controls alone.
- **Salvage** the capture to keep your loadout. Choose one free upgrade from up to four random cards for equipment you own. Captains give you one pick. Admirals give you two. After your [first pick](docs/arcade/salvage-first.png) takes effect, the game [deals a fresh hand](docs/arcade/salvage-second.png) for your second pick. Stackable cards can return. Each hand excludes perks you've already maxed out.

After the wave 15 admiral, any faction can choose **Phase** before the wave 20 station fight. Press its equipment button to pass through ships and asteroids for 2 seconds at level 1, or 3 seconds when installed at level 4. Enemies can still target and damage you. Ending Phase inside an obstacle ejects you and deals damage equal to half your maximum hull before shields. A failed ejection destroys the ship. A 10-second cooldown begins when Phase ends. Later drafts can offer Phase Cycling for cooldown, Phase Wake for duration, and the purple Phase Fire card. Your weapons pause during Phase by default. Each Phase Fire card restores 10 percentage points of your normal laser fire rate during Phase, up to 100%.

Each rival fleet has its own pair of legendary items. You can only acquire them from their commanders.

- **Rebellion** · Ward's **Phase Cloak** breaks targeting and lets lasers pass through you. Keel's **Arc Relay** strikes up to three ships every 0.6 seconds.
- **Empire** · Rusk's **Siege Field** blocks frontal lasers and releases a shockwave when it expires. Blocked shots strengthen the pulse. Holt's **Siege Drive** increases fire rate by 50% and doubles ram damage.
- **Outcasts** · Vex's **Salvage Swarm** gathers nearby scrap. While active, each collection earns 25% extra scrap and 2 temporary shield points. Ash's **Siphon Array** drains a nearby ship every half second, restoring up to 2 hull HP per pulse.

#### Build cards

In Rift Fight with Equipment cards enabled, you can take each of these seven upgrades once per run. They use no extra slots. Check the [flight display](docs/arcade/build-bonuses.png) under the upgrade icons for active bonuses and the time remaining on Momentum. Only enemy ship kills count toward kill bonuses.

**[Rare cards](docs/arcade/build-cards-rare.png)**

- **Momentum** adds 15% melee damage after each damaging ram against a ship or asteroid, up to 75%. It benefits both rams and blades. Ramming again refreshes the five-second timer.
- **Adrenaline** restores 15 boost per kill, up to your tank capacity. A kill also clears a boost stall.
- **Salvaged Payload** requires Bomb Bay. Destroy at least three ships with a single bomb to get one bomb back. Chain Reaction kills count toward the same refund.

**[Epic cards](docs/arcade/build-cards-epic.png)**

- **Vampiric Blades** requires Orbital Blades. Each blade kill restores 2 hull HP, up to full health.
- **Chain Reaction** requires Bomb Bay. Ships destroyed by your bombs explode for half the original damage at 65% of the radius. These secondary blasts can destroy more ships and continue the chain. Only the original blast can hurt your ship.
- **Redline** raises laser, melee and bomb damage by 35% while your hull is below 30%.
- **Relentless** raises primary fire rate by 5% per ship kill, up to 50%. Taking hull damage resets the bonus. Fully shielded hits preserve it.

## Requirements

- macOS
- Homebrew
- Xcode command-line tools (`g++`)

## Build & Run

```bash
brew install raylib
make build    # compiles to ./game
make run      # builds if needed, then launches
make clean    # removes the binary
```

The build script looks for raylib via `brew --prefix raylib`. If the build fails, confirm raylib is installed and try `make build` again.

#### Playtest logs

Each Arcade run, Campaign sortie and Raider Hunt gets a CSV. On macOS, look in
`playtest-logs/` next to `game`. On PS Vita, create an empty file named
`enable-playtest-logs` in `ux0:data/StarRift/`, then start a run. The game
writes to `ux0:data/StarRift/playtest-logs/`. Copy the CSVs to your computer
using VitaShell over USB or FTP. Remove the flag before starting another run
to turn logging off. Turning it off keeps the existing logs.

The filename and `started_utc` give the UTC start time. `time_s` is the
in-game clock, and `seq` orders rows that share a timestamp. To compare
like-for-like sessions, start with `schema`, `build_id`, `platform` and
`mode`, then check the settings rows. The build ID includes the Git
revision and a fingerprint of the working files, including uncommitted
source and asset edits. Campaign logs also record the sortie seed.

From schema 5, Arcade `scrap` records all scrap collected in the run, including
bonuses. The `draft_scrap` column shows progress towards the next card and
stays blank in modes without drafts. In older Rift Fight and Wing Leader logs,
sum the `amount` values on `scrap_pickup` rows to recover the haul when the log
is complete. Campaign and Raider Hunt still report cargo in `scrap`.

Start with `run_end` for the outcome, then work backwards through damage,
defensive blocks, equipment, spawns, orders or objectives. One-second
`state` rows show position, movement, hull, shield, boost, ammo, active
enemies and surviving escorts. Damage rows distinguish raw damage, shield
absorption and hull actually lost. `object_slot` is an Arcade pool slot or
Campaign/Hunt escort berth where the event provides one. Pool slots can be
reused within a run. Extra numeric fields depend on the event type.

New Arcade flights also write a matching `.frames.csv` file. Keep both files
together. About five times per second the game samples the pilot and active
enemy ships, including position, velocity, heading and hull. The pilot has
`id=0`. Match enemy `id` to `enemy_id` in the event file where available.
These IDs last for one spawn within one flight, even when another ship takes
over its slot. The new column follows `draft_scrap` in the schema 5 event file.
Earlier versions of schema 5 lack it, so check the header before joining.
Time uses the same clock in both files. Coordinates increase right and down
from the top left. Headings run clockwise from up and can differ from travel
direction. Use the arena dimensions from `settings,arena` to handle wrapping.

Logs flush about every two seconds of active play and at normal run end.
Arcade records through the end of long runs. Campaign and Raider Hunt keep
their 20,000-row limit and report omissions. Interrupted runs may have no
`run_end` row. Use [Black Box](#black-box) to export one flight for analysis.

**Release build** (strips dev-only settings and console debug output from the binary):

```bash
STAR_RIFT_RELEASE=1 make build
```

**Dev mode at launch** (enables debug settings immediately):

```bash
./game --dev
```

### Arcade gamepad

Your ship flies forward automatically. Laser-equipped ships fire automatically. Steer with the left stick or D-pad Left / Right and hold LT for tighter turns. D-pad Down brakes. In equipment runs, the face buttons activate gear in pickup order and D-pad Up flips the Dispatch. In Classic and Asteroids, Y flips the Dispatch. In Asteroids, A drops a bomb if equipped.

Hold **LB** to boost or **RB** to brake. On PS Vita, hold **L** to boost or **R** to brake. For tighter turns, push the stick fully in equipment runs or hold **Square** in Classic and Asteroids. Press Start to pause.

The Cinder Kestrel’s **Slipstream** halves incoming laser damage while boosting in Arcade. A tailshot kill gives you two seconds of the same protection. The timer starts when you stop boosting, or immediately if you were cruising. Another tailshot kill refreshes the timer.

The Soot Moth’s [**Flashpoint**](docs/arcade/factions.md#foundry) ignites a ship when both bolts from one volley hit it within 150 m. It burns for two seconds, taking 3 damage every half-second. A second pair doubles the damage. Further pairs refresh the duration.

The Shrike’s [**Playing Dead**](docs/arcade/playing-dead.png) leaves a false wreck when you collect scrap below 40% hull. Fighters within 300 m target the wreck for two seconds. An eight-second cooldown starts when it falls apart. If there’s nobody to fool, the passive stays ready.

**Flick the right stick** to dodge 90 m in that direction on screen. Flick within 45 degrees of the ship’s tail to brake, turn and fly in the new direction instead. For example, if you’re flying diagonally down and right, a flick straight left triggers a reversal and leaves you facing left. Either move costs 100 boost and lasts 0.5 seconds. Boost recharge pauses during the move. Return the stick to centre and wait another 0.5 seconds before the next flick, or 0.375 seconds for Relay ships in Rift Fight.

Use the left stick or D-pad to navigate, A to confirm, and B to go back. On the run summary, X restarts. Press Y on the main menu to open the gamepad controls. On Open Deck, press RB to enter the Crew Hall. Press LB anywhere in the hall to return to your ship. Use LT / RT on the deck to bring an owned ship onto the pad. Press D-pad Left then A to enter CosmoX, or use Y as a shortcut.

## Project Layout

[Jump to quick file links](#quick-file-links).

```
main.cpp              Entry point and screen routing
header/               Headers grouped by core, ui, gameplay, meta
src/core/             Save data, audio, textures, difficulty
src/ui/               Menus, overlays, run summary, pause menu
src/gameplay/         Player, enemies, lasers, asteroids, game loop
src/meta/             Credits, cosmetics, card draft, run history
.venv/bin/            Build, run, and clean scripts invoked by make
```

## Display

Star Rift opens in borderless fullscreen. Rift Fight and Asteroids Mode both use a 1920 × 1080 (16:9) arena rendered at 1080p. The game scales to fit the display without stretching and adds decorative padding on other aspect ratios. Press the controller View button or **F11** (or **Fn + F11**) to switch to a resizable window.

## Controls

Press **C** on the main menu (or **P → Controls** in-game) for the full controls overlay.

| Context | Keys | Action |
|---------|------|--------|
| Any screen | F11 (Fn + F11 on some Macs) | Toggle between borderless fullscreen and a resizable window |
| Main menu | W / S, arrows, mouse or D-pad | Navigate options |
| Main menu | Enter, click or controller A | Select |
| Main menu | C | Toggle controls overlay |
| Main menu | Esc, Backspace, right-click or B | Open quit confirmation |
| Rift Fight ship selection | Tab / Shift + Tab, controller X or click a faction | Change faction |
| Rift Fight ship selection | P, LB / RB or click below the stats | Switch between faction and ship details |
| Asteroids and Wing Leader ship selection | Tab / Shift + Tab, LB / RB or click a faction | Change faction |
| Ship selection | A / D or Left / Right | Browse ships in the selected faction |
| Ship selection | W / S or controller Y | Change difficulty |
| Command Terminal | Scroll over the monitor, or focus it and use Left / Right or LT / RT | Preview flights without changing the assignment |
| Command Terminal | Open the terminal, then click a flight or use Up / Down and Enter or controller A | Assign a flight to the Launch Bay |
| Ship selection | Enter | Confirm ship |
| Ship selection | Backspace | Back to menu |
| In-game | Q / E | Turn tightly |
| In-game | A / D or Left / Right | Turn left / right |
| In-game | S or hold RB | Brake |
| Rift Fight with equipment | 1–4 or A / B / X / Y | Activate gear in pickup order, skipping automatic Repair Drones |
| Dispatch | Ctrl or D-pad Up with equipment, Ctrl or Y otherwise | Turn 180 degrees |
| In-game | Z / X | Roll left / right |
| In-game | Flick right stick | Dodge in that direction, or brake and reverse when flicking towards the tail |
| In-game | Left Shift or hold LB | Boost |
| In-game | Automatic | Fly forward |
| In-game | Automatic | Fire lasers (50% rate while braking, 75% with Brake Barrage) |
| Classic, Asteroids and Campaign | A (controller) / Space | Drop a bomb behind you |
| In-game | P or Start | Pause |
| In-game | Esc, Backspace, right-click or B outside equipment flight | Pause or dismiss open squadron orders |
| Pause menu | W / S | Navigate options |
| Pause menu | Enter | Select |
| Pause menu | P | Resume |
| Card draft | A / D, arrows | Browse cards |
| Card draft | 1–4 / Enter | Pick upgrade |
| Card draft | 5 or Down then Enter / controller A | Full Repair |
| Card draft | Click | Pick highlighted card |
| Run summary | R | Restart run |
| Run summary | M | Return to menu |
| Arcade deck | Left / Right or LT / RT | Change the ship on the pad when the Command Terminal is out of focus |
| Arcade deck | Click a crew member, P or LB | View the crew beside the ship |
| Arcade deck | Click the stairs, press Down from Command then A, or use RB / H | Enter the Crew Hall |
| Crew Hall | LB or H | Return directly to Open Deck from anywhere in the hall |
| Crew Hall | Left, Right or Up, then A / Enter | Open the jukebox, Boss Museum or Black Box |
| Crew Hall | Left stick forward / back, W / S or mouse wheel | Move along the corridor |
| Jukebox | Select a song, cassette or slider with a click, A or Enter | Play a song, change a part or adjust its volume |
| Boss Museum | Left / Right, then A / Enter | Browse exhibits and inspect a ship |
| Black Box | D-pad, left stick or arrows, then A / Enter | Use the highlighted control or watch a clip |
| Black Box | Down from playback, then A / Enter | Open Career to compare your recorded Arcade flights |
| Hall station | B, Esc or right-click | Step back one level |
| Arcade deck | W / A / S / D, then Enter | Use Launch Bay, CosmoX, Shipyard or Command Terminal |
| Arcade deck | Q | Launch the assigned flight |
| Arcade deck | C | Open CosmoX for that ship |
| CosmoX | Arrow keys / Enter | Browse and confirm |
| CosmoX | Q / E | Change tab or palette |
| CosmoX | Ctrl / Cmd + S | Choose a slot to save and equip a design |
| Flight Deck | A / D or Left / Right | Move between berths |
| Flight Deck | W / S or Up / Down | Change faction deck |
| Flight Deck | Enter / Space | Purchase ship |
| Flight Deck | Drag a model / R | Rotate the ship / reset its angle |
| Flight Deck | X / F | View fusions on the current ship |
| Fusions | Up / Down and Left / Right | Browse fusions and switch ships |
| Fusions | Enter / Space, hold Y, Esc | Replay assembly, compare with the original hull, return to the deck |
| Run history | A / D | Switch Rift / Asteroids tab |
| Run history | W / S | Browse entries |
| Settings | W / S | Navigate options |
| Settings | A / D | Adjust value |
| Settings | ` (grave) | Toggle debug mode |
| Sub-screens | Esc, Backspace, right-click or B | Back one screen |

## Game Modes & Screens

### Main Menu

The [main menu](docs/main-menu.png) fills the window and moves the live preview above the menu on [narrow screens](docs/main-menu-narrow.png). Use the back arrow on a submenu or press Esc to return to the previous selection.

- **Continue** opens the last campaign you played, including any pending raid or rival turn. The first time you use an older installation, it selects the most recently saved readable campaign.
- **[Campaigns](docs/campaign/campaign-saves.png)** shows all five slots. Click the bin beside a save or highlight it and press **Delete** or **X** (controller **X**, Vita **Square**). [Confirm Delete save](docs/campaign/delete-save.png) to free that slot. **Cancel** is selected by default. If you delete your last played campaign, **Continue** switches to the newest remaining save. With no playable saves, **New campaign** starts setup in the first empty slot.
- **Arcade** opens the hangar. **Launch Bay** sends your ship off the pad, then shows it flying in orbit before the run begins. Press A, X, Enter, Space or click to skip the current animation. Use the **Command Terminal** on the right to choose Rift Fight, Classic Rift Fight, Asteroids or Wing Leader, change difficulty, compare ships or open **Run History**. The bay remembers your regular flight for the session. Each Wing Leader mission needs your confirmation. Visit **CosmoX** on the left to customise your ship, or select the landing pad to open the **Shipyard**. Arcade credits and unlocks are separate from campaign progress.
- **Settings** includes audio, display, Arcade appearance, controls and **Replay intro**. The opening story plays automatically on first launch.
- **Quit** asks for confirmation. During an Arcade run, pause and select **Leave run** to return to Arcade.

The game keeps the last campaign slot and opening status in `menu_state.txt`. Run `bash tests/run_menu.sh` to test navigation with temporary saves.

### Rift Fight

[Choose Relay, Foundry or the Outcasts](docs/arcade/faction-passives.png). Your [faction passive](docs/arcade/factions.md) applies in both Rift Fight and Classic Rift Fight. Every launch and restart picks one of the other two factions at random. The wave banner names your opponent. The game rerolls the opposing faction after every flagship defeat, so the same faction can return.

Wave 1 opens with a rotating world. Earth, a ringed gas giant, an ice moon and a volcanic planet all appear once before the next shuffle. Two small moons orbit the ringed giant at different speeds, and a single grey moon circles the volcanic planet. Each world can approach from the left, right, top or bottom. On wave 2, your carrier flies past as the planet glides away. The fleets start trading fire on wave 6 and usually meet every third wave. They return from the opposite direction with damage from earlier battles. The distant ships, their fire and the wreckage can’t hit you or block shots.

The main survival mode. Enemies and asteroids spawn in escalating waves (15 seconds for waves 1–5, 25 for 6–10, and 30 for 11–20 in each cycle). Boss waves wait for the boss to be defeated. Rift Fight tracks separate records for combat score and survival time. Pick a difficulty before launch.

**[Listen to Starfighter](concepts/music/Starfighter.mp3)** in a shortened run through all 20 waves. *Slipstream* opens on wave 1, *Rivet Line* on 6, *Afterburn* on 11 and *Black Sun* on 16. Each starts quietly, adds percussion and faster bass lines, then swells as the boss portal opens. The full arrangement kicks in when the boss arrives on waves 5, 10, 15 and 20. It plays until the boss falls. Wave 21 brings back *Slipstream* with a fresh rival roll.

Your faction leads the melody. Relay flies with detuned synths, Foundry with low brass and the Outcasts with overdriven guitar. During boss fights the pilot and rival trade phrases every two bars. [Hear Relay face Foundry on wave 5](concepts/music/Starfighter-wave-5.mp3) with radio and combat effects in the mix. Music keeps playing while you choose upgrades. If the portal is opening, the buildup resumes in sync with the countdown after you choose. The pause menu still pauses the music. Wing Leader Challenge and Raider Hunt use shorter arrangements timed to the ace and Captain Vex.

| Difficulty | Effect |
|------------|--------|
| **Rift** | Standard spawn rate and enemy cap |
| **Surge** | ~1.4× spawn rate, +1 enemy cap |
| **Collapse** | ~1.8× spawn rate, +2 enemy cap |

**Arcade HUD** — The top left shows your score, kills, time and total scrap. In Rift Fight and Wing Leader Challenge, **Scrap** shows your total against the next upgrade target. **Next upgrade** tells you how much more you need. The gold bar tracks just the current draft. The top right shows [hull and boost](docs/arcade/top-corners.png). In Asteroids, bomber ammo appears there too. Equipment runs show ammo in the Bomb Bay slot. The gold tick marks the 100 boost needed to dodge or roll. The centre counts down to the next wave, then shows an incoming warning and health bar for each boss.

**Combat scoring**

In Rift Fight, endless survival and Wing Leader Challenge, each ship kill earns **100 points × your current multiplier**. A small gold multiplier appears beside the points where the ship went down. [**BLASTED! +100 ×5**](docs/arcade/kill-score.png) means 500 points before bonuses.

You start at **×1**. Each bonus raises the multiplier one level, up to **×5**, then pays at the new level. A hull hit drops it one level. Shields protect it, and it carries over between waves. Kills and combat points both earn [credits](#credits). Picking a card leaves your score unchanged.

- **Tailshot** earns 100 base points for a killing shot from behind.
- **Close Call** earns 150 for skimming a ship or asteroid and flying clear. Even a shielded collision spoils the pass.
- **Reversal** earns 250 for turning at least 120° within a second and destroying the ship that was chasing you within another 1.25 seconds.
- **Demolition** earns 400 for destroying at least three ships with one explosion. Each blast in a chain reaction counts separately.
- **Untouchable** earns 300 for finishing a wave without losing hull. Repairing damage during the wave won’t restore the bonus.
- **Execution** earns 1,000 for destroying a boss with a ram.
- **Multikill** earns 100 for each additional kill within two seconds of the previous kill. Pauses and card drafts freeze the clock.

For example, a Tailshot as your first kill earns 100 for the kill and 200 for the bonus, leaving you at **×2**. Bonuses can stack on one kill. Open [**Score breakdown**](docs/arcade/score-breakdown.png) from the pause menu or debrief to see how often you earned each award and how many points it contributed.

**[Wave events](docs/arcade/wave-events.png)** — Rift Fight rolls once per eligible non-boss wave, with a **15%** chance of an event. Each available event has an equal chance of being picked. The event name appears beside the usual countdown. When it ends, new arrivals stop. Rocks, wrecks, bombs and freighters already in flight stay active until destroyed or clear of the arena. These rules repeat every 20 waves in endless survival.

- **Asteroid Field** brings more rocks from different directions.
- **Meteor Storm** sends a stream of fast rocks in from a random edge. Larger meteors break into smaller ones, and their scrap keeps drifting in the direction they were travelling.
- **Salvage Rush** sends two freighters across the arena. Each drops 60 base scrap if destroyed. Once a freighter clears the far edge, it’s gone.
- **Graveyard** brings a slow drift of wreckage from one edge. Small red bombs fly between the wrecks and explode on impact. Shoot them from a safe distance to clear a path or set off a chain reaction.
- **Ace Patrol** joins the pool on waves 16–19, after the admiral. Three elite fighters take turns leading the attack while their wingmates flank you. Regular reinforcements resume if you destroy all three.

**Card draft** — The first draft costs 100 scrap. Each subsequent draft costs 10 more, so the first three open at **100, 210 and 330 total scrap**. If a pickup brings you to 120, the [draft screen](docs/arcade/scrap-draft.png) shows that you need 90 more to reach 210. The game pauses for four cards of the same rarity, from Common to Legendary, plus a separate Full Repair option. The [draft setting](#rift-fight-equipment-cards) determines whether the rightmost card offers equipment. Trade-off legendaries show a warning on the card. Choosing a card or Full Repair triggers a brief EMP pulse. Only the draft cost comes off the meter. Your total scrap stays intact, and any extra carries into the next draft.

**Squadrons after wave 10**

Watch the [portal warning](docs/arcade/squadron-warning.png) for the incoming ship count. A bomber or elite leads each regular [squadron](docs/arcade/late-squadron.png). The ships fly together for two seconds before breaking formation. Flankers drop half the usual scrap and repair value. During Asteroid Field, Meteor Storm and Graveyard, fighters arrive individually.

- **Waves 11–14** bring groups of 3–5.
- **Waves 16–19** bring groups of 4–6.

Only enemy bombers can drop bombs. Each carries two, except for the admirals’ bomber refits, which carry three.

**Boss waves**

| Main rival | Wave 10 captain and ship | Wave 15 admiral and ship | Wave 20 flagship |
|----------|--------------------------|--------------------------|------------------|
| Rebellion | Captain Iona Ward · *Iron Caravan* | Admiral Sol Keel · *Daybreak* | Last Light |
| Empire | Captain Sable Rusk · *Rivet Sickle* | Admiral Edda Holt · *Iron Edict* | Furnace |
| Outcasts | Captain Vex · *Jackdaw Ace* | Admiral Juno Ash · *Gilt Talon* | Rook Prime |

On **wave 5**, the rival faction sends its wing leader with two escorts. Foundry draws Elias Krail in Black Warrant or Gus Harker in Furnace Door. The Outcasts draw Mox in Loose Change or Ren Dace in Short Count. Relay draws Ian Bell in Dispatch or Nell Sayer in Lifeline. The leader has 120 HP. None of the three ships carries bombs, and there are no reinforcements. Once the 15-second timer runs out, defeating the leader lets you advance even if the escorts survive. Dispatch is the renamed Quick Draft and uses the same hull in ship selection and combat.

- **Dispatch** — Ian Bell lines up a pass, then flips and fires back down the same lane. The firing pass spends a limited boost reserve.
- **Lifeline** — Nell Sayer can spend boost to slide sideways after a close shot.

On **wave 10**, [the captain enters with four fighters](docs/arcade/wave-10-captains.mp4) in two pairs. The captain has 300 HP.

On **wave 15**, [the admiral leads six fighters through the portal](docs/arcade/wave-15-admirals.mp4). Three pairs trail the admiral’s 650 HP ship in a V. The fleet flies straight for 3.25 seconds before the fighters break away.

On both waves, the portal shows the leader’s callsign and escort count. Follow the gold callsign when the formation splits. The captain can call in one fighter every 10 seconds while fewer than two escorts remain. The admiral can call in a pair every 9 seconds if the pair would bring the escort count to four or fewer.

On **wave 20**, the 2,200 HP flagship arrives alone. It can call in three fighters every 8 seconds, with up to six escorts on screen. Watch the rival carrier in the background when you destroy the flagship. Its hull breaks apart and the wreckage drifts past as the next wave begins. If the same faction returns, it brings a fresh carrier.

[Watch the wave 20 victory and return to the hangar](docs/arcade/victory-return.mp4). The flagship breaks apart and your credits are banked immediately. The report flags new personal bests for score and survival time. It shows kills, uses and hull HP restored by each fitted item, including both components of a fusion. Collectors also show scrap recovered. Classic runs show combat highlights.

Press **Enter / controller A** or click to skip the flagship cinematic. The victory report waits for your choice. Use left or right and confirm, or click an option. Both choices keep the victory and the credits already banked.

- **Continue to Survival** starts a three-second recovery countdown, applies the flagship’s repair drop and recharges boost. Combat, equipment timers and the run clock stay paused until wave 21.
- **Return to hangar** ends the run at wave 20. Your ship lands intact in its equipped CosmoX design, even if you won with just one hull point left.

**Survival begins on wave 21** with a full 15 seconds. The bosses from waves 5, 10, 15 and 20 return at waves 25, 30, 35 and 40, then repeat every 20 waves. Enemy lasers, bombs and rams deal double damage at wave 21, quadruple damage at wave 41, and double again after every flagship. Later flagships start the next cycle directly. Your final wave and survival time update the same victory in Run History.

The [end-of-run screen](docs/arcade/run-equipment.png) shows equipment uses, kills and hull HP restored alongside your credits and build, even if you die before wave 20. Totals keep growing through survival. Fused items share one row. Items you replaced are listed under **Earlier in run** if they contributed. Run History records your final stats, upgrades, result and credits earned.

In Rift Fight and Wing Leader Challenge, enemy combat ships drop repair pickups. Salvage Rush freighters carry only scrap. Fighters, escorts and aces steer around predicted asteroid crossings and can shoot rocks ahead. Each laser bolt and blast can damage hull or shields. Ship and asteroid impacts have 0.16 seconds of protection against rapid recontacts. In Rift Fight, a large asteroid has a base impact of up to 110 HP. A single asteroid strike deals at most 95% of your maximum hull after modifiers and before shields.

### Classic Rift Fight

Select **Classic Rift Fight** at the Command Terminal for the early Arcade rules. Normal waves last 40 seconds. Asteroid fields are the only special event and last 28 seconds. Fighters arrive one at a time. The captain enters alone on wave 10 and the flagship on wave 20. The current hulls, controls, scoring, credits and survival cycles still apply. Classic runs carry a **Classic** label in Run History and share Rift Fight records.

### Crew Hall

On Open Deck, [follow the crew up the illuminated stairs](concepts/flight-deck/crew-hall/stairs.mp4) below the Command Terminal. Click the steps to enter the [Crew Hall](concepts/flight-deck/crew-hall/arcade.png). With a controller, move down from Command or right from the Shipyard and press **A**. On keyboard, select the stairs with **Tab** and press **Enter**. The camera glides back with your ship in view. Look for the same technicians coming through the opening on the right. Click the ship at the end of the corridor to return.

You can also enter with **RB** or by clicking the **Open Deck** heading. Press **LB** anywhere in the hall to return to the same ship and assigned flight. **H** works in both directions.

- **Left** opens the [jukebox](concepts/flight-deck/crew-hall/jukebox.png). Your record keeps playing as you explore the hall and walk back to the pad.
- **Right** opens the Boss Museum. Browse six commanders and switch between each pilot and their ship to see its signature technology.
- **Up** opens [Black Box](#black-box) to review recorded Arcade flights.

Select a station with the D-pad and confirm with **A**, or click its doorway. **B** backs out one level.

#### Jukebox

[Watch the 30-second walkthrough](concepts/music/Jukebox%20Mixer.mp4) or [listen to Jukebox Song](concepts/music/Jukebox%20Song.mp3), an original 96 BPM funk loop.

**Play a song.** Select a title in [Songs](concepts/flight-deck/crew-hall/jukebox.png) to play it. Select it again to pause. The bottom bar controls whatever is playing while you browse. Drag the timeline or select it and move left or right in five-second steps. The four Starfighter themes also have an original recording and three faction arrangements under **Version**. Defeat each museum commander's ship in Rift Fight to unlock their boss cut.

**Make a playlist.** Highlight a song and choose **Add to Playlist A** or **Add to Playlist B** beside the list. Open the playlist and select a track to play the list in order on repeat. You can also save favourites or choose a song as your hangar music.

**Now Playing.** The [left hangar screen](concepts/flight-deck/now-playing.png), opposite Personal Best, shows the current song and playback progress. It follows playlist changes and shows your saved mix names. On the [main menu](docs/main-menu-music.png), look for the cassette in the corner of the live preview.

**Mix four songs.** Open the [Mixer](concepts/flight-deck/crew-hall/jukebox-mixer.png) and [select a cassette](concepts/flight-deck/crew-hall/jukebox-tapes.png) to choose its song and instrument. Try Slipstream for melody, Rivet Line for bass, Afterburn for guitar and Jukebox Song for drums. Each slot has its own volume slider. **EQ & mute** opens the tone, mute, solo and reset controls. The mixer saves your choices separately from normal playback.

**Save a mix as a song.** Choose [Save mix](concepts/flight-deck/crew-hall/jukebox-name.png), enter a unique name of up to 24 characters with the keyboard or on-screen keys, then select **Save song**. The [new song](concepts/flight-deck/crew-hall/jukebox-saved.png) appears at the top of **Songs**. You can favourite it, add it to either playlist or set it as your hangar music. It keeps the four cassettes, levels, EQ and audible parts you saved, even if you change the mixer later.

The mixer uses 32-second arrangements of the five songs with individual instrument parts. They share a 120 BPM beat and chord progression so the parts stay together. Main Menu, In Flight and the boss cuts are stereo recordings available for listening and playlists.

#### Black Box

From Crew Hall, choose **Up** and press **A**. Use the D-pad or left stick to move the gold outline, **A** to select and **B** to go back. With a keyboard, use the arrows, **Enter** and **Esc**. Each control also accepts a mouse click.

**Review one flight.** The [replay controls](concepts/flight-deck/crew-hall/black-box-controls.png) start on Pause. Move right twice to **+5 s** and tap **A** to jump once, or hold it to keep skipping. The same works for **–5 s**. Select Speed to switch between 1× and quarter speed. Select Full flight to leave a clip. Move left or right on the timeline to seek, or drag it with the mouse. The arrows beside the flight number switch recordings.

- **Highlights** finds your longest multikill chain, lowest hull survived for at least two seconds, strongest one-second damage burst, first fusion, longest stretch without hull loss, each boss destroyed and final moments. Select a row to play it. A chain allows two seconds between consecutive kills. Burst damage includes logged overkill.
- **Impact** shows damage before and after defences, shield absorption, prior hull, boost and closing speed where recorded. Choose **Watch final moments** on the death summary to replay the last eight seconds at quarter speed. **B** returns to that summary. A red ring follows the attacker when its ID is known. The red line at a fatal collision shows the recorded incoming velocity.
- **Report** shows a movement heatmap, hull loss by source, boost time, time at full hull, healing and primary bolt accuracy. Hits count direct primary bolts that connect with ships or rocks. Times and paths are estimates between observations. Hover over a red ship on the replay map to inspect its name, ID, facing and hull.
- **Gear** shows uses, kills, kills per use, repairs and scrap. Fusion totals include contributions from their components. Older flights show only activity explicitly attributed to an item.
- **[Power](concepts/flight-deck/crew-hall/black-box-power.png)** charts damage per second in turquoise, kills per minute in gold and boss encounters in red. Move left once from Highlights to reach Power. Choose a marker or a 30-second interval and press **A** to watch it. Press **A** again on the same selection or **B** to see the chart. Hold up or down to browse intervals, move left or right to page through them, or point to a bar with the mouse. The panel shows upgrades, fusions and hull at the start of each wave. Short intervals under 15 seconds show totals only.

**When did the build take off?** Power also adds playable moments to Highlights when the recording supports them.

- **Breakout** marks the first minute outside boss fights when kills per minute go up by at least 50% and at least six in each 30-second half, while hull lost per kill stays level or falls across the minute. The starting pace comes from the first two full 30-second intervals without bosses, with at least one credited kill in each and four in total. This measure covers Rift Fight and Classic Rift.
- **DPS surge** marks a sustained damage jump against the preceding 30 seconds. The new interval must gain at least 50% and 2 DPS, and both halves must beat the previous average by at least 25%. The largest gain in the weaker half wins. Ship damage estimates HP removed, capped at each recorded target's remaining hull. Asteroids uses raw rock damage including overkill.
- Both markers show up to three choices made from 30 seconds before the interval through its first 10 seconds. Enemy numbers and boss health also affect output. Check the replay before attributing a jump to an upgrade.

Select **Export** to save a flight under `playtest-logs/exports/<run-name>/`. The folder includes events in `flight.csv`, the 24 × 14 grid in `heatmap.csv`, the Power timeline in `progression.csv` and a readable `report.txt`. When recorded, `picks.csv` lists the full upgrade history, `wave-entries.csv` gives starting hull by wave and `flight.frames.csv` contains sampled positions and headings. Exporting a flight with an older report preserves that folder and saves the additional analysis alongside it. Completed schema 4 and 5 recordings work without ship samples.

**Review your career.** Move down once from the playback buttons and press **A** on [Career](concepts/flight-deck/crew-hall/black-box-career.png). Move across the tabs to compare ships, final builds, equipment pairs, individual picks, fatal hits, attackers and [wave risk](concepts/flight-deck/crew-hall/black-box-waves.png). Hold up or down to browse long lists. Select a row with a replay to watch a representative flight, fatal hit or wave. **B** returns to the same comparison. Use the filters at the top for mode, difficulty and ship. **Order** changes how the rows are ranked.

- Career reads local Arcade event logs, including schema 3 flights that cannot be replayed. It skips incomplete, truncated, debug and zero-duration recordings. Early exits count towards flight time and activity. Only wins and losses enter win rates. A win followed by a survival death counts as one win and one fatal hit. Clearing 100 rocks counts as completing the Asteroids sprint.
- Builds group the equipment fitted at the first victory or at flight end, regardless of rank. Pairs count systems equipped together before that point. Undocumented loadouts stay unclassified. Rates with fewer than three results appear in gold. Late upgrades tend to occur in longer flights, so a high win rate alone cannot show which item made the difference.
- **[Recent form](concepts/flight-deck/crew-hall/black-box-form.png)** compares the latest ten wins or losses with all results under the same filters. Choose a row to replay that flight, or move right to **Review breakout** where available. A dash means the flight lacked enough comparable data. Ships, builds, pairs and picks also show how often eligible Rift flights broke out and the average wave when it happened. A final build can include choices made after the breakout.
- **Wave risk** compares deaths with clears plus deaths on each Rift wave. **Entry hull** averages the percentage of maximum hull at the start of the wave. Select a wave to compare deaths after arriving damaged with deaths after arriving at full hull. Missing measurements are left out of that comparison. Leaving mid-wave keeps earlier clears and leaves the last wave undecided. Hull loss averages all visits, including partial waves. Risk, hull loss and lowest entry hull rankings prioritise waves with at least five observations. Wing Leader and Asteroids have separate objectives and do not enter this chart.

Select **Export** in Career to save the filtered report and supporting CSVs in a new `playtest-logs/exports/career-…/` folder. When there are eligible flights, `breakouts.csv` compares opening pace, breakout time, nearby upgrades and the outcome of each one. It also includes eligible flights that never broke out. Everything stays local.

### Wing Leader Challenge

[Watch the terminal in action](concepts/flight-deck/terminal-browsing.mp4). The [right monitor](concepts/flight-deck/monitor-offer.png) shows the next ace as an offer when you land. Scroll over it to preview the other flights. Hover over **Launch Bay** to check which flight will launch.

Open the [Command Terminal](concepts/flight-deck/terminal-offer.png) to see the pilot, ship and a hint about their tactics. Select **Wing Leader** to assign that ace, then use **Launch Bay**. Retrying keeps the same target. Returning to the deck restores your regular flight and offers a different ace. If you switch to a ship allied with your target, you can choose whether to accept a new rival.

Start against squadrons from an opposing faction. After 30 seconds, that faction’s wave 5 ace arrives with two escorts. The ace has 360 HP, and any surviving patrols stay in the fight. Destroy the ace to win immediately. Normal upgrades restore 25% of your maximum hull, up to full hull. Full Repair remains a separate draft choice. Equipment cards and all three difficulty settings are available. The debrief and Run History record the challenge without advancing your Rift Fight wave record.

### Asteroids Mode

Clear 100 rocks as fast as you can, then keep flying for a high score. The run ends when your ship is destroyed. The HUD tracks the current tier, clears and time. The 100th clear locks your sprint time and saves a personal best for that difficulty immediately. The ship-selection screen and Run History show your best times. Fragments count when you destroy them.

Every 25 seconds, new rocks come more often and trend larger, faster and harder to break. Collision damage keeps rising at later tiers. Rocks bounce off each other, so a crowded field stays dangerous until you clear it. Reaching 100 clears earns a **SECTOR SECURED** bonus at the end of the run. There are no enemy ships or card drafts in this mode.

### Flight Deck

Browse the Rebellion rescue depot, Imperial foundry or [the Outcasts’ Breakers’ Yard](docs/arcade/outcast-deck.png). Drag a model to turn and tilt it. Press **R** to reset the view. All 14 playable ships have individual records. Use the D-pad or stick to browse on a controller and A to purchase. Arcade unlocks and campaign purchases are separate.

Press **X** on any playable ship to **View fusions**. Combining two compatible items during a run reveals that fusion across all 14 ships, including ships you haven't purchased. On a controller, use the D-pad or left stick to browse fusions vertically and change ships horizontally. Press **A** to replay the assembly, hold **Y** to see the original hull, and use the right stick to rotate it. **LB** resets the view and **B** returns to the deck.

| Tier | Ships | Cost |
|------|-------|------|
| Starter | Cinder Kestrel, Lifeline, Soot Moth, Shrike, Magpie | Free |
| Mid | Boiler Lance, Cinder Hauler, Jackdaw | 3,000 |
| Elite | Star Fighter, Dispatch, Black Draft, Rook | 6,000 |
| Boss | Rivet Sickle, Iron Caravan | 10,000 |

### CosmoX

Choose an owned ship on the Arcade deck and open the **left-hand workbench**. In CosmoX, use **LB / RB** to change tabs, the **D-pad** to browse and **A** to confirm. The right stick rotates the ship and the triggers zoom. Press **Y** to name the ship or **X** to save and equip a design. **My Designs** holds five slots per hull. A ship keeps its name when you change designs.

Preview colours and effects for free. Confirming a purchase spends Arcade credits once and unlocks the item across the fleet. Paid swatch palettes cost 800–3,000 CR, and engine exhausts, flight trails and victory effects cost 800–2,500 CR. The Precision Paint Kit costs 20,000 CR or unlocks at ten Rift victories. Save a design to take its paint, finish, markings and effects into 2.5D flight.

The Arcade save stores the balance, purchases, ship names and designs together. The game converts earlier shop purchases to corresponding CosmoX unlocks and saves the previously equipped combination as **Arcade original**. The standalone preview keeps its own designs and test credits.

### Run History

Review your last 10 runs for Rift Fight and Asteroids (separate tabs).

- **Rift** entries show ship, wave or challenge stage, score, peak multiplier, kills, total scrap, upgrades, result and credits earned. Older entries keep the scrap value saved at the time, which may be the final draft balance. Wing Leader Challenge has no effect on the Rift Fight high score.
- Select a Rift run and press **✕ on Vita**, **A on a controller** or **Enter**, or click **Bosses**. Each row shows how often you faced that ship, how many times you destroyed it and how often something else destroyed it. **You vs boss** compares your lifetime kills against that boss with its kills against you, including Wing Leader Challenge and endless survival. The fatal hit names what killed you, even if it was an escort, a stray bomb or a rock during a boss fight. Older runs without these records stay unchanged.
- **Asteroids** entries show ship, score, scrap, time, first 100 clear time, result and credits earned.

### Settings

**Master volume** and **Mute** affect the whole mix. **Music** controls the menu, flight and battle soundtracks. **Effects** controls weapons, engines, radio, draft sounds and menu clicks. Music and effects dip during a radio call. A shared peak limiter catches loud overlaps.

The [score player](src/core/score.cpp) streams the bundled [Starfighter tracks](assets/audio/starfighter). To regenerate them, run `python3 tools/score/bank.py` with NumPy, SoundFile 0.13 or later, FFmpeg and a C++17 compiler. Run `bash tests/run_music.sh` to decode every faction pairing and check the five-wave builds. Run `bash tests/run_audio_mix.sh` to check the sliders, mute, pauses and peak protection without opening the game.

**Ship style** cycles through **2.5D**, **Modern**, **Steampunk**, **Retro** and **Classic**. Use Left/Right or the D-pad on the Style row. The game saves your choice automatically. Desktop starts in 2.5D for new pilots and older Modern saves. Vita starts in Modern with 2.5D available to try.

In 2.5D, Arcade uses the Flight Deck models for pilots, enemies and flagships. Watch the wings bank, weapons recoil and equipment deploy as you fly. Asteroids have lit, rotating surfaces. The camera stays overhead and the Modern collision masks and gun positions still govern combat, including rolls and screen wrapping.

Scrap tumbles as it drifts. Look for a white cross on repair canisters and a gold frame around bomb refills. When one kill drops multiple rewards, they spread out slightly so you can identify each one. Repair drones orbit your ship and move in to weld the hull during a repair pulse.

Run `bash tests/run_arcade_models.sh` to check hull alignment, flight motion, equipment deployment, drone orbits and asteroid outlines. Add `--render` on a desktop with OpenGL to draw the fleet in a hidden window and check camera alignment, overlapping rewards and wrapping.

The four sprite styles keep their own hitboxes and laser mounts. In Modern and 2.5D, your squadron’s bombs have yellow cores and enemy bombs have red cores. A gold frame marks a refill. Modern and Steampunk share combat effects and flagship art. Flight stats stay the same across styles. Campaign uses Modern ships and bombs.

**Faction radio** uses the master and SFX volume controls. Music and effects dip during speech. In Arcade, Pip is on the Rebel flight deck and Voss is at Imperial Command. Outcasts relay the channel tracking their opponent through Breakers’ Yard. Both modes have voiced launch, low hull and victory calls. Your crew warns you about later bosses. The wave 10 captain and wave 15 admiral answer on enemy comms. Hull warnings trigger at 30% and reset after repairs reach 50%.

**Crew artwork** uses [shared 3D geometry](header/ui/crewArt.hpp) for the [hangar engineers](tools/hangar/hangarCrew.hpp), [campaign cast](header/ui/campaignCrew.hpp) and [radio roster](header/ui/flightCrew.hpp). Add new characters to those models. The game renders the portraits at startup and shares them across radio, missions and the Boss Museum. Keep character PNGs and hand-drawn fallback faces out of the game. Run `bash tests/run_radio.sh` to check for retired art and `bash tests/run_open_deck.sh` to verify the rendered portraits and their cleanup.

In Arcade and Wing Leader Challenge, each wave 5 pilot has a [radio portrait](concepts/crew-design/roster.png) and one opening greeting. A pilot you personally defeated on your last recorded Rift run returns looking for payback. If that pilot killed you, even with a shot that landed after you destroyed their ship, their rematch greeting takes priority. Kills by escorts and asteroids earn neither side credit. After eight seconds of active combat, the pilot can taunt you once. Portal and entry time don't count. Hull warnings and live maneuver calls from Ian and Nell take priority. A defeated pilot drops off the channel.

For wave 5, edit the [Relay calls](header/ui/relayCalls.def) or the [Foundry and Outcast calls](header/ui/captainCalls.def). Run `python concepts/radio/render_wings.py --model "$voice_design" --preview build/arcade-preview/wave-5` on Apple silicon with the local `mlx-community/Qwen3-TTS-12Hz-1.7B-VoiceDesign-4bit` model, `mlx-audio==0.6.13`, NumPy, SciPy, SoundFile and FFmpeg. Use `--voice Ian` to render one pilot. Each Relay pilot performs both calls together. Check the split and captions after changing a line. Omit `--model` to remix the cached takes without synthesising new speech.

For [taunts, rematches and revenge greetings](header/ui/wingCalls.def), keep the original dry takes in `build/arcade-preview/takes` and run `python concepts/radio/render_wings.py --responses --model "$base" --preview build/arcade-preview/wave-5` with the local `mlx-community/Qwen3-TTS-12Hz-1.7B-Base-4bit` model. Use `--responses revenge` to regenerate just the six payback lines. This uses each original performance as the voice reference and leaves the arrival and maneuver recordings intact.

For [Pip and Voss](header/ui/radioCalls.def), [Vex](header/ui/vexCalls.def) and later bosses, run `python concepts/radio/render_commands.py "$models" --cue Mine` in the Kokoro v1.0 environment with `$models` pointing to the directory containing `kokoro-v1.0.onnx` and `voices-v1.0.bin`. Use `--cue ArcadeCaptain` for wave 10, `--cue Admiral` for the wave 15 crew warnings, `--cue ArcadeAdmiral` for the three replies, or `--voice Vex` for his Arcade reply and [six Raider Hunt lines](concepts/radio/Captain-Vex.mp3). This renderer leaves the wave 5 voices alone. Run `bash tests/run_radio.sh` to check the clips and triggers, then rebuild. The game plays the bundled WAV files offline.

Adjust the direction pointer, master volume, effects, music and mute. Press **`** (grave) to toggle debug mode, which reveals dev-only options (spawn toggles, ship picker, enemy debug). Debug options are hidden in release builds (`STAR_RIFT_RELEASE=1 make build`).

## Credits

Runs shorter than 5 seconds earn nothing. From 5 seconds onwards, the minimum payout is 5 credits. Each reward rounds down separately.

**Rift Fight and Wing Leader Challenge** pay 2 credits per kill, 1 per 25 total scrap, 1 per 1,000 combat points, 1 per 2 seconds and 8 per wave or challenge stage. In this [example debrief](docs/arcade/scrap-debrief.png), 4,457 scrap earns **178 credits** from salvage, even if you take an upgrade just before losing your ship.

Defeating the flagship or wing leader adds 500 credits plus 25 per wave or stage. Rift Fight pays once at wave 20. During endless survival, your score and total scrap keep growing for Run History. The debrief shows the credits you earned at wave 20.

**Asteroids** pays 1 credit per 4 scrap and 1 per 2 seconds, plus 500 credits for clearing at least 100 asteroids.

## Save File

Progress is stored in **`starrift_save.txt`** in the project root (same directory you run `./game` from).

The save includes credits, unlocked ships, owned and equipped cosmetics, high scores, per-ship stats, the Rift Fight draft setting, audio settings, difficulty preference, **rift victory count**, **asteroids victory count**, and run history. Delete the file to reset all progress.

## Version History

- **v1.1** — Arcade X-Wing art, scalable 16:9 fullscreen, macOS gamepad mappings for the 8BitDo Ultimate 2C, brake fire and Brake Barrage, bombs, tougher boss encounters, and a pixel Death Star. Regular waves favour ship combat, while dedicated asteroid fields retain their spawn rates. Travel is slower and fresh asteroids spawn farther from the player. Retro and Classic draft decks have baked-in text, selection feedback, and dedicated Legendary audio. Development builds can log local playtest runs.

- **v1.0** — Initial release: Rift Fight with card draft, boss waves, Death Star finale, endless mode; Asteroids Mode with three victory paths; eight hangar upgrades; nine unlockable ships; three difficulty tiers; pause menu and run summary; persistent credits and run history.

## Quick File Links

| To find or change… | Open |
|---|---|
| Build and launch | [Makefile](Makefile) · [Build & Run](#build--run) |
| Game entry point and screen routing | [main.cpp](main.cpp) |
| Arcade and original X-Wing art | [Arcade sprite](texture/xWing.png) · [Classic sprite](texture/xWing-classic.png) · [Texture loading](src/core/textures.cpp) |
| Flight, ship stats and engine trails | [Player](src/gameplay/player.cpp) · [Ships](src/gameplay/ship.cpp) · [Engine exhaust](src/gameplay/engineExhaust.cpp) |
| Waves, enemies and asteroids | [Game loop](src/gameplay/game.cpp) · [Enemies](src/gameplay/enemies.cpp) · [Shared fighter AI](src/gameplay/fighterAI.cpp) · [Asteroids](src/gameplay/asteroids.cpp) |
| HUD and ship selection | [Overlay](src/ui/overlay.cpp) · [Ship selection](src/ui/shipSelection.cpp) |
| Cards, cosmetics and saves | [Card draft](src/meta/cardDraft.cpp) · [CosmoX](src/ui/cosmoXScreen.cpp) · [Save data](src/core/saveData.cpp) |
