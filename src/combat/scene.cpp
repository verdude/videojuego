#include "scene.hpp"

#include "../geometry/types.hpp"
#include "../input/input.hpp"
#include "../input/keyboardcontroller.hpp"
#include "fighter.hpp"

#include <SDL3/SDL_scancode.h>
#include <map>
#include <string>

namespace fight_scene_detail {

std::map<Control, SDL_Scancode>
buildPlayerKeymap()
{
  std::map<Control, SDL_Scancode> playerKeymap{};
  playerKeymap[Control::Left] = SDL_SCANCODE_A;
  playerKeymap[Control::Right] = SDL_SCANCODE_D;
  playerKeymap[Control::Up] = SDL_SCANCODE_W;
  playerKeymap[Control::Down] = SDL_SCANCODE_S;
  playerKeymap[Control::One] = SDL_SCANCODE_J;
  playerKeymap[Control::Two] = SDL_SCANCODE_K;
  playerKeymap[Control::Three] = SDL_SCANCODE_U;
  playerKeymap[Control::Four] = SDL_SCANCODE_I;
  return playerKeymap;
}

std::map<Control, SDL_Scancode>
buildSecondaryKeymap()
{
  std::map<Control, SDL_Scancode> otherKeymap{};
  otherKeymap[Control::Left] = SDL_SCANCODE_LEFT;
  otherKeymap[Control::Right] = SDL_SCANCODE_RIGHT;
  otherKeymap[Control::Up] = SDL_SCANCODE_UP;
  otherKeymap[Control::Down] = SDL_SCANCODE_DOWN;
  otherKeymap[Control::One] = SDL_SCANCODE_KP_0;
  otherKeymap[Control::Two] = SDL_SCANCODE_KP_1;
  otherKeymap[Control::Three] = SDL_SCANCODE_KP_2;
  otherKeymap[Control::Four] = SDL_SCANCODE_KP_3;
  return otherKeymap;
}

const FighterRender
texture_destination(const Fighter& fighter)
{
  const auto& frame = fighter.frame();
  const auto anchor = fighter.position_subpx();
  const bool flip = fighter.get_facing() != Facing::Right;

  const float width = float(frame.spriteSourceW);
  const float offsetX = float(frame.drawOffset.x);

  const Rect dest{ float(anchor.x) / subpixels +
                     (flip ? -offsetX - width : offsetX),
                   float(anchor.y) / subpixels + float(frame.drawOffset.y),
                   width,
                   float(frame.spriteSourceH) };

  return FighterRender{ frame, dest, flip };
}

} // namespace fight_scene_detail

FightScene
localFight(std::shared_ptr<FighterDefinition> player,
           std::shared_ptr<FighterDefinition> opponent)
{
  return FightScene(std::make_unique<KeyboardController>(
                      fight_scene_detail::buildPlayerKeymap()),
                    std::make_unique<KeyboardController>(
                      fight_scene_detail::buildSecondaryKeymap()),
                    player,
                    opponent);
}

void
FightScene::start()
{
  simulation = initial;
}

void
FightScene::ingest(const std::vector<SDL_Event>& events)
{
  for (const auto& event : events) {
    if (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat) {
      if (event.key.scancode == SDL_SCANCODE_F1) {
        debug_boxes = !debug_boxes;
      } else if (event.key.scancode == SDL_SCANCODE_R) {
        start();
      }
    }
  }
  player_controller->ingest(events, simulation.next_tick());
  other_controller->ingest(events, simulation.next_tick());
}

void
FightScene::update()
{
  simulation.step(player_controller->get_commands(),
                  other_controller->get_commands());
}

void
FightScene::render(Graphics& graphics, AssetStore&)
{
  for (std::size_t i = 0; i < 2; ++i) {
    const auto& fighter = simulation.fighter(i);
    const auto info = fight_scene_detail::texture_destination(fighter);
    graphics.render_texture(&info.frame, &info.destination, info.flip);
    const auto hp =
      std::string(i ? "P2 " : "P1 ") + std::to_string(fighter.health());
    graphics.text(i ? 212.f : 6.f, 5, hp.c_str());
  }
  if (debug_boxes) {
    for (std::size_t i = 0; i < 2; ++i) {
      const auto& fighter = simulation.fighter(i);
      auto draw = [&](std::span<const Box> boxes, SDL_Color color) {
        for (auto box : boxes) {
          const auto rect = fighter.world_box(box);
          graphics.outline({ float(rect.x) / subpixels,
                             float(rect.y) / subpixels,
                             float(rect.w) / subpixels,
                             float(rect.h) / subpixels },
                           color);
        }
      };
      draw(fighter.pushboxes(), { 90, 155, 255, 255 });
      draw(fighter.frame().hurtboxes, { 75, 224, 150, 255 });
      const auto& action = fighter.action();
      draw(fighter.active_boxes(),
           action.has_hit ? SDL_Color{ 255, 148, 40, 255 }
                          : SDL_Color{ 255, 70, 70, 255 });
      auto label = action.move->name + " " + std::to_string(action.elapsed);
      if (action.stun_ticks) {
        label =
          action.move->name + " " + std::to_string(fighter.stun_remaining());
      } else if (action.has_hit) {
        label += " hit";
      }
      graphics.text(i ? 138.f : 6.f, 119, label.c_str());
    }
  }
  if (simulation.over()) {
    const bool double_ko =
      !simulation.fighter(0).health() && !simulation.fighter(1).health();
    graphics.text(double_ko ? 49.f : 77.f,
                  28,
                  double_ko ? "Double KO  R: restart" : "KO  R: restart");
  }
}

FightScene::FightScene(std::unique_ptr<InputController> c1,
                       std::unique_ptr<InputController> c2,
                       std::shared_ptr<FighterDefinition> player_character,
                       std::shared_ptr<FighterDefinition> other_character)
  : initial(Fighter({ 108, 100 }, Facing::Right, player_character),
            Fighter({ 158, 100 }, Facing::Left, other_character),
            266)
  , simulation(initial)
  , player_controller(std::move(c1))
  , other_controller(std::move(c2))
{
}
