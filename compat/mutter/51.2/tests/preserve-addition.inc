static void
meta_test_mutter_guard_addition (void)
{
  MetaBackend *backend =
    meta_context_get_backend (test_context);

  MetaMonitorManager *manager =
    meta_backend_get_monitor_manager (backend);

  MetaMonitorConfigManager *config_manager =
    meta_monitor_manager_get_config_manager (manager);

  g_autoptr (MetaVirtualMonitorInfo) info_a = NULL;
  g_autoptr (MetaVirtualMonitorInfo) info_b = NULL;
  g_autoptr (GError) error = NULL;

  MetaVirtualMonitor *monitor_a;
  MetaVirtualMonitor *monitor_b;

  g_autoptr (MetaMonitorsConfig) before = NULL;
  MetaMonitorsConfig *after;
  MetaLogicalMonitorConfig *old_logical;
  MetaLogicalMonitorConfig *new_logical;
  MetaLogicalMonitorConfig *added_logical;

  MetaMonitorConfig *old_config;
  MetaMonitorConfig *new_config;

  g_autofree char *marker = NULL;

  marker = g_build_filename (
    g_get_user_config_dir (),
    "mutter-guard",
    "enabled",
    NULL);

  if (!g_file_test (marker, G_FILE_TEST_IS_REGULAR))
    {
      g_test_skip ("Mutter Guard is disabled");
      return;
    }

  g_assert_null (
    meta_monitor_config_manager_get_current (config_manager));

  info_a = meta_virtual_monitor_info_new_simple (
    1920, 1080, 120.0,
    "GuardTest",
    "ExistingMonitor",
    "GUARD-A");

  monitor_a = meta_monitor_manager_create_virtual_monitor (
    manager, info_a, &error);

  g_assert_no_error (error);
  g_assert_nonnull (monitor_a);

  meta_monitor_manager_reload (manager);

  /* MUTTER_GUARD_ROTATED_BASELINE */
  {
    MetaMonitorsConfig *initial;
    g_autoptr (MetaMonitorsConfig) rotated = NULL;
    MetaLogicalMonitorConfig *logical;
    int width;
    gboolean applied;

    initial =
      meta_monitor_config_manager_get_current (config_manager);

    g_assert_nonnull (initial);

    rotated = meta_monitors_config_copy (initial);

    logical = rotated->logical_monitor_configs->data;

    logical->transform = MTK_MONITOR_TRANSFORM_90;

    g_assert_cmpfloat (logical->scale, ==, 1.0);

    width = logical->layout.width;
    logical->layout.width = logical->layout.height;
    logical->layout.height = width;

    logical->scale = 1.5f;

    logical->layout.width = 720;
    logical->layout.height = 1280;

    applied = meta_monitor_manager_apply_monitors_config (
      manager,
      rotated,
      META_MONITORS_CONFIG_METHOD_TEMPORARY,
      &error);

    g_assert_no_error (error);
    g_assert_true (applied);
  }

  after = meta_monitor_config_manager_get_current (config_manager);

  g_assert_nonnull (after);

  before = g_object_ref (after);

  g_assert_cmpint (
    ((MetaLogicalMonitorConfig *)
      before->logical_monitor_configs->data)->transform,
    ==, MTK_MONITOR_TRANSFORM_90);

  g_assert_cmpfloat (
    ((MetaLogicalMonitorConfig *)
      before->logical_monitor_configs->data)->scale,
    ==, 1.5f);

  g_test_message (
    "Fractionally scaled portrait baseline established");

  g_assert_cmpint (
    g_list_length (before->logical_monitor_configs), ==, 1);

  old_logical = before->logical_monitor_configs->data;
  old_config = old_logical->monitor_configs->data;

  info_b = meta_virtual_monitor_info_new_simple (
    1920, 1080, 60.0,
    "GuardTest",
    "AddedMonitor",
    "GUARD-B");

  monitor_b = meta_monitor_manager_create_virtual_monitor (
    manager, info_b, &error);

  g_assert_no_error (error);
  g_assert_nonnull (monitor_b);

  /*
   * Reload triggers automatic configuration.
   * Read the resulting configuration without applying it again.
   */
  meta_monitor_manager_reload (manager);

  after =
    meta_monitor_config_manager_get_current (config_manager);

  g_assert_nonnull (after);

  g_assert_cmpint (
    g_list_length (after->logical_monitor_configs), ==, 2);

  g_assert_cmpint (
    g_list_length (after->disabled_monitor_specs), ==, 0);

  new_logical = after->logical_monitor_configs->data;
  added_logical = after->logical_monitor_configs->next->data;

  new_config = new_logical->monitor_configs->data;

  g_assert_true (
    meta_monitor_spec_equals (
      old_config->monitor_spec,
      new_config->monitor_spec));

  g_assert_cmpint (
    new_logical->layout.x, ==, old_logical->layout.x);

  g_assert_cmpint (
    new_logical->layout.y, ==, old_logical->layout.y);

  g_assert_cmpint (
    new_logical->layout.width, ==, old_logical->layout.width);

  g_assert_cmpint (
    new_logical->layout.height, ==, old_logical->layout.height);

  g_assert_cmpfloat (
    new_logical->scale, ==, old_logical->scale);

  g_assert_cmpint (
    new_logical->transform, ==, old_logical->transform);

  g_assert_cmpint (
    new_logical->is_primary, ==, old_logical->is_primary);

  g_assert_cmpint (
    new_config->mode_spec->width, ==,
    old_config->mode_spec->width);

  g_assert_cmpint (
    new_config->mode_spec->height, ==,
    old_config->mode_spec->height);

  g_assert_cmpfloat (
    new_config->mode_spec->refresh_rate, ==,
    old_config->mode_spec->refresh_rate);

  g_assert_cmpint (
    new_config->rgb_range, ==, old_config->rgb_range);

  g_assert_cmpint (
    new_config->color_mode, ==, old_config->color_mode);

  g_assert_cmpint (
    added_logical->layout.x, ==,
    old_logical->layout.x + old_logical->layout.width);

  g_assert_cmpint (
    added_logical->layout.y, ==, old_logical->layout.y);

  g_assert_false (added_logical->is_primary);

  g_test_message (
    "Existing monitor configuration preserved");

  g_object_unref (monitor_b);
  g_object_unref (monitor_a);

  meta_monitor_manager_reload (manager);

  g_assert_null (
    meta_monitor_manager_get_logical_monitors (manager));
}
