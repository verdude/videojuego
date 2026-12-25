#pragma once

#include "../geometry/types.hpp"
#include "fighterdefinition.hpp"

#include <memory>

class Fighter
{
private:
  Vec2 anchor;
  Facing facing;
  std::shared_ptr<const FighterDefinition> definition;
  MoveState current_move;
  RecognitionState recognition;

public:
  Fighter(Vec2 position, Facing, std::shared_ptr<const FighterDefinition>);

  // Advance both fighters before turning either one or interpreting inputs.
  void advance_move_time();
  void update_facing(bool face_right);
  void update(const InputController&, Tick);

  Facing get_facing() const { return facing; }
  const MoveState& action() const { return current_move; }
  const AnimationFrame& frame() const { return current_move.frame(); }
  const Vec2& get_anchor() const { return anchor; }
};
