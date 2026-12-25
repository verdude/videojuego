#include "fighter.hpp"

#include "moveresolver.hpp"

#include <algorithm>
#include <utility>

Fighter::Fighter(Vec2 anchor,
                 Facing direction,
                 std::shared_ptr<const FighterDefinition> who,
                 std::uint32_t health)
  : position{ anchor.x * subpixels, anchor.y * subpixels }
  , facing(direction)
  , definition(std::move(who))
  , current_move{ &definition->moves[definition->neutral] }
  , hp(health)
  , move_facing(direction)
{
}

void
Fighter::advance_move_time()
{
  ++current_move.elapsed;
  if (current_move.complete()) {
    if (definition->can_walk(current_move)) {
      current_move.elapsed = 0;
    } else {
      // A fresh neutral action cannot inherit a string from an old attack.
      current_move = { &definition->moves[definition->neutral] };
      recognition.partials.clear();
    }
  }
}

void
Fighter::update_facing(bool face_right)
{
  if (current_move.can_auto_facing()) {
    facing = face_right ? Facing::Right : Facing::Left;
  }
}

void
Fighter::update(std::span<const Input> edges, Tick tick)
{
  for (const auto& edge : edges) {
    held.update(edge.command, edge.change == InputChange::pressed, tick);
  }
  if (knockback_elapsed < knockback.ticks.end) {
    position.x += knockback.delta(knockback_elapsed++);
  }
  if (current_move.stun_ticks) {
    return;
  }
  const auto matches =
    definition->commands.recognize(recognition, held, edges, facing, tick);
  const auto request =
    MoveResolver::resolve(*definition, current_move, matches);
  if (request) {
    current_move = { &definition->moves[request->target] };
    move_facing = facing;
    // A continuation must have advanced on the input that started this
    // action. For an early cancel this is the original input tick.
    std::erase_if(recognition.partials, [&](const auto& cursor) {
      return cursor.last_step_at != request->trigger.completedAt;
    });
  }

  if (!definition->can_walk(current_move)) {
    for (const auto& segment : current_move.move->motion) {
      position.x += (move_facing == Facing::Right ? 1 : -1) *
                    segment.delta(current_move.elapsed);
    }
    MoveResolver::retain_continuations(*definition, current_move, recognition);
    return;
  }

  const int direction = static_cast<int>(held[Control::Right].down) -
                        static_cast<int>(held[Control::Left].down);
  const auto movement = direction ? definition->walk : definition->neutral;
  const auto* move = &definition->moves[movement];
  if (current_move.move != move) {
    current_move = { move };
  }
  position.x += direction * subpixels;
}

void
Fighter::take_hit(const HitEffect& hit, int direction)
{
  hp -= std::min(hp, hit.damage);
  current_move = { &definition->reactions.at(hit.reaction) };
  current_move.stun_ticks = hit.hitstun_ticks;
  recognition.partials.clear();
  knockback = { { 0, hit.pushback_ticks }, direction * hit.pushback_px };
  knockback_elapsed = 0;
}

Box
Fighter::world_box(Box local) const
{
  const int x = facing == Facing::Right ? local.x : -local.right();
  return { position.x + x * subpixels,
           position.y + local.y * subpixels,
           local.w * subpixels,
           local.h * subpixels };
}

std::span<const Box>
Fighter::pushboxes() const
{
  // Temporary grounded body until this frame has authored pushboxes.
  static constexpr Box fallback{ -12, -32, 24, 32 };
  const auto& boxes = frame().pushboxes;
  if (boxes.empty()) {
    return { &fallback, 1 };
  }
  return boxes;
}

std::span<const Box>
Fighter::active_boxes() const
{
  // The final sprite is held through recovery, but the active window ends.
  if (!current_move.move->on_hit ||
      current_move.move->animation->finished(current_move.elapsed)) {
    return {};
  }
  return frame().hitboxes;
}
