#include "move.hpp"

int
Motion::delta(Tick elapsed) const
{
  if (!ticks.contains(elapsed)) {
    return 0;
  }
  // Difference of cumulative distances avoids truncation drift. Signed
  // division rounds towards zero, so mirrored moves stay symmetric.
  const auto i = static_cast<std::int64_t>(elapsed - ticks.begin);
  const auto n = static_cast<std::int64_t>(ticks.end - ticks.begin);
  const auto d = static_cast<std::int64_t>(distance_px) * subpixels;
  return static_cast<int>((i + 1) * d / n - i * d / n);
}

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
