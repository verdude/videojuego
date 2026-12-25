#pragma once

#include "commandrecognizer.hpp"
#include "move.hpp"

#include <map>
#include <string>
#include <vector>

class SpriteSheet;

struct Action
{
  CommandId command;
  MoveId target;
};

// Load once, then share the catalog and pattern definitions across fighters.
// The asset store owns the clips and must outlive the catalog.
class FighterDefinition
{
public:
  FighterDefinition(SpriteSheet& sheet,
                    const std::string& command_path,
                    const std::string& move_path);

  CommandRecognizer commands;
  std::vector<MoveDefinition> moves;
  std::map<std::string, MoveDefinition> reactions;
  MoveId neutral;
  MoveId walk;
  std::vector<Action> actions;

  MoveId move_id(const std::string& name) const;
  bool can_walk(const MoveState& state) const
  {
    return state.move == &moves[neutral] || state.move == &moves[walk];
  }
};
