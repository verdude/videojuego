#pragma once

#include "fighterdefinition.hpp"

#include <optional>
#include <span>

struct MoveRequest
{
  MoveId target;
  CommandEvent trigger;
};

namespace MoveResolver {

// At most one action wins. The move owns the single buffered transition.
// Call even without new events so an early cancel can become executable.
std::optional<MoveRequest>
resolve(const FighterDefinition&, MoveState&, std::span<const CommandEvent>);

// Keep prefixes for open or upcoming cancels, including longer strings
// through a pending cancel. The fighter owns both pieces of runtime state.
void
retain_continuations(const FighterDefinition&,
                     const MoveState&,
                     RecognitionState&);

} // namespace MoveResolver
