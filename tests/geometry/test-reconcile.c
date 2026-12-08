#include <assert.h>
#include <stdio.h>

#include "../../core/geometry/reconcile.h"

static void
test_actual_desktop (void)
{
  GuardRectangle r[] = {
    {1080, 840, 1920, 1080, true},
    {0, 0, 1080, 1920, false},
    {1080, 1920, 1416, 984, false}
  };

  assert (guard_reconcile (r, 3));

  assert (r[0].x == 1080 && r[0].y == 840);
  assert (r[1].x == 0 && r[1].y == 0);
  assert (r[2].x == 1080 && r[2].y == 1920);

  puts ("PASS: Actual desktop unchanged");
}

static void
test_middle_removed (void)
{
  GuardRectangle r[] = {
    {0, 0, 1920, 1080, true},
    {3840, 0, 1920, 1080, false}
  };

  assert (guard_reconcile (r, 2));

  assert (r[0].x == 0);
  assert (r[1].x == 1920);
  assert (r[1].y == 0);

  puts ("PASS: Middle monitor gap closed");
}

static void
test_group_preservation (void)
{
  GuardRectangle r[] = {
    {0, 0, 1920, 1080, true},
    {3840, 0, 1920, 1080, false},
    {5760, 0, 1920, 1080, false}
  };

  assert (guard_reconcile (r, 3));

  assert (r[0].x == 0);
  assert (r[1].x == 1920);
  assert (r[2].x == 3840);

  assert (r[2].x - r[1].x == 1920);

  puts ("PASS: Connected component moved intact");
}

static void
test_origin_normalization (void)
{
  GuardRectangle r[] = {
    {1920, 840, 1920, 1080, true},
    {3840, 840, 1920, 1080, false}
  };

  assert (guard_reconcile (r, 2));

  assert (r[0].x == 0);
  assert (r[0].y == 0);
  assert (r[1].x == 1920);

  puts ("PASS: Origin normalized without relative movement");
}

static void
test_primary_removed (void)
{
  GuardRectangle r[] = {
    {0, 0, 1920, 1080, false},
    {1920, 0, 1920, 1080, false}
  };

  assert (guard_reconcile (r, 2));

  assert (r[0].primary);
  assert (!r[1].primary);

  puts ("PASS: Replacement primary assigned");
}

static void
test_overlap_rejected (void)
{
  GuardRectangle r[] = {
    {0, 0, 1920, 1080, true},
    {100, 100, 1920, 1080, false}
  };

  assert (!guard_reconcile (r, 2));

  assert (r[1].x == 100);
  assert (r[1].y == 100);

  puts ("PASS: Invalid overlap rejected without mutation");
}

int
main (void)
{
  test_actual_desktop ();
  test_middle_removed ();
  test_group_preservation ();
  test_origin_normalization ();
  test_primary_removed ();
  test_overlap_rejected ();

  puts ("ALL GEOMETRY TESTS PASSED");

  return 0;
}
