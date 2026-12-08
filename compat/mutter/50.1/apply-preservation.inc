/*
 * Mutter Guard: guarded automatic configuration.
 */

static MetaMonitorsConfig *
mutter_guard_try_addition (MetaMonitorManager *manager)
{
  g_autofree char *toggle_path = NULL;
  int attempt;

  if (manager->in_init)
    return NULL;

  toggle_path = g_build_filename (
    g_get_user_config_dir (),
    "mutter-guard",
    "enabled",
    NULL);

  if (!g_file_test (toggle_path, G_FILE_TEST_IS_REGULAR))
    return NULL;

  /*
   * First attempt: activate the newly connected monitor.
   * Second attempt: preserve the desktop with it disabled.
   */
  for (attempt = 0; attempt < 2; attempt++)
    {
      g_autoptr (MetaMonitorsConfig) candidate = NULL;
      g_autoptr (GError) error = NULL;

      candidate = mutter_guard_create_addition (
        manager->config_manager,
        attempt == 0);

      if (!candidate)
        continue;

      if (!meta_monitor_manager_is_config_complete (
            manager, candidate))
        continue;

      if (!meta_verify_monitors_config (
            candidate, manager, &error))
        {
          g_message ("Mutter Guard: invalid candidate: %s",
                     error->message);
          continue;
        }

      if (!meta_monitor_manager_apply_monitors_config (
            manager,
            candidate,
            META_MONITORS_CONFIG_METHOD_VERIFY,
            &error))
        {
          g_message ("Mutter Guard: verification failed: %s",
                     error->message);
          continue;
        }

      if (!meta_monitor_manager_apply_monitors_config (
            manager,
            candidate,
            META_MONITORS_CONFIG_METHOD_TEMPORARY,
            &error))
        {
          g_warning ("Mutter Guard: application failed: %s",
                     error->message);
          continue;
        }

      g_message (
        "Mutter Guard: preserved layout; topology reconciled "
        "(active logical monitors: %u, disabled monitors: %u)",
        g_list_length (candidate->logical_monitor_configs),
        g_list_length (candidate->disabled_monitor_specs));

      return g_steal_pointer (&candidate);
    }

  return NULL;
}
