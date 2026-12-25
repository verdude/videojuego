#include "move.hpp"

const AnimationFrame&
MoveState::frame() const
{
  // Aseprite durations are milliseconds. Compare in 1/60 ms units so that
  // 100 ms is exactly six simulation ticks. Hold the last pose in recovery.
  const auto& clip = *move->animation;
  Tick time = elapsed * 1000;
  for (std::size_t i = 0; i + 1 < clip.num_frames(); ++i) {
    const auto& frame = clip.frame(i);
    const Tick duration = static_cast<Tick>(frame.duration) * 60;
    if (time < duration) {
      return frame;
    }
    time -= duration;
  }
  return clip.frame(clip.num_frames() - 1);
}
