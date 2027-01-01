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
2. In the editor press **Deco**. Select objects first, or select nothing for the whole level.
3. Pick a style, set the switches, press **Apply Deco**.

## What Apply does
- Writes the style's colors to the level immediately (colors can't be undone).
- Decorates blocks, slopes, half blocks and no-hitbox filling blocks.
- Puts a glow behind spikes, saws, orbs, pads and portals. Hazards are never hidden.
- Marks decorated layout blocks as hidden (invisible in playtest). **Remove** shows them again.
- Adds move triggers (background parallax) and pulse triggers (glow and accent colors).
- Gives each category its own group and editor layer, and sets Z layers and Z order.

| Offset | Category |
|---|---|
| 0 | fill |
| 1 | outline |
| 2 | detail |
| 3 | glow |
| 4 | air filler |
| 5 | filling blocks |
| 6 | near background |
| 7 | far background |
| 8 | triggers |

Groups start at 9980 and editor layers at 90 (change in mod settings). Colors use channels 900-906.
Group 9999 marks the mod's objects and 9998 marks hidden layout blocks.

## Colors
**Colors** changes a style color and the level updates right away. **Edit channel** changes any
color channel by number. The AI chat can do both (offline: `channel 5 red`).
Color triggers already in your level override channel colors during play.

## Limits
- Orbs, pads, portals, hazards and gameplay triggers are never placed by the mod.
- Slopes turned by an angle other than 90 degrees are skipped.
- Without a selection, decoration objects that look like blocks count as filling blocks.
- Background and ground textures show after you save and reopen the level.
