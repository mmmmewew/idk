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
1. Build your layout with normal solid blocks. Save a copy of the level first.
2. In the editor press **Deco**. Select blocks first, or select nothing for the whole level.
3. Pick a style and press **Apply**.

- **Options**: turn each part of a style on or off, set deco amount, outline, air filler and background.
- **Colors**: tap any color to change it, then Apply. Each style remembers your changes.
- **Air filler**: small no-hitbox shapes floating in empty space.
- **Backgrounds**: stars, city, hills or clouds built from no-hitbox objects. The AI picks and colors
  them; it does not draw images. They don't scroll with parallax.
- **Objects**: put any decoration object into a style slot. Type IDs, search by sprite name,
  or select objects in the editor and press "Use selected objects".
- **AI chat**: works offline with short commands. For free-form chat add your own API key in
  the mod settings (API use is billed by the provider).
- **Remove deco** deletes only the objects in the marker group. This removal can't be undone.
- Background and ground textures show after you save and reopen the level.

## Limits
- Hazards, orbs, pads, portals and triggers are never auto placed.
- Slopes and half-size blocks are left undecorated.
- The mod uses color channels 900-906 and group 9999 by default.
