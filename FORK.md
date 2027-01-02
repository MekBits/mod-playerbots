# About this fork

This is the MekBits fork of [mod-playerbots](https://github.com/mod-playerbots/mod-playerbots).
The branch `mekbits` is the original module plus the changes below. Our server builds from it.

Use the original module if you do not need these changes. Report a problem to the original project
only if it also happens there. Like the original, this module needs the
[playerbots core](https://github.com/mod-playerbots/azerothcore-wotlk).

## What is different

### Crashes and the engine

| Change | Why | Upstream |
|---|---|---|
| Only a game master can use the bot command `cdebug` | A player could crash the server with it, and change the travel paths that all bots share | [#3204](https://github.com/mod-playerbots/mod-playerbots/pull/3204), merged after our base |
| An event stores the sender of a command as a GUID | The server read freed memory when the sender had logged out | [#3174](https://github.com/mod-playerbots/mod-playerbots/pull/3174), merged after our base |
| A strategy change keeps the chat commands that wait in the queue | The commands were lost | [#3172](https://github.com/mod-playerbots/mod-playerbots/pull/3172), open |
| Instance strategies also run in the reaction engine | They did not see follow, go, summon and flee | [#3162](https://github.com/mod-playerbots/mod-playerbots/pull/3162), merged after our base |
| Units are looked up again by GUID after a bot or player leaves | The server crashed | [#3185](https://github.com/mod-playerbots/mod-playerbots/pull/3185), merged after our base |
| The Naxxramas boss helpers keep the GUID of the boss | The server read freed memory in a new instance | [#3186](https://github.com/mod-playerbots/mod-playerbots/pull/3186), merged after our base |
| A lock protects the event cache of the random bots | Map threads read and filled it at the same time | Not sent |
| A race without facial hair rows gets facial hair 0 | The server crashed at startup with a custom race | [#3153](https://github.com/mod-playerbots/mod-playerbots/pull/3153), merged after our base as a wider change |
| `wait for attack time` refuses a number of more than two digits | A very long number crashed the server | Not sent |
| A subgroup range in `@group` stops at the last subgroup | A huge range filled the memory | Not sent |
| A bad action in a custom strategy line is skipped | A malformed `cs` line crashed the server | Not sent |

### Hooks for other modules

| Change | Why | Upstream |
|---|---|---|
| `src/Bot/BotRosterHooks.h`: a module can own the gear, level and login of chosen bots | Does nothing when no module sets it | Not sent, except that `do` gives its action the sender: [#3168](https://github.com/mod-playerbots/mod-playerbots/pull/3168), merged after our base |
| `src/Bot/AccountBotPrefsHooks.h`: a module can choose silent bots for an account | Does nothing when no module sets it | Not sent |

### Commands

| Change | Why | Upstream |
|---|---|---|
| Strategy `silent` (`nc +silent`) | Bots answer commands but say nothing on their own | [#3171](https://github.com/mod-playerbots/mod-playerbots/pull/3171), open |
| `Playerbots.SharedBotGuilds` | All players of the faction can log in the random bots of the listed guilds | [#2959](https://github.com/mod-playerbots/mod-playerbots/pull/2959), open |
| `Playerbots.MaintenanceAllowGroup` | A player in the group can run `maintenance` on a random bot with another master | Not sent |
| `ritual` | Bots summon the player with a meeting stone or Ritual of Summoning | [#3208](https://github.com/mod-playerbots/mod-playerbots/pull/3208), open |
| `teleport` uses the nearest portal and keeps the strategy | Bots stopped following | [#3164](https://github.com/mod-playerbots/mod-playerbots/pull/3164), open. Goober portals: [#3207](https://github.com/mod-playerbots/mod-playerbots/pull/3207), merged after our base |
| `lockpick` | A rogue bot opens the locked door or chest nearest to the player | [#3163](https://github.com/mod-playerbots/mod-playerbots/pull/3163), merged after our base |
| `tank attack` starts the attack | The tank did not walk to the target | [#3193](https://github.com/mod-playerbots/mod-playerbots/pull/3193), merged after our base |
| A tank keeps an ordered target that terrain hides | The tank walked back and forth | Not sent |
| `summon` makes a tank forget its ordered target | The tank walked back to it after the summon | Not sent |
| A bot that dies forgets your attack order | A revived bot went back to the target on its own and pulled it again | [#3188](https://github.com/mod-playerbots/mod-playerbots/pull/3188), merged after our base |
| `set behind` and `tank face` keep the distance | Each step brought the bot closer to the enemy | [#3194](https://github.com/mod-playerbots/mod-playerbots/pull/3194), merged after our base |
| `Playerbots.AggregateReplies` | With 1, the bots of a player join equal whispers into one system line ("39/39 bots: Following") with the names of the bots that did not give that answer. This covers the answers to a command in a group channel and the whispers that no command asked for ("Hello", the instance strategy line). A bot then reports an item that it equips or uses only when a player asked for it. Answers to a whispered command and the addon route (`#a`) do not change, except that a command whispered while the same bot's group round is still open (up to 3 s) can be joined into the line | Not sent |

### Gear and skills

| Change | Why | Upstream |
|---|---|---|
| `Playerbots.LevelAppropriateBags` | Bots get bags that fit their level | Not sent |
| A bot gets the new bag when its old bag is destroyed | The slot stayed empty | [#3205](https://github.com/mod-playerbots/mod-playerbots/pull/3205), open |
| `maintenance` gives the reagents of every class spell the bot knows | The list was fixed | [#3137](https://github.com/mod-playerbots/mod-playerbots/pull/3137), merged after our base |
| Spells taught by an item need the level and skill of the item | Bots had Cold Weather Flying too early | [#3169](https://github.com/mod-playerbots/mod-playerbots/pull/3169), merged after our base |
| A bot keeps the effects of its talents after `init` | A bear druid became a cat | [#3197](https://github.com/mod-playerbots/mod-playerbots/pull/3197), merged after our base |
| A druid with a cat spec deals damage before it has Cat Form | It was treated as a tank | [#3206](https://github.com/mod-playerbots/mod-playerbots/pull/3206), open |
| A bot does not try to equip an item it cannot use, and does not repeat an equip that the core refused | A Unique weapon in the bags skipped the skill check. The bot tried it about every 40 s and said "I don't have necessary skill" each time | Not sent |
| "Equipping" is said only when the bot wears the item. A bot does not change gear on its own in combat, during a cast, when stunned or when dead (ammo still goes on unless dead); it checks again when it can | The text came also when the core refused, together with the error | Not sent |
| One rule for the bag that a new bag replaces: an empty slot, else the smallest normal bag, never a quiver, soul bag or profession bag, never the bag that holds the new bag | The decision and the action looked at different slots, a quiver could be replaced, and a swap from inside the replaced bag was refused and repeated | Not sent |

### Classes

| Change | Why | Upstream |
|---|---|---|
| Warriors do not repeat Battle Shout under a stronger Blessing of Might | The shout was refused each time | [#2866](https://github.com/mod-playerbots/mod-playerbots/pull/2866), merged after our base, by brighton-chi |
| Shamans share totems and place Tremor Totem against fear | Shamans placed the same totems | [#3166](https://github.com/mod-playerbots/mod-playerbots/pull/3166), open. Four creatures of mod-individual-progression are only here |

### Battlegrounds

| Change | Why | Upstream |
|---|---|---|
| `Playerbots.BattlegroundBotsFollowMaster` | A player's own bots stay with the player | [#2994](https://github.com/mod-playerbots/mod-playerbots/pull/2994), open |
| A random bot follows on command, and no following bot rides off a cliff | It left to play the objective | Not sent |
| A following bot takes banners while its player stands still, and scores the flag when its master is there | It ignored them, or stayed at a banner while the player rode on | Not sent |
| Bots without the `bg` strategy also fill a real player's battleground | Places stayed empty | Not sent |

### Dungeons

| Change | Why | Upstream |
|---|---|---|
| Bots wait for the tank in trash fights and stay out of idle packs | They took the threat or pulled the next pack | Not sent |
| Strategy `vanilla-runout` | Bots leave Whirlwind and Detonation in Scarlet Monastery, Blackrock Spire and Dire Maul | Not sent |
| Strategy `blackrockspire` | The second tank keeps General Drakkisath | Not sent |

### Raids

| Change | Why | Upstream |
|---|---|---|
| Zul'Gurub: a stronger hold on Thekal and his zealots | It replaces upstream's rule for the three | Not sent |
| Zul'Gurub: Mandokir, Venoxis and Jin'do | Bots did not handle these mechanics | Not sent, except Mandokir's gaze: [#2996](https://github.com/mod-playerbots/mod-playerbots/pull/2996), merged after our base |
| Blackwing Lair: the Wyrmguards before Ebonroc | The player pulls and the bots take stations | [#3020](https://github.com/mod-playerbots/mod-playerbots/pull/3020), merged after our base |
| Blackwing Lair: a human tank may hold several Wyrmguards | The damage dealers waited for the 20 s limit | Not sent |
| Blackwing Lair: bots hide from Chromaggus' breaths | A breath hits everyone he can see | Not sent |
| Onyxia: bots attack the whelps in the level 60 air phase | mod-individual-progression uses another creature | Not sent |
| Ruins of Ahn'Qiraj: Kurinnaxx, Ayamiss, Moam and Ossirian | Bots did not handle these mechanics | Not sent |
| Temple of Ahn'Qiraj: Vek'lor's warlock tank casts while he is passive | Vek'lor went to another player after a teleport | Not sent |
| Temple of Ahn'Qiraj: damage dealers kill the Obsidian Nullifiers one at a time | They split their damage, and a Nullifier lived long enough to stun the raid. The boss exclusions of the original in the same function never ran and are removed | Not sent |
| Naxxramas 40: Razuvious, Gluth and Kel'Thuzad | The strategies did not know the 40-player difficulty of mod-individual-progression | Not sent |
| Naxxramas 40: the Four Horsemen | One tank per corner with a relief, and one Horseman at a time; nobody harms a Horseman that is not theirs to fight, so none is taken at the pull | Not sent |

"Merged after our base" means that upstream has the change, but not in the version this branch
starts from. The code of an open pull request can differ from the code here.

The settings are in `conf/playerbots.conf.dist`.

## Rules for changes

- A change goes into `mekbits` through a pull request, and it adds, changes or removes its row in
  the tables.
- New behaviour that can work on its own becomes a separate module, not a change here.
- A fix that is useful to everyone is also sent to the original project.
- Upstream is merged into `mekbits`, never rebased, because servers pin commits of this branch.
  Merge every pull request with a merge commit: a squash loses the link to upstream's history.
- When upstream merges one of our changes, take the upstream version and remove the row.

## Get the newest upstream version

```bash
git remote add upstream https://github.com/mod-playerbots/mod-playerbots.git
git fetch upstream
git switch -c sync/upstream mekbits
git merge upstream/master
git push origin sync/upstream
```

Then open a pull request into `mekbits` in this repository.
