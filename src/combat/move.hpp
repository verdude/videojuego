#pragma once

#include "../animation/animationclip.hpp"
#include "command.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

using MoveId = std::size_t;

// Exact thirds for walking pressure and eighths for attack movement.
inline constexpr int subpixels = 24;

struct TickWindow
{
  Tick begin;
  Tick end;

  bool contains(Tick tick) const { return begin <= tick && tick < end; }
};

struct Motion
{
  TickWindow ticks;
  int distance_px;

  int delta(Tick elapsed) const;
};

struct HitEffect
{
  std::uint32_t damage;
  std::string reaction;
  Tick hitstun_ticks;
  int pushback_px;
  Tick pushback_ticks;
};

// Bindings are ordered by priority in the move file. Input can open before
// execution, allowing a completed command to wait inside this move.
struct Transition
{
  CommandId command;
  MoveId target;
  TickWindow input;
  TickWindow execute;
};

struct MoveDefinition
{
  std::string name;
  const AnimationClip* animation;
  Tick duration;
  bool auto_facing;
  std::vector<Transition> cancels;
  std::vector<Motion> motion;
  std::optional<HitEffect> on_hit;
};

struct BufferedCancel
{
  std::size_t transition;
  CommandEvent event;
};

// Replacing a MoveState also discards its pending cancel, even when the next
// move uses the very same definition.
struct MoveState
{
  const MoveDefinition* move;
  Tick elapsed = 0;
  std::optional<BufferedCancel> pending = std::nullopt;
  bool has_hit = false;
  Tick stun_ticks = 0;

  const AnimationFrame& frame() const;
  // Contact is tick zero. The following stun_ticks updates are locked.
  bool complete() const
  {
    return stun_ticks ? elapsed > stun_ticks : elapsed >= move->duration;
  }
  bool can_auto_facing() const { return move->auto_facing || complete(); }
};
