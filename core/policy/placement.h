#ifndef MUTTER_GUARD_PLACEMENT_H
#define MUTTER_GUARD_PLACEMENT_H

#include <stdbool.h>
#include <stdint.h>
#include <limits.h>
#include <string.h>

typedef enum
{
  GUARD_SIDE_RIGHT,
  GUARD_SIDE_LEFT,
  GUARD_SIDE_ABOVE,
  GUARD_SIDE_BELOW,
  GUARD_SIDE_DISABLED,
  GUARD_SIDE_INVALID
} GuardSide;

static inline GuardSide
guard_parse_side (const char *value)
{
  if (!value || strcmp (value, "right") == 0)
    return GUARD_SIDE_RIGHT;

  if (strcmp (value, "left") == 0)
    return GUARD_SIDE_LEFT;

  if (strcmp (value, "above") == 0)
    return GUARD_SIDE_ABOVE;

  if (strcmp (value, "below") == 0)
    return GUARD_SIDE_BELOW;

  if (strcmp (value, "disabled") == 0)
    return GUARD_SIDE_DISABLED;

  return GUARD_SIDE_INVALID;
}

static inline bool
guard_place_rectangle (GuardRectangle anchor,
                       GuardRectangle *added,
                       GuardSide side)
{
  int64_t x = anchor.x;
  int64_t y = anchor.y;

  if (added->width <= 0 || added->height <= 0)
    return false;

  switch (side)
    {
    case GUARD_SIDE_RIGHT:
      x += anchor.width;
      break;

    case GUARD_SIDE_LEFT:
      x -= added->width;
      break;

    case GUARD_SIDE_ABOVE:
      y -= added->height;
      break;

    case GUARD_SIDE_BELOW:
      y += anchor.height;
      break;

    default:
      return false;
    }

  if (x < INT_MIN || x > INT_MAX ||
      y < INT_MIN || y > INT_MAX)
    return false;

  added->x = x;
  added->y = y;

  return true;
}

#endif
