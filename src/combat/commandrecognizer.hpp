#pragma once

#include "../input/inputcontroller.hpp"
#include "command.hpp"

#include <optional>
#include <string>
#include <vector>

// One cursor for each live prefix. Several commands can share the same input,
// and a repeated prefix can have more than one possible start.
struct CommandProgress
{
  CommandId command;
  std::size_t next_step;
  Tick started_at;
  Tick last_step_at;
};

// Owned by one fighter. The definitions can be shared by both players.
struct RecognitionState
{
  std::vector<CommandProgress> partials;
  std::optional<Tick> last_tick;
  std::size_t generation = 0;
};

class CommandRecognizer
{
private:
  std::string config_path;
  std::vector<Command> commands;
  std::size_t generation = 0;
  bool has_holds = false;

public:
  explicit CommandRecognizer(const std::string& path)
    : config_path(path)
  {
  }

  void load();
  CommandId command_id(const std::string& name) const;
  bool extends(CommandId longer, CommandId prefix) const;

  // Advance once per simulation tick, including ticks without input. All
  // completions are candidates for one decision by the move resolver.
  std::vector<CommandEvent> recognize(RecognitionState&,
                                      const Held&,
                                      std::span<const Input>,
                                      Facing,
                                      Tick) const;

  std::vector<CommandEvent> recognize(RecognitionState& state,
                                      const InputController& controller,
                                      Facing facing,
                                      Tick tick) const
  {
    return recognize(
      state, controller.get_held(), controller.get_commands(), facing, tick);
  }
};
