#pragma once
#include <Geode/Geode.hpp>
#include <string>
#include "planner.hpp"

namespace deco {

Style& currentStyle();
void saveStyle();

matjson::Value styleToJson(Style const& s);
// Applies only the valid parts of `patch`. Returns notes about anything rejected.
std::string patchStyle(Style& s, matjson::Value const& patch);

bool isDecorationID(int id);
std::string frameName(int id);

std::string applyDeco(LevelEditorLayer* editor, Style const& s);
std::string removeDeco(LevelEditorLayer* editor);

void openMenu(LevelEditorLayer* editor);
void openChat(LevelEditorLayer* editor);

}  // namespace deco
