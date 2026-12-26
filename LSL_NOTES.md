# Lone Star Legend — build notes

An original GBA homebrew western adventure, built on the Pocket Posse
skeleton (same crt0/linker/header-fixer, same Mode 0 tile engine, text
system, harness). Everything — code, critters, names, art — is original.

## What was built

- **ROM**: `lone-star-legend.gba` in the project root, **101,744 bytes**
  (header title `LONE STAR`, game code `LSLG`, checksum fixed by
  `tools/fixheader.py`). Build with `make CROSS=$HOME/workspace/tools/arm-gcc/bin/arm-none-eabi-`.
- **Story**: the Dust Bandit stole Starlight Town's Star Badge and
  scattered its 3 Star Shards across the Wild Flats. Recover them, face
  him at the old corral, bring the star home.
- **World**: one 40×30 tile map (`art/gen_world.py` → `art/map.h`):
  town west (sheriff's office, two houses, pond, corral, 2 NPCs —
  Sheriff Rye and Ma — and 2 readable signs), wild flats east (sand,
  scrub, cacti, rocks, dirt patches).
- **Player**: 3 hearts (half-heart damage steps), lasso on A (short
  range, facing direction, visible two-frame arc), A also talks/reads
  when facing an NPC or sign, B talks/reads too. Hurt = knockback +
  60 frames of invincibility flicker.
- **Enemies**: rogue tumbleweeds (drift/bounce, 1 HP) and wild critters
  (wander, chase inside 60px, 2 HP). Defeated enemies drop a heart
  pickup 40% of the time. Enemies reset when the player returns to town.
- **Boss**: after all 3 shards, the Dust Bandit (32×32, 8 HP) appears
  in the NE corral with a banner message. AI: 45-frame telegraph
  (shakes before charging), charge at the player's position, rest,
  repeat. Beating him shows the win screen — "THE STAR SHINES AGAIN!"
  plus a thanks line — then START returns to the title (the save keeps
  `boss_defeated`, so Continue free-roams a peaceful valley).
- **Death**: losing all hearts shows "THE DUST SETTLES OVER YOU..." and
  respawns the player in town with hearts refilled; shards are kept.
- **Pause**: START shows the pause panel with the shard counter (n/3)
  and the controls.
- **Save (SRAM)**: magic `LSL1`; bytes: [4] shard bitmask, [5] boss
  defeated flag, [6..7] player tile position, [8] checksum
  `(mask + boss + tx + ty) ^ 0xA5`. Autosaves on shard pickup and on
  boss victory. The loader validates magic + checksum and clamps the
  position; a corrupt save falls back to a fresh game (title shows
  PRESS START instead of the CONTINUE / NEW GAME menu).
- **Player page**: `index.html` — the Pocket Posse Game Boy shell
  adapted (same portrait stacked layout and landscape layout, same
  pinned classic controls A=x / B=z / Select=shift / Start=enter,
  `EJS_gameUrl = 'lone-star-legend.gba'`, unique
  `EJS_gameID = 'lone-star-legend-gb1'`, help text rewritten for this
  game). The help text links to
  `github.com/jadestaticbuilds/lone-star-legend`, the standard repo
  name for when the parent publishes it.

## Verification (scripted-only evidence)

Verified with the project's own libmgba headless harness
(`tools/harness`, scripted keys + frame dumps + memory dumps) — this is
scripted evidence from an emulator on this machine, not a substitute
for a verdict on real hardware or a phone. Screenshots are in
`shots/` (PNG conversions of the harness frame dumps).

| Check | Evidence |
|---|---|
| Title screen renders, PRESS START blinks | `shots/01_title.png` |
| Intro, 3 story pages | `shots/02_intro1.png`, `03_intro2.png` |
| Overworld: town, NPCs, wild, HUD hearts | `shots/04_world.png` |
| NPC dialogue (Ma) | `shots/06_dialogue.png` |
| Sign dialogue (gate sign) | `shots/27_sign.png` |
| Pause screen with shard counter 0/3 | `shots/07_pause.png` |
| Lasso swing visible; critter killed in 2 hits (hp 2→0, alive 0 in memory dump) | `shots/10_lasso_swing.png`, `11_critter_down.png` |
| Tumbleweed killed in 1 lasso hit (weed2 hp 1→0, alive 0 in dump; heart drop visible) | `shots/26_weed_kill.png` |
| Shard pickup: "GOT A STAR SHARD! 1/3" message, counter in memory, autosave written | `shots/12_shard_msg.png`; on-disk `.sav` read back: magic `LSL1`, mask bit set, position + checksum valid |
| Contact damage: HP 6→2 over repeated critter hits | harness dumps, script5 run |
| Death → respawn in town, HP refilled, shards kept (shards stayed 1, save untouched) | harness dumps, script10 run; `shots/29_respawn.png` |
| Save loading: crafted valid save → CONTINUE menu; corrupt-checksum save → fresh PRESS START title | `shots/14_title_menu.png`, `28_badsave_title.png` |
| Boss: spawn banner after 3rd shard | `shots/16_boss_msg.png` |
| Boss in corral, charge AI active | `shots/17_corral.png` |
| Boss fight: 8 lasso hits (hp 8→0 across per-round dumps), win screen, victory autosave (save boss flag = 1), START returns to title | `shots/21_win.png`, `22_back_to_title.png` |

## Bugs found by the harness and fixed during the build

1. Title bitmap had an unpainted black strip behind PRESS START
   (gradient stopped 10 rows early). Fixed in the generator.
2. Shard message used a stack buffer whose pointer outlived the
   function — first line rendered as garbage/blank. Made it static.
3. Shard counter wrote over the "/" in "1/3" (showed "013"). Index fix.
4. The boss corral gate was 1 tile wide; the player's 10px collision
   box could never pass it. Gate widened to 2 tiles (town corral too).
5. Random cacti could spawn inside the boss corral; combined with
   unchecked knockback, the boss got embedded in a cactus tile and his
   charges failed forever. Corral interior is now kept clear in the
   generator, and enemy knockback is collision-checked (slides along
   obstacles instead of embedding).

## Known issues / notes

- No sound — same as Pocket Posse v1; the GBA sound engine was out of
  scope for this build.
- The game is silent about which shard is which: the pause counter is
  the tracker, and found shards simply vanish from the map.
- Enemies respawn when the player re-enters town (by design); the boss
  does not respawn once spawned, and his HP resets to 8 if the player
  retreats to town mid-fight.
- The win screen returns to the title (chosen over free-roam); the
  save's boss flag makes Continue a peaceful free-roam afterwards.
- `index.html` was not browser-tested in this build (no live browser
  available to the builder); it is a near-verbatim copy of the verified
  Pocket Posse shell with only text/URL/id substitutions, which were
  grep-checked (zero remaining pocket-posse references).
