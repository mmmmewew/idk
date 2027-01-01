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

std::string applyDeco(LevelEditorLayer* editor, Style const& s);
std::string removeDeco(LevelEditorLayer* editor);

void openMenu(LevelEditorLayer* editor);

}  // namespace deco
