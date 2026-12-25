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

int
distance_px(const json& value, const std::string& name)
{
  if (!value.is_number_integer() ||
      value < std::numeric_limits<std::int16_t>::min() ||
      value > std::numeric_limits<std::int16_t>::max()) {
    throw std::runtime_error("Invalid pixel distance for " + name);
  }
  return value.get<int>();
}

MoveDefinition
read_move(SpriteSheet& sheet, const json& entry)
{
  const auto name = entry.at("name").get<std::string>();
  const auto tag = entry.at("animation").get<std::string>();
  const auto* clip = sheet.get_animation(tag);
  if (!clip || !clip->num_frames()) {
    throw std::runtime_error("Missing or empty animation " + tag + " for " +
                             name);
  }
  const auto duration = unsigned_value(entry.at("duration_ticks"), name);
  constexpr auto limit = std::numeric_limits<std::uint32_t>::max();
  if (!duration || duration > limit) {
    throw std::runtime_error("Invalid duration for " + name);
  }
  MoveDefinition move{ name,        clip,
                       duration,    entry.value("auto_facing", false),
                       {},          {},
                       std::nullopt };
  if (entry.contains("motion")) {
    if (!entry.at("motion").is_array()) {
      throw std::runtime_error("Expected motion array for " + name);
    }
    for (const auto& segment : entry.at("motion")) {
      const auto ticks = read_window(segment.at("ticks"), move);
      if (!move.motion.empty() && ticks.begin < move.motion.back().ticks.end) {
        throw std::runtime_error("Overlapping or unordered motion for " + name);
      }
      move.motion.push_back(
        { ticks, distance_px(segment.at("forward_px"), name) });
    }
  }
  if (entry.contains("damage") || entry.contains("on_hit")) {
    const auto damage = unsigned_value(entry.at("damage"), name);
    const auto& hit = entry.at("on_hit");
    const auto stun = unsigned_value(hit.at("hitstun_ticks"), name);
    const auto push = distance_px(hit.at("pushback_px"), name);
    const auto ticks = unsigned_value(hit.at("pushback_ticks"), name);
    if (damage > limit || !stun || stun > limit || push < 0 ||
        (push && !ticks) || ticks > limit) {
      throw std::runtime_error("Invalid hit effect for " + name);
    }
    move.on_hit = HitEffect{ static_cast<std::uint32_t>(damage),
                             hit.value("reaction", "standing"),
                             stun,
                             push,
                             ticks };
  }
  return move;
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

  // A reaction belongs to the defender. Its duration comes from the hit.
  auto add_reaction = [&](const std::string& kind, const std::string& tag) {
    const auto* clip = sheet.get_animation(tag);
    if (!clip || !clip->num_frames()) {
      throw std::runtime_error("Missing or empty reaction animation " + tag);
    }
    reactions.insert_or_assign(
      kind, MoveDefinition{ tag, clip, 0, false, {}, {}, std::nullopt });
  };
  add_reaction("standing", "hitstun");
  if (data.contains("reactions")) {
    if (!data.at("reactions").is_object()) {
      throw std::runtime_error(
        "Expected reaction type to animation mapping in " + move_path);
    }
    for (const auto& [kind, tag] : data.at("reactions").items()) {
      add_reaction(kind, tag.get<std::string>());
    }
  }

  // Register every move before resolving names so forward references work.
  for (const auto& entry : definitions) {
    auto name = entry.at("name").get<std::string>();
    if (name.empty() ||
        std::ranges::find(moves, name, &MoveDefinition::name) != moves.end()) {
      throw std::runtime_error("Empty or duplicate move name: " + name);
    }
    moves.push_back(read_move(sheet, entry));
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
