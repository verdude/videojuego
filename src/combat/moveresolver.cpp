#include "moveresolver.hpp"

#include <algorithm>

std::optional<MoveRequest>
MoveResolver::resolve(const FighterDefinition& fighter,
                      MoveState& current,
                      std::span<const CommandEvent> matches)
{
  // An ordered list of legal bindings gives the character author priority
  // control independently of the order of patterns in commands.json.
  if (fighter.can_walk(current)) {
    for (const auto& action : fighter.actions) {
      const auto found =
        std::ranges::find(matches, action.command, &CommandEvent::command);
      if (found != matches.end()) {
        return MoveRequest{ action.target, *found };
      }
    }
    return std::nullopt;
  }

  const auto& cancels = current.move->cancels;
  for (std::size_t i = 0; i < cancels.size(); ++i) {
    const auto& cancel = cancels[i];
    if (current.pending && current.pending->transition == i) {
      if (current.elapsed >= cancel.execute.end) {
        current.pending.reset();
      } else if (cancel.execute.contains(current.elapsed)) {
        const auto event = current.pending->event;
        current.pending.reset();
        return MoveRequest{ cancel.target, event };
      } else {
        return std::nullopt;
      }
    }

    if (!cancel.input.contains(current.elapsed)) {
      continue;
    }
    const auto found =
      std::ranges::find(matches, cancel.command, &CommandEvent::command);
    if (found == matches.end()) {
      continue;
    }
    if (cancel.execute.contains(current.elapsed)) {
      current.pending.reset();
      return MoveRequest{ cancel.target, *found };
    }
    current.pending = BufferedCancel{ i, *found };
    return std::nullopt;
  }
  return std::nullopt;
}

void
MoveResolver::retain_continuations(const FighterDefinition& fighter,
                                   const MoveState& current,
                                   RecognitionState& state)
{
  if (fighter.can_walk(current)) {
    return;
  }

  std::erase_if(state.partials, [&](const CommandProgress& progress) {
    if (current.pending &&
        fighter.commands.extends(progress.command,
                                 current.pending->event.command)) {
      return false;
    }
    return std::ranges::none_of(
      current.move->cancels, [&](const Transition& cancel) {
        return current.elapsed < cancel.input.end &&
               (progress.command == cancel.command ||
                fighter.commands.extends(progress.command, cancel.command));
      });
  });
}
