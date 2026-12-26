// Copyright 2026 okajimamas
// SPDX-License-Identifier: BSD-3-Clause

#ifndef MOZC_UNIX_GTK3_MODE_INDICATOR_H_
#define MOZC_UNIX_GTK3_MODE_INDICATOR_H_

#include <gtk/gtk.h>

#include "protocol/commands.pb.h"

namespace mozc::gtk3 {

// Shows the input mode near the cursor for a moment, when it is changed.
class ModeIndicator {
 public:
  ModeIndicator();
  ModeIndicator(const ModeIndicator&) = delete;
  ModeIndicator& operator=(const ModeIndicator&) = delete;
  ~ModeIndicator();

  // `mode` is DIRECT if the input method is off.
  void Show(commands::CompositionMode mode, GdkWindow* client_window,
            const GdkRectangle& cursor);
  void Hide();

 private:
  static gboolean OnTimeout(gpointer self);

  GtkWidget* window_;
  GtkWidget* label_;
  guint timeout_source_ = 0;
};

}  // namespace mozc::gtk3

#endif  // MOZC_UNIX_GTK3_MODE_INDICATOR_H_
