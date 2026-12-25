#include "fightsimulation.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace {

bool
overlap(const Fighter& a,
        std::span<const Box> boxes_a,
        const Fighter& b,
        std::span<const Box> boxes_b)
{
  for (const auto& box_a : boxes_a) {
    const auto rect = a.world_box(box_a);
    for (const auto& box_b : boxes_b) {
      if (rect.overlaps(b.world_box(box_b))) {
        return true;
      }
    }
  }
  return false;
}

struct Limits
{
  int min;
  int max;
};

Limits
stage_limits(const Fighter& fighter, int width)
{
  Limits limits{ 0, width };
  const int x = fighter.position_subpx().x;
  for (auto box : fighter.pushboxes()) {
    const auto world = fighter.world_box(box);
    limits.min = std::max(limits.min, x - world.x);
    limits.max = std::min(limits.max, width + x - world.right());
  }
  if (limits.min > limits.max) {
    throw std::runtime_error("Pushboxes exceed stage width");
  }
  return limits;
}

int
minimum_gap(const Fighter& left, const Fighter& right)
{
  // Preserve starting order even if a lunge skips the other fighter entirely.
  int gap = 1;
  for (auto a : left.pushboxes()) {
    const auto l = left.world_box(a);
    for (auto b : right.pushboxes()) {
      const auto r = right.world_box(b);
      if (l.overlaps_y(r)) {
        gap = std::max(gap,
                       (l.right() - left.position_subpx().x) -
                         (r.x - right.position_subpx().x));
      }
    }
  }
  return gap;
}

} // namespace

FightSimulation::FightSimulation(Fighter first,
                                 Fighter second,
                                 int stage_width_px)
  : fighters{ std::move(first), std::move(second) }
  , width(stage_width_px * subpixels)
{
  for (std::size_t i = 0; i < fighters.size(); ++i) {
    const auto& defender = *fighters[1 - i].definition;
    for (const auto& move : fighters[i].definition->moves) {
      if (move.on_hit && !defender.reactions.contains(move.on_hit->reaction)) {
        throw std::runtime_error("Missing defender reaction " +
                                 move.on_hit->reaction);
      }
    }
  }
}

void
FightSimulation::separate(Fighter& left,
                          Fighter& right,
                          int start_left,
                          int start_right)
{
  const auto l = stage_limits(left, width);
  const auto r = stage_limits(right, width);
  const int gap = minimum_gap(left, right);
  auto& left_x = left.position.x;
  auto& right_x = right.position.x;
  left_x = std::clamp(left_x, l.min, l.max);
  right_x = std::clamp(right_x, r.min, r.max);
  const int excess = left_x + gap - right_x;
  if (excess <= 0) {
    return;
  }

  // First undo inward travel. Only walking transfers one third of the
  // blocked distance to an unopposed opponent. Split any pose expansion.
  const int from_left = std::max(0, left_x - start_left);
  const int from_right = std::max(0, start_right - right_x);
  const int inward = from_left + from_right;
  if (excess > inward) {
    const int expansion = excess - inward;
    left_x -= from_left + (expansion + static_cast<int>(tick % 2)) / 2;
  } else if (!from_right) {
    left_x -= excess - (left.walking() ? excess / 3 : 0);
  } else if (!from_left) {
    left_x -= right.walking() ? excess / 3 : 0;
  } else {
    left_x -=
      static_cast<int>(static_cast<std::int64_t>(excess) * from_left / inward);
  }

  // At a wall the remaining correction must come from the other fighter.
  const int lo = std::max(l.min, r.min - gap);
  const int hi = std::min(l.max, r.max - gap);
  if (lo > hi) {
    throw std::runtime_error("Fighters cannot fit on stage");
  }
  left_x = std::clamp(left_x, lo, hi);
  right_x = left_x + gap;
}

FightEvents
FightSimulation::step(std::span<const Input> first,
                      std::span<const Input> second)
{
  FightEvents events{ tick, {} };
  if (over()) {
    return events;
  }
  auto& a = fighters[0];
  auto& b = fighters[1];
  const int ax = a.position.x;
  const int bx = b.position.x;
  const bool a_left = ax < bx || (ax == bx && a.facing == Facing::Right);

  a.advance_move_time();
  b.advance_move_time();
  if (ax != bx) {
    a.update_facing(a_left);
    b.update_facing(!a_left);
  }
  a.update(first, tick);
  b.update(second, tick);
  auto& left = a_left ? a : b;
  auto& right = a_left ? b : a;
  separate(left, right, std::min(ax, bx), std::max(ax, bx));

  // Collect both results before changing either action. Pointers refer to
  // immutable definitions so a trade survives interruption of both moves.
  const auto hits_a = a.hitboxes();
  const auto hits_b = b.hitboxes();
  const bool fists = overlap(a, hits_a, b, hits_b);
  const bool hit_a = fists || overlap(b, hits_b, a, a.frame().hurtboxes);
  const bool hit_b = fists || overlap(a, hits_a, b, b.frame().hurtboxes);
  const auto& from_a = a.action().move->on_hit;
  const auto& from_b = b.action().move->on_hit;
  a.current_move.has_hit |= hit_b;
  b.current_move.has_hit |= hit_a;
  if (hit_a) {
    a.take_hit(*from_b, a_left ? -1 : 1);
  }
  if (hit_b) {
    b.take_hit(*from_a, a_left ? 1 : -1);
  }
  if (hit_a || hit_b) {
    // A wider reaction pose can require space immediately, even on KO.
    // Correct only the bodies. Never check strikes twice in one tick.
    separate(left, right, left.position.x, right.position.x);
  }
  events.hit = { hit_a, hit_b };
  ++tick;
  return events;
}
