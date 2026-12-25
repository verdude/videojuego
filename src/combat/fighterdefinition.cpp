#include "fighterdefinition.hpp"

#include "../animation/spritesheet.hpp"

#include <algorithm>
#include <fstream>
#include <limits>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace {

Tick
unsigned_value(const json& value, const std::string& field)
{
  if (!value.is_number_unsigned()) {
    throw std::runtime_error("Expected a nonnegative integer for " + field);
  }
  return value.get<Tick>();
}

TickWindow
read_window(const json& value, const MoveDefinition& move)
{
  if (!value.is_array() || value.size() != 2) {
    throw std::runtime_error("Expected [begin, end) window for " + move.name);
  }
  const TickWindow window{ unsigned_value(value[0], move.name),
                           unsigned_value(value[1], move.name) };
  if (window.begin >= window.end || window.end > move.duration) {
    throw std::runtime_error("Window outside move " + move.name);
  }
  return window;
}

} // namespace

MoveId
FighterDefinition::move_id(const std::string& name) const
{
  const auto it = std::ranges::find(moves, name, &MoveDefinition::name);
  if (it == moves.end()) {
    throw std::runtime_error("Unknown move: " + name);
  }
  return static_cast<MoveId>(it - moves.begin());
}

FighterDefinition::FighterDefinition(SpriteSheet& sheet,
                                     const std::string& command_path,
                                     const std::string& move_path)
  : commands(command_path)
{
  commands.load();
  std::ifstream file(move_path);
  if (!file) {
    throw std::runtime_error("Failed to open move config " + move_path);
  }
  const auto data = json::parse(file);
  const auto& definitions = data.at("moves");
  if (!definitions.is_array() || !data.at("actions").is_array()) {
    throw std::runtime_error("Expected moves and actions arrays in " +
                             move_path);
  }

  // Register every move before resolving names so forward references work.
  for (const auto& entry : definitions) {
    auto name = entry.at("name").get<std::string>();
    if (name.empty() ||
        std::ranges::find(moves, name, &MoveDefinition::name) != moves.end()) {
      throw std::runtime_error("Empty or duplicate move name: " + name);
    }
    auto tag = entry.at("animation").get<std::string>();
    const auto* clip = sheet.get_animation(tag);
    if (!clip || clip->num_frames() == 0) {
      throw std::runtime_error("Missing or empty animation " + tag + " for " +
                               name);
    }
    for (std::size_t i = 0; i < clip->num_frames(); ++i) {
      if (clip->frame(i).duration <= 0) {
        throw std::runtime_error("Nonpositive frame duration in " + tag);
      }
    }
    const auto duration = unsigned_value(entry.at("duration_ticks"), name);
    const auto damage =
      entry.contains("damage") ? unsigned_value(entry.at("damage"), name) : 0;
    if (!duration || duration > std::numeric_limits<Tick>::max() / 1000 ||
        damage > std::numeric_limits<std::uint32_t>::max()) {
      throw std::runtime_error("Invalid duration or damage for " + name);
    }
    moves.push_back({ name,
                      clip,
                      static_cast<std::uint32_t>(damage),
                      duration,
                      entry.value("auto_facing", false),
                      {} });
  }

  neutral = move_id(data.at("neutral"));
  walk = move_id(data.at("walk"));
  for (const auto& action : data.at("actions")) {
    actions.push_back({ commands.command_id(action.at("command")),
                        move_id(action.at("target")) });
  }

  for (std::size_t i = 0; i < moves.size(); ++i) {
    const auto& entry = definitions.at(i);
    if (!entry.contains("cancels")) {
      continue;
    }
    auto& move = moves[i];
    if (!entry.at("cancels").is_array() || i == neutral || i == walk) {
      throw std::runtime_error("Invalid cancel list for " + move.name);
    }
    for (const auto& cancel : entry.at("cancels")) {
      const auto input = read_window(cancel.at("input"), move);
      const auto execute = read_window(cancel.at("execute"), move);
      if (input.end > execute.end) {
        throw std::runtime_error("Input outlasts cancel window for " +
                                 move.name);
      }
      move.cancels.push_back({ commands.command_id(cancel.at("command")),
                               move_id(cancel.at("target")),
                               input,
                               execute });
    }
  }
}
