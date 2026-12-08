typedef struct
{
  const char *vendor;
  const char *product;
  const char *serial;

  int width;
  int height;
  float refresh_rate;

  int x;
  int y;
  int logical_width;
  int logical_height;

  float scale;
  MtkMonitorTransform transform;
  gboolean primary;
} GuardDesktopDisplay;

static const GuardDesktopDisplay guard_desktop[] =
{
  {
    "SAM", "LC24RG50", "GUARD-DP-1",
    1920, 1080, 143.981f,
    1080, 840, 1920, 1080,
    1.0f, MTK_MONITOR_TRANSFORM_NORMAL, TRUE
  },
  {
    "SAM", "C27F390", "GUARD-HDMI-2",
    1920, 1080, 71.910f,
    0, 0, 1080, 1920,
    1.0f, MTK_MONITOR_TRANSFORM_90, FALSE
  },
  {
    "IDV", "iPad Air 4", "GUARD-HDMI-1",
    2360, 1640, 59.999f,
    1080, 1920, 1416, 984,
    1.6666666269302368f,
    MTK_MONITOR_TRANSFORM_NORMAL, FALSE
  },
  {
    "MetaVendor", "Galaxy S25 Ultra", "GUARD-S25",
    3120, 1440, 60.0f,
    3000, 840, 0, 0,
    1.0f, MTK_MONITOR_TRANSFORM_NORMAL, FALSE
  }
};

static MetaLogicalMonitorConfig *
guard_find_logical (MetaMonitorsConfig *config,
                    const char         *serial)
{
  GList *l;

  for (l = config->logical_monitor_configs; l; l = l->next)
    {
      MetaLogicalMonitorConfig *logical = l->data;
      GList *m;

      for (m = logical->monitor_configs; m; m = m->next)
        {
          MetaMonitorConfig *monitor = m->data;

          if (g_strcmp0 (monitor->monitor_spec->serial,
                        serial) == 0)
            return logical;
        }
    }

  return NULL;
}

static MetaVirtualMonitor *
guard_create_desktop_monitor (MetaMonitorManager       *manager,
                              const GuardDesktopDisplay *display)
{
  g_autoptr (MetaVirtualMonitorInfo) info = NULL;
  g_autoptr (GError) error = NULL;
  MetaVirtualMonitor *monitor;

  info = meta_virtual_monitor_info_new_simple (
    display->width,
    display->height,
    display->refresh_rate,
    display->vendor,
    display->product,
    display->serial);

  monitor = meta_monitor_manager_create_virtual_monitor (
    manager, info, &error);

  g_assert_no_error (error);
  g_assert_nonnull (monitor);

  return monitor;
}

static void
guard_assert_desktop_display (MetaMonitorsConfig         *config,
                              const GuardDesktopDisplay *display)
{
  MetaLogicalMonitorConfig *logical;
  MetaMonitorConfig *monitor;

  logical = guard_find_logical (config, display->serial);

  g_assert_nonnull (logical);
  g_assert_cmpuint (g_list_length (logical->monitor_configs),
                    ==, 1);

  monitor = logical->monitor_configs->data;

  g_test_message (
    "%s: %dx%d @ %.3f Hz, scale %.6f, transform %d, "
    "position (%d,%d), logical %dx%d, primary %d",
    display->product,
    monitor->mode_spec->width,
    monitor->mode_spec->height,
    monitor->mode_spec->refresh_rate,
    logical->scale,
    logical->transform,
    logical->layout.x,
    logical->layout.y,
    logical->layout.width,
    logical->layout.height,
    logical->is_primary);

  g_assert_cmpint (monitor->mode_spec->width,
                   ==, display->width);

  g_assert_cmpint (monitor->mode_spec->height,
                   ==, display->height);

  g_assert_cmpfloat_with_epsilon (
    monitor->mode_spec->refresh_rate,
    display->refresh_rate, 0.001f);

  g_assert_cmpfloat_with_epsilon (
    logical->scale, display->scale, 0.00001f);

  g_assert_cmpint (logical->transform,
                   ==, display->transform);

  g_assert_cmpint (logical->layout.x,
                   ==, display->x);

  g_assert_cmpint (logical->layout.y,
                   ==, display->y);

  g_assert_cmpint (logical->layout.width,
                   ==, display->logical_width);

  g_assert_cmpint (logical->layout.height,
                   ==, display->logical_height);

  g_assert_cmpint (logical->is_primary,
                   ==, display->primary);
}

static void
meta_test_mutter_guard_actual_desktop (void)
{
  MetaBackend *backend =
    meta_context_get_backend (test_context);

  MetaMonitorManager *manager =
    meta_backend_get_monitor_manager (backend);

  MetaMonitorConfigManager *config_manager =
    meta_monitor_manager_get_config_manager (manager);

  MetaVirtualMonitor *monitors[4] = { NULL };

  g_autoptr (MetaMonitorsConfig) baseline = NULL;
  g_autoptr (GError) error = NULL;
  g_autofree char *marker = NULL;

  MetaMonitorsConfig *current;
  MetaLogicalMonitorConfig *phone;

  gboolean applied;
  int i;

  marker = g_build_filename (
    g_get_user_config_dir (),
    "mutter-guard", "enabled", NULL);

  if (!g_file_test (marker, G_FILE_TEST_IS_REGULAR))
    {
      g_test_skip ("Mutter Guard is disabled");
      return;
    }

  g_assert_null (
    meta_monitor_config_manager_get_current (config_manager));

  /* Create all three existing displays first. */
  for (i = 0; i < 3; i++)
    {
      monitors[i] = guard_create_desktop_monitor (
        manager, &guard_desktop[i]);
    }

  meta_monitor_manager_reload (manager);

  current =
    meta_monitor_config_manager_get_current (config_manager);

  g_assert_nonnull (current);

  g_assert_cmpuint (
    g_list_length (current->logical_monitor_configs), ==, 3);

  baseline = meta_monitors_config_copy (current);

  /* Explicitly establish the real desktop's asymmetric layout. */
  for (i = 0; i < 3; i++)
    {
      const GuardDesktopDisplay *display = &guard_desktop[i];
      MetaLogicalMonitorConfig *logical;

      logical = guard_find_logical (
        baseline, display->serial);

      g_assert_nonnull (logical);

      logical->layout.x = display->x;
      logical->layout.y = display->y;
      logical->layout.width = display->logical_width;
      logical->layout.height = display->logical_height;

      logical->scale = display->scale;
      logical->transform = display->transform;
      logical->is_primary = display->primary;
    }

  applied = meta_monitor_manager_apply_monitors_config (
    manager,
    baseline,
    META_MONITORS_CONFIG_METHOD_VERIFY,
    &error);

  g_assert_no_error (error);
  g_assert_true (applied);

  applied = meta_monitor_manager_apply_monitors_config (
    manager,
    baseline,
    META_MONITORS_CONFIG_METHOD_TEMPORARY,
    &error);

  g_assert_no_error (error);
  g_assert_true (applied);

  current =
    meta_monitor_config_manager_get_current (config_manager);

  g_assert_nonnull (current);

  g_test_message ("=== ORIGINAL DESKTOP BASELINE ===");

  for (i = 0; i < 3; i++)
    guard_assert_desktop_display (current, &guard_desktop[i]);

  /* The actual hotplug event under test. */
  g_test_message ("=== CONNECTING GALAXY S25 ULTRA ===");

  monitors[3] = guard_create_desktop_monitor (
    manager, &guard_desktop[3]);

  meta_monitor_manager_reload (manager);

  current =
    meta_monitor_config_manager_get_current (config_manager);

  g_assert_nonnull (current);

  g_assert_cmpuint (
    g_list_length (current->logical_monitor_configs), ==, 4);

  g_assert_cmpuint (
    g_list_length (current->disabled_monitor_specs), ==, 0);

  g_test_message ("=== DESKTOP AFTER PHONE HOTPLUG ===");

  for (i = 0; i < 3; i++)
    guard_assert_desktop_display (current, &guard_desktop[i]);

  phone = guard_find_logical (
    current, guard_desktop[3].serial);

  g_assert_nonnull (phone);

  g_assert_cmpint (phone->layout.x, ==, 3000);
  g_assert_cmpint (phone->layout.y, ==, 840);
  g_assert_false (phone->is_primary);

  {
    MetaMonitorConfig *phone_config =
      phone->monitor_configs->data;

    g_assert_cmpint (phone_config->mode_spec->width,
                     ==, 3120);

    g_assert_cmpint (phone_config->mode_spec->height,
                     ==, 1440);

    g_assert_cmpfloat_with_epsilon (
      phone_config->mode_spec->refresh_rate, 60.0f, 0.001f);
  }

  g_test_message (
    "PASS: Actual desktop preserved after Galaxy S25 Ultra hotplug");


  /* MUTTER_GUARD_PHONE_LIFECYCLE */

  g_test_message ("=== DISCONNECTING GALAXY S25 ULTRA ===");

  g_clear_object (&monitors[3]);

  meta_monitor_manager_reload (manager);

  current =
    meta_monitor_config_manager_get_current (config_manager);

  g_assert_nonnull (current);

  g_assert_cmpuint (
    g_list_length (current->logical_monitor_configs), ==, 3);

  g_assert_null (
    guard_find_logical (current, guard_desktop[3].serial));

  for (i = 0; i < 3; i++)
    guard_assert_desktop_display (current, &guard_desktop[i]);

  g_test_message (
    "PASS: Actual desktop preserved after phone removal");

  g_test_message ("=== RECONNECTING GALAXY S25 ULTRA ===");

  monitors[3] = guard_create_desktop_monitor (
    manager, &guard_desktop[3]);

  meta_monitor_manager_reload (manager);

  current =
    meta_monitor_config_manager_get_current (config_manager);

  g_assert_nonnull (current);

  g_assert_cmpuint (
    g_list_length (current->logical_monitor_configs), ==, 4);

  for (i = 0; i < 3; i++)
    guard_assert_desktop_display (current, &guard_desktop[i]);

  phone = guard_find_logical (
    current, guard_desktop[3].serial);

  g_assert_nonnull (phone);

  g_assert_cmpint (phone->layout.x, ==, 3000);
  g_assert_cmpint (phone->layout.y, ==, 840);
  g_assert_false (phone->is_primary);

  g_test_message (
    "PASS: Actual desktop preserved after phone reconnection");


  /* MUTTER_GUARD_V3_POLICY_TESTS */

  {
    g_autofree char *policy_path = NULL;
    g_autofree char *policy_text = NULL;
    g_autoptr (GError) policy_error = NULL;
    int cycle;

    policy_path = g_build_filename (
      g_get_user_config_dir (),
      "mutter-guard",
      "placement.ini",
      NULL);

    /* Repeat the phone lifecycle. */
    for (cycle = 0; cycle < 20; cycle++)
      {
        g_clear_object (&monitors[3]);
        meta_monitor_manager_reload (manager);

        current =
          meta_monitor_config_manager_get_current (
            config_manager);

        g_assert_nonnull (current);
        g_assert_cmpuint (
          g_list_length (current->logical_monitor_configs),
          ==, 3);

        for (i = 0; i < 3; i++)
          guard_assert_desktop_display (
            current, &guard_desktop[i]);

        monitors[3] = guard_create_desktop_monitor (
          manager, &guard_desktop[3]);

        meta_monitor_manager_reload (manager);

        current =
          meta_monitor_config_manager_get_current (
            config_manager);

        g_assert_nonnull (current);
        g_assert_cmpuint (
          g_list_length (current->logical_monitor_configs),
          ==, 4);

        for (i = 0; i < 3; i++)
          guard_assert_desktop_display (
            current, &guard_desktop[i]);
      }

    g_test_message (
      "PASS: Twenty repeated phone connection cycles");

    g_clear_object (&monitors[3]);

    meta_monitor_manager_reload (manager);

    /* Explicitly disable newly connected phone. */
    policy_text = g_strdup_printf (
      "[%s]\nside=disabled\n",
      guard_desktop[3].serial);

    g_assert_true (
      g_file_set_contents (
        policy_path, policy_text, -1, &policy_error));

    g_assert_no_error (policy_error);

    monitors[3] = guard_create_desktop_monitor (
      manager, &guard_desktop[3]);

    meta_monitor_manager_reload (manager);

    current =
      meta_monitor_config_manager_get_current (
        config_manager);

    g_assert_nonnull (current);

    g_assert_cmpuint (
      g_list_length (current->logical_monitor_configs),
      ==, 3);

    g_assert_cmpuint (
      g_list_length (current->disabled_monitor_specs),
      ==, 1);

    for (i = 0; i < 3; i++)
      guard_assert_desktop_display (
        current, &guard_desktop[i]);

    g_test_message (
      "PASS: New phone disabled without altering desktop");

    g_clear_object (&monitors[3]);
    meta_monitor_manager_reload (manager);

    g_clear_pointer (&policy_text, g_free);

    /* Missing anchor: fail closed. */
    policy_text = g_strdup_printf (
      "[%s]\nside=left\nanchor=NONEXISTENT\n",
      guard_desktop[3].serial);

    g_assert_true (
      g_file_set_contents (
        policy_path, policy_text, -1, &policy_error));

    g_assert_no_error (policy_error);

    monitors[3] = guard_create_desktop_monitor (
      manager, &guard_desktop[3]);

    meta_monitor_manager_reload (manager);

    current =
      meta_monitor_config_manager_get_current (
        config_manager);

    g_assert_nonnull (current);

    g_assert_cmpuint (
      g_list_length (current->logical_monitor_configs),
      ==, 3);

    for (i = 0; i < 3; i++)
      guard_assert_desktop_display (
        current, &guard_desktop[i]);

    g_test_message (
      "PASS: Missing placement anchor rejected safely");

    g_clear_object (&monitors[3]);
    meta_monitor_manager_reload (manager);

    g_clear_pointer (&policy_text, g_free);

    /* Place phone relative to the primary monitor. */
    policy_text = g_strdup_printf (
      "[%s]\nside=right\nanchor=%s\n",
      guard_desktop[3].serial,
      guard_desktop[0].serial);

    g_assert_true (
      g_file_set_contents (
        policy_path, policy_text, -1, &policy_error));

    g_assert_no_error (policy_error);

    monitors[3] = guard_create_desktop_monitor (
      manager, &guard_desktop[3]);

    meta_monitor_manager_reload (manager);

    current =
      meta_monitor_config_manager_get_current (
        config_manager);

    g_assert_nonnull (current);

    g_assert_cmpuint (
      g_list_length (current->logical_monitor_configs),
      ==, 4);

    phone = guard_find_logical (
      current, guard_desktop[3].serial);

    g_assert_nonnull (phone);

    g_assert_cmpint (phone->layout.x, ==, 3000);
    g_assert_cmpint (phone->layout.y, ==, 840);

    for (i = 0; i < 3; i++)
      guard_assert_desktop_display (
        current, &guard_desktop[i]);

    g_test_message (
      "PASS: Explicit relative placement applied");

    {
      g_autoptr (GFile) policy_file =
        g_file_new_for_path (policy_path);

      g_assert_true (
        g_file_delete (
          policy_file, NULL, &policy_error));

      g_assert_no_error (policy_error);
    }
  }

  for (i = 3; i >= 0; i--)
    g_object_unref (monitors[i]);

  meta_monitor_manager_reload (manager);

  g_assert_null (
    meta_monitor_manager_get_logical_monitors (manager));
}
