// Copyright 2026 okajimamas
// SPDX-License-Identifier: BSD-3-Clause

#ifndef MOZC_UNIX_GTK3_POPUP_H_
#define MOZC_UNIX_GTK3_POPUP_H_

#include <gtk/gtk.h>

namespace mozc::gtk3 {

// Applies a style sheet to the widget. It is not inherited by the children.
void SetStyle(GtkWidget* widget, const char* css);

// Creates a window without a frame that never takes the keyboard focus.
GtkWidget* NewPopup(const char* css);

// Shows the window near `cursor`, which is relative to `client_window`.
void ShowPopup(GtkWidget* popup, GdkWindow* client_window,
               const GdkRectangle& cursor);

}  // namespace mozc::gtk3

#endif  // MOZC_UNIX_GTK3_POPUP_H_
