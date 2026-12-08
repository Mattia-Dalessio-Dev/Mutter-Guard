#ifndef MUTTER_GUARD_RECONCILE_H
#define MUTTER_GUARD_RECONCILE_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <limits.h>

typedef struct
{
  int x;
  int y;
  int width;
  int height;
  bool primary;
} GuardRectangle;

static inline bool
guard_overlap (GuardRectangle a, GuardRectangle b)
{
  return a.x < (int64_t) b.x + b.width &&
         b.x < (int64_t) a.x + a.width &&
         a.y < (int64_t) b.y + b.height &&
         b.y < (int64_t) a.y + a.height;
}

static inline bool
guard_adjacent (GuardRectangle a, GuardRectangle b)
{
  bool vertical_overlap =
    a.y < (int64_t) b.y + b.height &&
    b.y < (int64_t) a.y + a.height;

  bool horizontal_overlap =
    a.x < (int64_t) b.x + b.width &&
    b.x < (int64_t) a.x + a.width;

  return
    (vertical_overlap &&
      ((int64_t) a.x + a.width == b.x ||
       (int64_t) b.x + b.width == a.x)) ||
    (horizontal_overlap &&
      ((int64_t) a.y + a.height == b.y ||
       (int64_t) b.y + b.height == a.y));
}

static inline int64_t
guard_clamp (int64_t value, int64_t low, int64_t high)
{
  if (value < low)
    return low;

  if (value > high)
    return high;

  return value;
}

static inline bool
guard_translate (GuardRectangle *r, int64_t dx, int64_t dy)
{
  int64_t x = (int64_t) r->x + dx;
  int64_t y = (int64_t) r->y + dy;

  if (x < INT_MIN || x > INT_MAX ||
      y < INT_MIN || y > INT_MAX)
    return false;

  r->x = (int) x;
  r->y = (int) y;

  return true;
}

/*
 * Reconnect disconnected components to the primary component.
 * Preserve the internal geometry of every component.
 *
 * Returns false if no valid candidate was found.
 * The caller's rectangles are unchanged on failure.
 */
static inline bool
guard_reconcile (GuardRectangle *rectangles, size_t n)
{
  enum { MAX_DISPLAYS = 64 };

  GuardRectangle work[MAX_DISPLAYS];
  size_t group[MAX_DISPLAYS];
  size_t primary = 0;
  size_t primary_count = 0;

  if (!n || n > MAX_DISPLAYS)
    return false;

  for (size_t i = 0; i < n; i++)
    {
      work[i] = rectangles[i];
      group[i] = i;

      if (work[i].width <= 0 || work[i].height <= 0)
        return false;

      if (work[i].primary)
        {
          primary = i;
          primary_count++;
        }
    }

  if (primary_count > 1)
    return false;

  if (!primary_count)
    work[primary].primary = true;

  /* Establish existing connected components. */
  for (size_t i = 0; i < n; i++)
    for (size_t j = i + 1; j < n; j++)
      {
        if (guard_overlap (work[i], work[j]))
          return false;

        if (guard_adjacent (work[i], work[j]))
          {
            size_t from = group[j];
            size_t to = group[i];

            for (size_t k = 0; k < n; k++)
              if (group[k] == from)
                group[k] = to;
          }
      }

  size_t fixed = group[primary];

  for (;;)
    {
      bool complete = true;

      for (size_t i = 0; i < n; i++)
        if (group[i] != fixed)
          complete = false;

      if (complete)
        break;

      bool found = false;

      long double best_cost = 0;
      int64_t best_dx = 0;
      int64_t best_dy = 0;
      size_t best_group = 0;

      /*
       * Evaluate edge-to-edge placements between each
       * disconnected component and the primary component.
       */
      for (size_t i = 0; i < n; i++)
        {
          if (group[i] == fixed)
            continue;

          for (size_t j = 0; j < n; j++)
            {
              if (group[j] != fixed)
                continue;

              GuardRectangle a = work[i];
              GuardRectangle b = work[j];

              int64_t dx[4] = {
                (int64_t) b.x + b.width - a.x,
                (int64_t) b.x - a.width - a.x,
                guard_clamp (
                  0,
                  (int64_t) b.x - a.x - a.width + 1,
                  (int64_t) b.x + b.width - a.x - 1),
                guard_clamp (
                  0,
                  (int64_t) b.x - a.x - a.width + 1,
                  (int64_t) b.x + b.width - a.x - 1)
              };

              int64_t dy[4] = {
                guard_clamp (
                  0,
                  (int64_t) b.y - a.y - a.height + 1,
                  (int64_t) b.y + b.height - a.y - 1),
                guard_clamp (
                  0,
                  (int64_t) b.y - a.y - a.height + 1,
                  (int64_t) b.y + b.height - a.y - 1),
                (int64_t) b.y + b.height - a.y,
                (int64_t) b.y - a.height - a.y
              };

              for (int side = 0; side < 4; side++)
                {
                  bool valid = true;
                  size_t moved = 0;

                  for (size_t k = 0; k < n && valid; k++)
                    {
                      if (group[k] != group[i])
                        continue;

                      GuardRectangle candidate = work[k];

                      if (!guard_translate (
                            &candidate, dx[side], dy[side]))
                        {
                          valid = false;
                          break;
                        }

                      moved++;

                      for (size_t m = 0; m < n; m++)
                        if (group[m] != group[i] &&
                            guard_overlap (candidate, work[m]))
                          {
                            valid = false;
                            break;
                          }
                    }

                  if (!valid)
                    continue;

                  long double cost =
                    ((long double) dx[side] * dx[side] +
                     (long double) dy[side] * dy[side]) * moved;

                  if (!found || cost < best_cost)
                    {
                      found = true;
                      best_cost = cost;
                      best_dx = dx[side];
                      best_dy = dy[side];
                      best_group = group[i];
                    }
                }
            }
        }

      if (!found)
        return false;

      for (size_t i = 0; i < n; i++)
        if (group[i] == best_group)
          {
            if (!guard_translate (
                  &work[i], best_dx, best_dy))
              return false;

            group[i] = fixed;
          }
    }

  /* Normalize the origin without changing relative positions. */
  int min_x = work[0].x;
  int min_y = work[0].y;

  for (size_t i = 1; i < n; i++)
    {
      if (work[i].x < min_x)
        min_x = work[i].x;

      if (work[i].y < min_y)
        min_y = work[i].y;
    }

  for (size_t i = 0; i < n; i++)
    if (!guard_translate (
          &work[i], -(int64_t) min_x, -(int64_t) min_y))
      return false;

  for (size_t i = 0; i < n; i++)
    rectangles[i] = work[i];

  return true;
}

#endif
