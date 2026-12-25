#pragma once

#include "../animation/animationclip.hpp"
#include "command.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

using MoveId = std::size_t;

struct TickWindow
{
  Tick begin;
  Tick end;

  bool contains(Tick tick) const { return begin <= tick && tick < end; }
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
  std::uint32_t damage;
  Tick duration;
  bool auto_facing;
  std::vector<Transition> cancels;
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

  const AnimationFrame& frame() const;
  bool complete() const { return elapsed >= move->duration; }
  bool can_auto_facing() const { return move->auto_facing || complete(); }
};
