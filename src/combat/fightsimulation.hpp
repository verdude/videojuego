#pragma once

#include "fighter.hpp"

#include <array>
#include <span>

struct FightEvents
{
  Tick tick;
  std::array<bool, 2> hit; // Indexed by victim.
  bool operator==(const FightEvents&) const = default;
};

// Copy the simulation to snapshot a round. Only immutable definitions and
// clips are shared. Replay needs the same per-tick button changes, no SDL.
class FightSimulation
{
  std::array<Fighter, 2> fighters;
  Tick tick = 0;
  int width;

  void separate(Fighter& left, Fighter& right, int start_left, int start_right);

public:
  FightSimulation(Fighter first, Fighter second, int stage_width_px);
  FightEvents step(std::span<const Input> first = {},
                   std::span<const Input> second = {});
  const Fighter& fighter(std::size_t index) const { return fighters.at(index); }
  Tick next_tick() const { return tick; }
  bool over() const { return !fighters[0].health() || !fighters[1].health(); }
};
