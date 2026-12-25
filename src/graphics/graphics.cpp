#include "graphics.hpp"

#include "../animation/animationclip.hpp"

#include <iostream>

Graphics::Graphics()
  : window(nullptr)
  , renderer(nullptr)
{
}

bool
Graphics::init()
{
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    std::cerr << "Failed to initialize Graphics: " << SDL_GetError() << "\n";
    return false;
  }

  if (!SDL_CreateWindowAndRenderer(
        "Game", 800, 400, 0, &window.w, &renderer.r)) {
    std::cerr << "Failed to create window and renderer: " << SDL_GetError()
              << "\n";
    return false;
  }

  if (!SDL_SetRenderVSync(renderer.r, 1)) {
    std::cerr << "vsync unsupported" << SDL_GetError() << "\n";
  }

  if (!SDL_SetRenderScale(renderer.r, 3, 3)) {
    std::cerr << "Scale failed\n" << SDL_GetError() << "\n";
  }

  return true;
}

SDL_Renderer*
Graphics::get_renderer() const
{
  return renderer.r;
}

void
Graphics::text(float x, float y, const char* message)
{
  SDL_SetRenderDrawColor(renderer.r, 255, 255, 255, SDL_ALPHA_OPAQUE);
  SDL_RenderDebugText(renderer.r, x, y, message);
}

void
Graphics::outline(Rect box, SDL_Color color)
{
  SDL_SetRenderDrawColor(renderer.r, color.r, color.g, color.b, color.a);
  const SDL_FRect rect{ box.x, box.y, box.w, box.h };
  SDL_RenderRect(renderer.r, &rect);
}

void
Graphics::present()
{
  SDL_RenderPresent(renderer.r);
}

void
Graphics::clear()
{
  SDL_SetRenderDrawColor(renderer.r, 0, 0, 0, SDL_ALPHA_OPAQUE);
  SDL_RenderClear(renderer.r);
}

void
Graphics::render_texture(const AnimationFrame* f, const Rect* dest, bool flip)
{
  SDL_FRect src{ float(f->x), float(f->y), float(f->w), float(f->h) };
  SDL_FRect sdl_dest{ dest->x, dest->y, dest->w, dest->h };
  SDL_RenderTextureRotated(renderer.r,
                           f->texture->texture,
                           &src,
                           &sdl_dest,
                           0.0,
                           nullptr,
                           flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
}
