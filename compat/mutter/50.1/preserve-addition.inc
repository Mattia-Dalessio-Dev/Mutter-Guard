/*
 * Mutter Guard
 * Experimental additive topology reconciliation.
 *
 * Target: Mutter 51.2
 */

static gboolean
mutter_guard_has_spec (GList           *specs,
                       MetaMonitorSpec *spec)
{
  GList *l;

  for (l = specs; l; l = l->next)
    {
      if (meta_monitor_spec_equals (l->data, spec))
        return TRUE;
    }

  return FALSE;
}


/* MUTTER_GUARD_RECONCILIATION_V2 */
/* MUTTER_GUARD_POLICY_V3 */


static gboolean
mutter_guard_logical_has_serial (
  MetaLogicalMonitorConfig *logical,
  const char *serial)
{
  GList *l;

  for (l = logical->monitor_configs; l; l = l->next)
    {
      MetaMonitorConfig *monitor = l->data;

      if (g_strcmp0 (monitor->monitor_spec->serial,
                     serial) == 0)
        return TRUE;
    }

  return FALSE;
}

static GuardRectangle
mutter_guard_rectangle (MetaLogicalMonitorConfig *logical)
{
  return (GuardRectangle) {
    logical->layout.x,
    logical->layout.y,
    logical->layout.width,
    logical->layout.height,
    logical->is_primary
  };
}

static gboolean
mutter_guard_normalize (GList *logicals)
{
  GList *l;
  int min_x = INT_MAX;
  int min_y = INT_MAX;

  for (l = logicals; l; l = l->next)
    {
      MetaLogicalMonitorConfig *logical = l->data;

      min_x = MIN (min_x, logical->layout.x);
      min_y = MIN (min_y, logical->layout.y);
    }

  for (l = logicals; l; l = l->next)
    {
      MetaLogicalMonitorConfig *logical = l->data;

      if ((int64_t) logical->layout.x - min_x > INT_MAX ||
          (int64_t) logical->layout.y - min_y > INT_MAX)
        return FALSE;
    }

  for (l = logicals; l; l = l->next)
    {
      MetaLogicalMonitorConfig *logical = l->data;

      logical->layout.x =
        (int64_t) logical->layout.x - min_x;

      logical->layout.y =
        (int64_t) logical->layout.y - min_y;
    }

  return TRUE;
}

static MetaMonitorsConfig *
mutter_guard_create_addition (MetaMonitorConfigManager *config_manager,
                              gboolean activate_new)
{
  MetaMonitorManager *manager = config_manager->monitor_manager;
  MetaMonitorsConfig *current = config_manager->current_config;

  g_autoptr (MetaMonitorsConfigKey) topology = NULL;
  g_autolist (MetaLogicalMonitorConfig) logicals = NULL;

  GList *l;
  gboolean changed = FALSE;

  g_autoptr (GKeyFile) policy = g_key_file_new ();
  g_autofree char *policy_path = NULL;
  g_autoptr (GError) policy_error = NULL;

  policy_path = g_build_filename (
    g_get_user_config_dir (),
    "mutter-guard",
    "placement.ini",
    NULL);

  if (!g_key_file_load_from_file (
        policy, policy_path, G_KEY_FILE_NONE, &policy_error))
    {
      if (!g_error_matches (policy_error,
                            G_FILE_ERROR,
                            G_FILE_ERROR_NOENT))
        {
          g_message ("Mutter Guard: invalid placement file: %s",
                     policy_error->message);

          activate_new = FALSE;
        }
    }

  GuardRectangle rectangles[64];
  size_t count = 0;

  if (!current ||
      !current->logical_monitor_configs ||
      current->for_lease_monitor_specs)
    return NULL;

  topology =
    meta_create_monitors_config_key_for_current_state (manager);

  if (!topology || topology->layout_mode != current->layout_mode)
    return NULL;

  for (l = current->key->monitor_specs; l; l = l->next)
    if (!mutter_guard_has_spec (topology->monitor_specs, l->data))
      changed = TRUE;

  for (l = topology->monitor_specs; l; l = l->next)
    if (!mutter_guard_has_spec (current->key->monitor_specs, l->data))
      changed = TRUE;

  if (!changed)
    return NULL;

  logicals =
    meta_clone_logical_monitor_config_list (
      current->logical_monitor_configs);

  /* Remove disconnected members from cloned logical monitors. */
  l = logicals;

  while (l)
    {
      GList *next = l->next;
      MetaLogicalMonitorConfig *logical = l->data;
      GList *m = logical->monitor_configs;

      while (m)
        {
          GList *next_m = m->next;
          MetaMonitorConfig *monitor = m->data;

          if (!mutter_guard_has_spec (
                topology->monitor_specs,
                monitor->monitor_spec))
            {
              logical->monitor_configs =
                g_list_delete_link (logical->monitor_configs, m);

              meta_monitor_config_free (monitor);
            }

          m = next_m;
        }

      if (!logical->monitor_configs)
        {
          logicals = g_list_delete_link (logicals, l);
          meta_logical_monitor_config_free (logical);
        }

      l = next;
    }

  /*
   * If every previously active monitor disappeared,
   * delegate to native Mutter recovery.
   */
  if (!logicals)
    return NULL;

  /* Reconcile surviving logical monitor rectangles. */
  for (l = logicals; l; l = l->next)
    {
      MetaLogicalMonitorConfig *logical = l->data;

      if (count >= G_N_ELEMENTS (rectangles))
        return NULL;

      rectangles[count++] = (GuardRectangle) {
        .x = logical->layout.x,
        .y = logical->layout.y,
        .width = logical->layout.width,
        .height = logical->layout.height,
        .primary = logical->is_primary
      };
    }

  if (!guard_reconcile (rectangles, count))
    return NULL;

  count = 0;

  for (l = logicals; l; l = l->next)
    {
      MetaLogicalMonitorConfig *logical = l->data;

      logical->layout.x = rectangles[count].x;
      logical->layout.y = rectangles[count].y;
      logical->is_primary = rectangles[count].primary;

      count++;
    }

  if (activate_new)
    {
      GList *s;

      for (s = topology->monitor_specs; s; s = s->next)
        {
          MetaMonitorSpec *spec = s->data;
          MetaMonitor *monitor;
          MetaMonitorMode *mode;

          MetaLogicalMonitorConfig *rightmost = NULL;
          MetaLogicalMonitorConfig *added;

          MetaColorMode color_mode = META_COLOR_MODE_DEFAULT;

          float scale;
          int right = 0;

          GuardSide side = GUARD_SIDE_RIGHT;

          MetaLogicalMonitorConfig *placement_anchor = NULL;

          g_autofree char *side_value = NULL;
          g_autofree char *anchor_serial = NULL;

          GuardRectangle rectangle;

          /*
           * A previously connected but disabled monitor
           * is not a new monitor.
           */
          if (mutter_guard_has_spec (
                current->key->monitor_specs, spec))
            continue;

          monitor =
            meta_monitor_manager_get_monitor_from_spec (
              manager, spec);

          if (!monitor)
            return NULL;

          if (meta_monitor_is_for_lease (monitor))
            continue;

          if (spec->serial && *spec->serial &&
              g_key_file_has_group (policy, spec->serial))
            {
              side_value = g_key_file_get_string (
                policy, spec->serial, "side", NULL);

              anchor_serial = g_key_file_get_string (
                policy, spec->serial, "anchor", NULL);

              side = side_value ?
                guard_parse_side (side_value) :
                GUARD_SIDE_INVALID;
            }

          if (side == GUARD_SIDE_DISABLED ||
              side == GUARD_SIDE_INVALID)
            {
              g_message (
                "Mutter Guard: new monitor %s disabled by policy",
                spec->serial);

              continue;
            }

          mode = meta_monitor_get_preferred_mode (monitor);

          if (!mode)
            return NULL;

          for (l = logicals; l; l = l->next)
            {
              MetaLogicalMonitorConfig *logical = l->data;

              int edge =
                logical->layout.x + logical->layout.width;

              if (!rightmost || edge > right)
                {
                  rightmost = logical;
                  right = edge;
                }
            }

          placement_anchor = rightmost;

          if (anchor_serial)
            {
              placement_anchor = NULL;

              for (l = logicals; l; l = l->next)
                {
                  MetaLogicalMonitorConfig *logical = l->data;

                  if (mutter_guard_logical_has_serial (
                        logical, anchor_serial))
                    {
                      if (placement_anchor)
                        {
                          placement_anchor = NULL;
                          break;
                        }

                      placement_anchor = logical;
                    }
                }

              if (!placement_anchor)
                {
                  g_message (
                    "Mutter Guard: missing or ambiguous anchor %s",
                    anchor_serial);

                  continue;
                }
            }

          scale =
            meta_monitor_manager_calculate_monitor_mode_scale (
              manager, current->layout_mode, monitor, mode);

          if (meta_monitor_manager_get_capabilities (manager) &
              META_MONITOR_MANAGER_CAPABILITY_GLOBAL_SCALE_REQUIRED)
            scale = rightmost->scale;

          get_last_color_mode_for_monitor (
            config_manager, monitor, &color_mode);

          added = create_preferred_logical_monitor_config (
            manager,
            monitor,
            right,
            rightmost->layout.y,
            scale,
            color_mode,
            current->layout_mode);

          added->is_primary = FALSE;

          rectangle = mutter_guard_rectangle (added);

          if (!guard_place_rectangle (
                mutter_guard_rectangle (placement_anchor),
                &rectangle,
                side))
            {
              meta_logical_monitor_config_free (added);
              continue;
            }

          for (l = logicals; l; l = l->next)
            {
              if (guard_overlap (
                    rectangle,
                    mutter_guard_rectangle (l->data)))
                break;
            }

          if (l)
            {
              g_message (
                "Mutter Guard: requested placement overlaps; "
                "new monitor disabled");

              meta_logical_monitor_config_free (added);
              continue;
            }

          added->layout.x = rectangle.x;
          added->layout.y = rectangle.y;

          logicals = g_list_append (logicals, added);
        }
    }

  if (!mutter_guard_normalize (logicals))
    return NULL;

  return meta_monitors_config_new (
    manager,
    g_steal_pointer (&logicals),
    current->layout_mode,
    META_MONITORS_CONFIG_FLAG_NONE);
}
