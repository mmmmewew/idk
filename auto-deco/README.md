# Smart Auto Deco (Geode mod, GD 2.2091, Geode 6.2.1)

This is source code. It has to be built into a `.geode` file before the game can load it.

## Build with GitHub (no tools to install)
1. Make a new GitHub repository and upload everything in this folder, including `.github`.
2. Open the **Actions** tab and wait for "Build Geode Mod" to finish.
3. Download **Build Output**, unzip it, and put the `.geode` file in your Geode `mods` folder
   (in game: Geode button, then the mods folder button).
If the build fails, copy the red error lines into the chat.

## Build on your PC
Install the Geode CLI and SDK (https://docs.geode-sdk.org), then run `geode build` here.

## Use
1. Save a copy of your level first.
2. In the mod settings, set **Song BPM** so pulses land on the beat.
3. In the editor press **Deco**. Select objects first, or select nothing for the whole level.
4. Pick a style, set the switches, press **Apply Deco**.

## What Apply does
- **Block design**: panels, circuit, neon lines or textured rock, drawn as one continuous structure.
- **Outlines** that follow corners and slopes, a dark gap, inset lines, and glow with rounded corners.
- **Depth**: supports under floating platforms, dim towers behind blocks, and a background in three depths.
- **Backgrounds**: stars, city, hills, clouds, forest, synth, factory.
- **Details**: grass/snow/magma caps, plants, rocks, chains, lamps, clustered air deco, light behind hazards, orbs and portals.
- **Triggers**: parallax, drifting air deco, pulses on the beat, and a palette change every 70 blocks.
- Hides decorated layout blocks (invisible in playtest). Hazards are never hidden. **Remove** shows them again.
- Air deco and light haze are marked High Detail, so low detail mode turns them off.

Each category has its own group and editor layer: fill 0, outline 1, detail 2, glow 3, air 4, filling blocks 5,
near background 6, far background 7, triggers 8, middle background 9. Groups start at 9980 and editor layers at 90.
Group 9999 marks the mod's objects and 9998 marks hidden layout blocks. Colors use channels 900-917.

## Colors
**Colors** changes a style color and the level updates right away. You pick 10 colors; shades, haze and
depth colors are mixed from them. **Edit channel** changes any channel by number. The AI chat can do both
(offline: `channel 5 red`, `circuit blocks`, `forest background`, `no sections`).
Color triggers already in your level override channel colors during play.

## AI chat
Describe a level ("decorate my level like a haunted forest") and the AI designs the whole theme: colors, block
design, scenery, props and triggers, then places it. With an API key it designs anything you describe and knows
the size of your layout. Offline it knows 26 themes, including ocean, space, candy, desert, toxic, haunted,
winter, sunset, crystal cave, jungle, steampunk, cyberpunk, castle, sakura, royal, inferno and heaven, and can
recolor any of them ("red theme"). Palettes an AI makes are checked so blocks stay readable.

## Limits
- Orbs, pads, portals, hazards and gameplay triggers are never placed by the mod.
- Slopes turned by an angle other than 90 degrees are skipped.
- Without a selection, decoration objects that look like blocks count as filling blocks.
- Color changes can't be undone. Background and ground textures show after you save and reopen the level.
- Expect roughly 10 to 20 objects per block of level length.
