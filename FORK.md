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
| A lock protects the event cache of the random bots | Map threads read and filled it at the same time | [#3224](https://github.com/mod-playerbots/mod-playerbots/pull/3224), open |
| `wait for attack time` refuses a number of more than two digits | A very long number crashed the server | [#3241](https://github.com/mod-playerbots/mod-playerbots/pull/3241), open |
| A subgroup range in `@group` stops at the last subgroup | A huge range filled the memory | [#3242](https://github.com/mod-playerbots/mod-playerbots/pull/3242), open |
| A bad action in a custom strategy line is skipped | A malformed `cs` line crashed the server | [#3243](https://github.com/mod-playerbots/mod-playerbots/pull/3243), open |

### Hooks for other modules

| Change | Why | Upstream |
|---|---|---|
| `src/Bot/BotRosterHooks.h`: a module can own the gear, level and login of chosen bots | Does nothing when no module sets it | Not sent |
| `src/Bot/AccountBotPrefsHooks.h`: a module can choose silent bots for an account | Does nothing when no module sets it | Not sent |

### Commands

| Change | Why | Upstream |
|---|---|---|
| `silent on`, `silent off` and `silent ?`, with `Playerbots.SilentByDefault` | Bots answer commands but say nothing on their own. The choice is saved for each bot | [#3171](https://github.com/mod-playerbots/mod-playerbots/pull/3171), open |
| `Playerbots.SharedBotGuilds` | All players of the faction can log in the random bots of the listed guilds | [#2959](https://github.com/mod-playerbots/mod-playerbots/pull/2959), open |
| `Playerbots.MaintenanceAllowGroup` | A player in the group can run `maintenance` on a random bot with another master | Not sent |
| `ritual` | Bots summon the player with a meeting stone or Ritual of Summoning | [#3208](https://github.com/mod-playerbots/mod-playerbots/pull/3208), open |
| A tank keeps an ordered target that terrain hides | The tank walked back and forth | Not sent |
| `summon` makes a tank forget its ordered target | The tank walked back to it after the summon | Not sent |

### Gear and skills

| Change | Why | Upstream |
|---|---|---|
| `Playerbots.LevelAppropriateBags` | Bots get bags that fit their level | Not sent |

### Classes

| Change | Why | Upstream |
|---|---|---|
| Four creatures of mod-individual-progression count as fear casters for Tremor Totem | The list of the original does not know them | Not sent |

### Battlegrounds

| Change | Why | Upstream |
|---|---|---|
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
| Zul'Gurub: Venoxis and Jin'do | Bots did not handle these mechanics | Not sent |
| Blackwing Lair: a human tank may hold several Wyrmguards | The damage dealers waited for the 20 s limit | Not sent |
| Blackwing Lair: bots hide from Chromaggus' breaths | A breath hits everyone he can see | Not sent |
| Ruins of Ahn'Qiraj: Kurinnaxx, Ayamiss, Moam and Ossirian | Bots did not handle these mechanics | Not sent |
| Temple of Ahn'Qiraj: Vek'lor's warlock tank casts while he is passive | Vek'lor went to another player after a teleport | Not sent |
| Temple of Ahn'Qiraj: damage dealers kill the Obsidian Nullifiers one at a time | They split their damage, and a Nullifier lived long enough to stun the raid. The boss exclusions of the original in the same function never ran and are removed | Not sent |
| Naxxramas 40: Razuvious, Gluth and Kel'Thuzad | The strategies did not know the 40-player difficulty of mod-individual-progression | Not sent |
| Naxxramas 40: the Four Horsemen | One tank per corner with a relief, and one Horseman at a time; nobody harms a Horseman that is not theirs to fight, so none is taken at the pull | Not sent |
| Naxxramas 40: Thaddius | Half of the bots wait on the other platform before the pull, and each side fights the pet of its platform; at a Polarity Shift ranged bots stand with the melee of their side. The whole raid fought on one platform, and the other pet's Tesla coil killed it | Not sent |
| Naxxramas 40: Sapphiron | In an air phase the bots stand more than 10 yd apart until the last Icebolt and then hide behind the player frozen in the nearest ice block; on the ground, melee keep out of his Cleave. The raid stood beside the blocks and in one heap | Not sent |
| Kel'Thuzad: the ranged spread over four rings | From the 17th ranged on, bots stood inside each other's Mana Detonation | [#3223](https://github.com/mod-playerbots/mod-playerbots/pull/3223), open |

The code of an open pull request can differ from the code here.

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
