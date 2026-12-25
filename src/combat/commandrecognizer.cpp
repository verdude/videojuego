#include "commandrecognizer.hpp"

#include <algorithm>
#include <fstream>
#include <limits>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <tuple>
#include <unordered_set>

namespace {
using json = nlohmann::json;

std::optional<Tick>
tick_limit(const json& value, const char* key)
{
  if (!value.contains(key)) {
    return std::nullopt;
  }
  if (!value.at(key).is_number_unsigned()) {
    throw std::runtime_error(std::string(key) +
                             " must be a nonnegative integer");
  }
  return value.at(key).get<Tick>();
}

Step
read_step(const json& value)
{
  const auto& buttons = value.contains("buttons") ? value.at("buttons") : value;
  if (!buttons.is_object() || buttons.empty()) {
    throw std::runtime_error("Expected a nonempty set of button requirements");
  }
  Step step;
  for (const auto& [button, down] : buttons.items()) {
    step.update(button, down.get<bool>());
  }
  step.min_hold_ticks = tick_limit(value, "min_hold_ticks").value_or(0);
  if (step.min_hold_ticks &&
      std::ranges::find(step.state, Requirement::Down) == step.state.end()) {
    throw std::runtime_error("A hold step requires a down button");
  }
  return step;
}
} // namespace

void
CommandRecognizer::load()
{
  std::ifstream file(config_path);
  if (!file) {
    throw std::runtime_error("Failed to open command config " + config_path);
  }
  const auto data = json::parse(file);
  if (!data.is_array() || data.size() > std::numeric_limits<CommandId>::max()) {
    throw std::runtime_error("Invalid command list in " + config_path);
  }

  std::vector<Command> loaded;
  bool loaded_holds = false;
  std::unordered_set<std::string> names;
  for (const auto& entry : data) {
    Command command;
    command.name = entry.at("name").get<std::string>();
    if (command.name.empty() || !names.insert(command.name).second) {
      throw std::runtime_error("Empty or duplicate command name: " +
                               command.name);
    }
    const auto& steps = entry.at("steps");
    if (!steps.is_array() || steps.empty()) {
      throw std::runtime_error("Expected steps for " + command.name);
    }
    for (const auto& step : steps) {
      command.steps.push_back(read_step(step));
      loaded_holds |= command.steps.back().min_hold_ticks != 0;
    }
    command.max_gap_ticks = tick_limit(entry, "max_gap_ticks");
    command.max_total_ticks = tick_limit(entry, "max_total_ticks");
    loaded.push_back(std::move(command));
  }
  commands = std::move(loaded);
  has_holds = loaded_holds;
  ++generation;
}

CommandId
CommandRecognizer::command_id(const std::string& name) const
{
  const auto it = std::ranges::find(commands, name, &Command::name);
  if (it == commands.end()) {
    throw std::runtime_error("Unknown command: " + name);
  }
  return static_cast<CommandId>(it - commands.begin());
}

bool
CommandRecognizer::extends(CommandId longer, CommandId prefix) const
{
  const auto& steps = commands.at(longer).steps;
  const auto& first = commands.at(prefix).steps;
  return steps.size() > first.size() &&
         std::equal(first.begin(), first.end(), steps.begin());
}

std::vector<CommandEvent>
CommandRecognizer::recognize(RecognitionState& state,
                             const InputController& input,
                             Facing facing,
                             Tick tick) const
{
  if (state.generation != generation) {
    state = {};
    state.generation = generation;
  }
  if (state.last_tick && tick <= *state.last_tick) {
    throw std::logic_error(
      "Recognition requires one update per increasing tick");
  }
  state.last_tick = tick;
  const auto& held = input.get_held();
  const auto& edges = input.get_commands();
  std::vector<CommandEvent> matches;

  // Advance existing prefixes first. A new prefix cannot consume the same
  // occurrence twice. A step is evaluated using facing at its own tick.
  std::erase_if(state.partials, [&](const CommandProgress& cursor) {
    const auto& command = commands.at(cursor.command);
    return (command.max_gap_ticks &&
            tick - cursor.last_step_at > *command.max_gap_ticks) ||
           (command.max_total_ticks &&
            tick - cursor.started_at > *command.max_total_ticks);
  });
  if (edges.empty() && !has_holds) {
    return {};
  }

  auto kept = state.partials.begin();
  for (auto cursor : state.partials) {
    const auto& command = commands[cursor.command];
    const auto& next = command.steps.at(cursor.next_step);
    if (next.match(held, edges, facing, tick)) {
      cursor.last_step_at = tick;
      if (++cursor.next_step == command.steps.size()) {
        matches.push_back({ cursor.command, tick, cursor.started_at });
        continue;
      }
    } else if (std::ranges::any_of(edges, [&](const Input& edge) {
                 return edge.change == InputChange::pressed &&
                        !next.requires_press(edge.command, facing);
               })) {
      // A wrong press breaks the sequence and can start a new one below.
      // Releases between taps and individual presses of a chord are fine.
      continue;
    }
    *kept++ = cursor;
  }
  state.partials.erase(kept, state.partials.end());

  for (std::size_t i = 0; i < commands.size(); ++i) {
    const auto& command = commands[i];
    const auto id = static_cast<CommandId>(i);
    if (!command.steps.front().match(held, edges, facing, tick)) {
      continue;
    }
    if (command.steps.size() == 1) {
      matches.push_back({ id, tick, tick });
    } else {
      state.partials.push_back({ id, 1, tick, tick });
    }
  }

  // Equivalent prefixes have the same future. Keep the most recent start,
  // which gives the longest remaining timing window. Completed patterns reset.
  if (!matches.empty()) {
    std::erase_if(state.partials, [&](const CommandProgress& cursor) {
      return std::ranges::find(matches,
                               cursor.command,
                               &CommandEvent::command) != matches.end();
    });
  }
  if (state.partials.size() > 1) {
    std::ranges::sort(state.partials, [](const auto& a, const auto& b) {
      return std::tie(a.command, a.next_step, a.started_at) >
             std::tie(b.command, b.next_step, b.started_at);
    });
    const auto duplicates =
      std::ranges::unique(state.partials, [](const auto& a, const auto& b) {
        return a.command == b.command && a.next_step == b.next_step;
      });
    state.partials.erase(duplicates.begin(), duplicates.end());
  }
  return matches;
}
