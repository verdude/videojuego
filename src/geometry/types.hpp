#pragma once

// Same as SDL_FRect for rendering
struct Rect
{
  float x, y, w, h;
};

// Half-open integer rectangles. Merely touching an edge is not a hit.
struct Box
{
  int x, y, w, h;

  int right() const { return x + w; }
  int bottom() const { return y + h; }
  bool overlaps_y(const Box& other) const
  {
    return y < other.bottom() && other.y < bottom();
  }
  bool overlaps(const Box& other) const
  {
    return x < other.right() && other.x < right() && overlaps_y(other);
  }
};

struct Vec2
{
  int x, y;

  bool left_of(const Vec2& other) const { return x <= other.x; }
};
