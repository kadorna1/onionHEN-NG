/* Copyright (C) 2026 OnionHEN / LightningMods */

#include "bootstrap_notify.h"

#include <onion/notify.h>
#include <onion/version.h>

#include <stdio.h>
#include <stdarg.h>

void bootstrap_notify(const char *text, ...) {
  va_list args;
  va_start(args, text);
  onion_notify_v(/*show_watermark=*/0, text, args);
  va_end(args);
}

void bootstrap_notify_starting(bool custom_icon_ready) {
  char branded_version[128];
  (void)snprintf(branded_version, sizeof(branded_version), "%s %s",
                 ONIONHEN_PRODUCT_NAME, ONIONHEN_VERSION);

  if (!custom_icon_ready) {
    onion_notify(0, "%s: %s", branded_version,
                 onion_notify_tr("notify.boot.starting"));
    return;
  }

  onion_notify_rich(branded_version, "notify.boot.starting",
                    ONION_NOTIFY_ICON_PATH, "download", "588193128");
}
