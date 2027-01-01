#pragma once
#include <Geode/Geode.hpp>
#include <string>
#include "planner.hpp"

namespace deco {

Style& currentStyle();
void saveStyle();
// Switches to a preset, restoring any changes made to it earlier.
void loadPreset(std::string const& name);

matjson::Value styleToJson(Style const& s);
// Applies only the valid parts of `patch`. Returns notes about anything rejected.
std::string patchStyle(Style& s, matjson::Value const& patch);

bool isDecorationID(int id);
std::string frameName(int id);

Extras& currentExtras();
void saveExtras();

std::string applyDeco(LevelEditorLayer* editor, Style const& s);
// Writes the style's colors and textures to the level right away.
void applyColors(LevelEditorLayer* editor, Style const& s);
// Any color channel of the level (1-999, 1000 = background, 1001 = ground, ...).
Rgb levelColor(LevelEditorLayer* editor, int channel);
bool setLevelColor(LevelEditorLayer* editor, int channel, Rgb color);
// One line about the layout, so the AI can design for it.
std::string describeLevel(LevelEditorLayer* editor);
std::string removeDeco(LevelEditorLayer* editor);

void openMenu(LevelEditorLayer* editor);

}  // namespace deco
