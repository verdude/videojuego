#include "animation/assetstore.hpp"
#include "combat/fighter.hpp"
#include "combat/scene.hpp"
#include "graphics/graphics.hpp"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <chrono>
#include <iostream>
#include <memory>
#include <vector>

static std::shared_ptr<FighterDefinition>
load_fighter_definition(AssetStore& asset_store, const char* name)
{
  auto sheet = asset_store.get_sheet(name);
  if (sheet == nullptr) {
    std::cerr << "Failed to load fighter definition: spritesheet '" << name
              << "' was not found\n";
    return nullptr;
  }
  try {
    return std::make_shared<FighterDefinition>(
      *sheet, "data/commands.json", "data/moves.json");
  } catch (const std::exception& error) {
    std::cerr << "Failed to load fighter " << name << ": " << error.what()
              << '\n';
    return nullptr;
  }
}

static bool
load_assets(AssetStore& asset_store, SDL_Renderer* renderer)
{
  return asset_store.init(renderer);
}

int
main()
{
  Graphics graphics;
  if (!graphics.init()) {
    return 1;
  }

  AssetStore asset_store = AssetStore();
  if (!load_assets(asset_store, graphics.get_renderer())) {
    return 1;
  }

  std::vector<SDL_Event> events;
  using Clock = std::chrono::steady_clock;
  auto current_time = Clock::now();

  // 60 ticks per second
  double tick_duration = 1.0 / 60;
  auto simulatable_time = 0.0;

  // Load a fighter
  auto pikachu = load_fighter_definition(asset_store, "pikachu");
  if (!pikachu) {
    return 1;
  }

  // Set up a fight scene with two fighters
  FightScene scene = localFight(pikachu, pikachu);

  //////////////////////////
  //    Main game loop    //
  //////////////////////////
  while (true) {
    auto new_time = Clock::now();
    double elapsed_time =
      std::chrono::duration<double>(new_time - current_time).count();
    current_time = new_time;
    simulatable_time += elapsed_time;

    SDL_Event event;
    // Store keypresses in the `events` queue until they can be procssed
    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_EVENT_QUIT) {
        return 0;
      } else {
        // debugging
        // std::cout << "Event received: " <<
        // SDL_GetScancodeName(event.key.scancode) << std::endl;
        events.push_back(event);
      }
    }

    // process keypresses (i.e. events) and update the scene
    while (simulatable_time >= tick_duration) {
      scene.ingest(events);
      events.clear();
      scene.update();
      simulatable_time -= tick_duration;
    }

    // render the scene
    graphics.clear();
    scene.render(graphics, asset_store);
    graphics.debug("welcome", false);
    graphics.present();
  }
}
