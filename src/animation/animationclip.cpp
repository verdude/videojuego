#include "animationclip.hpp"

#include <stdexcept>
#include <utility>

AnimationClip::AnimationClip(const char* n)
  : name(n)
  , animation_frames()
{
}

void
AnimationClip::insert(AnimationFrame frame)
{
  if (frame.duration <= 0) {
    throw std::runtime_error("Nonpositive frame duration in " + name);
  }
  duration_ms += static_cast<std::uint64_t>(frame.duration);
  animation_frames.push_back(std::move(frame));
}

const AnimationFrame&
AnimationClip::frame(std::size_t i) const
{
  return animation_frames.at(i);
}

std::size_t
AnimationClip::num_frames() const
{
  return animation_frames.size();
}
