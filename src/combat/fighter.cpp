#include "fighter.hpp"

#include "moveresolver.hpp"

#include <algorithm>
#include <utility>

Fighter::Fighter(Vec2 position,
                 Facing direction,
                 std::shared_ptr<const FighterDefinition> who)
  : anchor(position)
  , facing(direction)
  , definition(std::move(who))
  , current_move{ &definition->moves[definition->neutral] }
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
Fighter::update(const InputController& controller, Tick tick)
{
  const auto matches =
    definition->commands.recognize(recognition, controller, facing, tick);
  const auto request =
    MoveResolver::resolve(*definition, current_move, matches);
  if (request) {
    current_move = { &definition->moves[request->target] };
    // A continuation must have advanced on the input that started this
    // action. For an early cancel this is the original input tick.
    std::erase_if(recognition.partials, [&](const auto& cursor) {
      return cursor.last_step_at != request->trigger.completedAt;
    });
  }

  if (!definition->can_walk(current_move)) {
    MoveResolver::retain_continuations(*definition, current_move, recognition);
    return;
  }

  const auto& held = controller.get_held();
  const int direction = static_cast<int>(held[Control::Right].down) -
                        static_cast<int>(held[Control::Left].down);
  const auto movement = direction ? definition->walk : definition->neutral;
  const auto* move = &definition->moves[movement];
  if (current_move.move != move) {
    current_move = { move };
  }
  anchor.x += direction;
}
