#pragma once

#include "../animation/assetstore.hpp"
#include "../graphics/graphics.hpp"
#include "../input/inputcontroller.hpp"
#include "../input/keyboardcontroller.hpp"
#include "fightsimulation.hpp"

#include <memory>
#include <vector>

class FightScene
{
private:
  FightSimulation initial;
  FightSimulation simulation;
  bool debug_boxes = false;

  std::unique_ptr<InputController> player_controller;
  std::unique_ptr<InputController> other_controller;

public:
  FightScene(std::unique_ptr<InputController>,
             std::unique_ptr<InputController>,
             std::shared_ptr<FighterDefinition>,
             std::shared_ptr<FighterDefinition>);

  void start();
  void ingest(const std::vector<SDL_Event>&);
  void update();
  void render(Graphics&, AssetStore&);
};

namespace fight_scene_detail {

std::map<Control, SDL_Scancode>
buildPlayerKeymap();

std::map<Control, SDL_Scancode>
buildSecondaryKeymap();

struct FighterRender
{
  const AnimationFrame& frame;
  Rect destination;
  bool flip;
};

const FighterRender
texture_destination(const Fighter& fighter);

} // namespace fight_scene_detail

FightScene localFight(std::shared_ptr<FighterDefinition>,
                      std::shared_ptr<FighterDefinition>);
