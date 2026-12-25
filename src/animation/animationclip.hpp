#pragma once

#include "../geometry/types.hpp"
#include "../graphics/texturestore.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct AnimationFrame
{
  int x, y, w, h, sourceW, sourceH, spriteSourceX, spriteSourceY, spriteSourceW,
    spriteSourceH, duration;
  Vec2 drawOffset;
  const Texture* texture;
  // Canvas pixels relative to the untrimmed sprite's pivot, facing right.
  std::vector<Box> hitboxes;
  std::vector<Box> hurtboxes;
  std::vector<Box> pushboxes;
};

class AnimationClip
{
private:
  std::string name;
  std::vector<AnimationFrame> animation_frames;
  std::uint64_t duration_ms = 0;

public:
  AnimationClip(const char*);
  void insert(AnimationFrame);
  const AnimationFrame& frame(std::size_t) const;
  std::size_t num_frames() const;
  bool finished(std::uint64_t ticks) const
  {
    return ticks * 1000 >= duration_ms * 60;
  }
};
