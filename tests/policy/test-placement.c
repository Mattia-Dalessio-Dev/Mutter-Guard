#include <assert.h>
#include <stdio.h>

#include "../../core/geometry/reconcile.h"
#include "../../core/policy/placement.h"

static void
test_placement (GuardSide side, int x, int y)
{
  GuardRectangle anchor = {
    1080, 840, 1920, 1080, true
  };

  GuardRectangle added = {
    0, 0, 3120, 1440, false
  };

  assert (guard_place_rectangle (
    anchor, &added, side));

  assert (added.x == x);
  assert (added.y == y);

  assert (guard_adjacent (anchor, added));
  assert (!guard_overlap (anchor, added));
}

int
main (void)
{
  test_placement (GUARD_SIDE_RIGHT, 3000, 840);
  test_placement (GUARD_SIDE_LEFT, -2040, 840);
  test_placement (GUARD_SIDE_ABOVE, 1080, -600);
  test_placement (GUARD_SIDE_BELOW, 1080, 1920);

  assert (guard_parse_side ("disabled") ==
          GUARD_SIDE_DISABLED);

  assert (guard_parse_side ("nonsense") ==
          GUARD_SIDE_INVALID);

  assert (guard_parse_side (NULL) ==
          GUARD_SIDE_RIGHT);

  puts ("PASS: All placement directions");
  puts ("PASS: Disabled policy");
  puts ("PASS: Invalid policy rejected");
  puts ("ALL PLACEMENT TESTS PASSED");

  return 0;
}
