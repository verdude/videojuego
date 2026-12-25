#pragma once

#include "../geometry/types.hpp"
#include "fighterdefinition.hpp"

#include <memory>
#include <span>

class Fighter
{
private:
  friend class FightSimulation;
  Vec2 position; // Subpixels, including fractional walk pressure.
  Facing facing;
  std::shared_ptr<const FighterDefinition> definition;
  MoveState current_move;
  RecognitionState recognition;
  Held held;
  std::uint32_t hp;
  Motion knockback{};
  Tick knockback_elapsed = 0;
  Facing move_facing;

  void take_hit(const HitEffect&, int direction);

public:
  Fighter(Vec2 anchor,
          Facing,
          std::shared_ptr<const FighterDefinition>,
          std::uint32_t health = 100);

  // Advance both fighters before turning either one or interpreting inputs.
  void advance_move_time();
  void update_facing(bool face_right);
  void update(std::span<const Input>, Tick);

  Facing get_facing() const { return facing; }
  const MoveState& action() const { return current_move; }
  const AnimationFrame& frame() const { return current_move.frame(); }
  Vec2 get_anchor() const
  {
    return { position.x / subpixels, position.y / subpixels };
  }
  Vec2 position_subpx() const { return position; }
  std::uint32_t health() const { return hp; }
  bool walking() const
  {
    return current_move.move == &definition->moves[definition->walk];
  }
  Tick stun_remaining() const
  {
    return current_move.stun_ticks
             ? current_move.stun_ticks - current_move.elapsed
             : 0;
  }

  Box world_box(Box local) const;
  std::span<const Box> pushboxes() const;
  std::span<const Box> active_boxes() const;
  std::span<const Box> hitboxes() const
  {
    return current_move.has_hit ? std::span<const Box>{} : active_boxes();
  }
};
