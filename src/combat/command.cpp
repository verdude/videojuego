#include "command.hpp"

#include <algorithm>
#include <stdexcept>

CommandControl
command_control_from_string(const std::string& control)
{
  if (control == "back") {
    return CommandControl::Back;
  } else if (control == "forward") {
    return CommandControl::Forward;
  } else if (control == "up") {
    return CommandControl::Up;
  } else if (control == "down") {
    return CommandControl::Down;
  } else if (control == "one") {
    return CommandControl::One;
  } else if (control == "two") {
    return CommandControl::Two;
  } else if (control == "three") {
    return CommandControl::Three;
  } else if (control == "four") {
    return CommandControl::Four;
  }
  return CommandControl::Count;
}

void
Step::update(const std::string& control, bool down)
{
  const CommandControl id = command_control_from_string(control);
  if (id >= CommandControl::Count) {
    throw std::runtime_error("Invalid control: " + control);
  }
  state[static_cast<size_t>(id)] = down ? Requirement::Down : Requirement::Up;
}

Control
resolve_control(CommandControl c, Facing f)
{
  switch (c) {
    case CommandControl::Back:
      return f == Facing::Left ? Control::Right : Control::Left;
    case CommandControl::Forward:
      return f == Facing::Right ? Control::Right : Control::Left;
    case CommandControl::Up:
      return Control::Up;
    case CommandControl::Down:
      return Control::Down;
    case CommandControl::One:
      return Control::One;
    case CommandControl::Two:
      return Control::Two;
    case CommandControl::Three:
      return Control::Three;
    case CommandControl::Four:
      return Control::Four;
    case CommandControl::Count:
    default:
      throw std::runtime_error(
        "Unhandled Control value: " + std::to_string(static_cast<int>(c)) +
        ", Facing value: " + std::to_string(static_cast<int>(f)) + ".");
  }
}

bool
Step::requires_press(Control button, Facing facing) const
{
  for (std::size_t i = 0; i < state.size(); ++i) {
    if (state[i] == Requirement::Down &&
        resolve_control(CommandControl(i), facing) == button) {
      return true;
    }
  }
  return false;
}

bool
Step::match(const Held& held,
            std::span<const Input> edges,
            Facing facing,
            Tick tick) const
{
  Tick last_press = 0;
  bool needs_press = false;
  bool pressed = false;
  bool released = false;
  for (std::size_t i = 0; i < state.size(); ++i) {
    if (state[i] == Requirement::Any) {
      continue;
    }
    const Control ctrl = resolve_control(CommandControl(i), facing);
    const bool down = state[i] == Requirement::Down;
    if (held[ctrl].down != down) {
      return false;
    }
    if (down) {
      needs_press = true;
      last_press = std::max(last_press, held[ctrl].tick);
    }
    for (const auto& edge : edges) {
      if (edge.command == ctrl && edge.tick == tick) {
        pressed |= down && edge.change == InputChange::pressed;
        released |= !down && edge.change == InputChange::released;
      }
    }
  }

  if (min_hold_ticks != 0) {
    return tick >= last_press && tick - last_press == min_hold_ticks;
  }
  // Up constraints on an attack are guards. Releasing an excluded button
  // while holding the attack must not generate a second attack.
  return needs_press ? pressed : released;
}
