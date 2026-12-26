// Copyright 2026 okajimamas
// SPDX-License-Identifier: BSD-3-Clause

#include "unix/gtk3/popup.h"

#include <gtk/gtk.h>

#include <algorithm>

namespace mozc::gtk3 {

void SetStyle(GtkWidget* widget, const char* css) {
  GtkCssProvider* provider = gtk_css_provider_new();
  gtk_css_provider_load_from_data(provider, css, -1, nullptr);
  gtk_style_context_add_provider(gtk_widget_get_style_context(widget),
                                 GTK_STYLE_PROVIDER(provider),
                                 GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  g_object_unref(provider);
}

GtkWidget* NewPopup(const char* css) {
  GtkWidget* popup = gtk_window_new(GTK_WINDOW_POPUP);
  gtk_window_set_type_hint(GTK_WINDOW(popup), GDK_WINDOW_TYPE_HINT_COMBO);
  gtk_window_set_resizable(GTK_WINDOW(popup), FALSE);
  SetStyle(popup, css);
  // Keep the contents off the border, which GTK draws inside the window.
  gtk_container_set_border_width(GTK_CONTAINER(popup), 1);
  return popup;
}

void ShowPopup(GtkWidget* popup, GdkWindow* client_window,
               const GdkRectangle& cursor) {
  if (client_window == nullptr) {
    return;
  }
  // Popups must have a parent on Wayland, and it is harmless on X11.
  if (GdkWindow* toplevel = gdk_window_get_effective_toplevel(client_window);
      toplevel != nullptr) {
    gtk_widget_realize(popup);
    gdk_window_set_transient_for(gtk_widget_get_window(popup), toplevel);
  }

  int x = 0;
  int y = 0;
  gdk_window_get_root_coords(client_window, cursor.x, cursor.y, &x, &y);
  GtkRequisition size;
  gtk_widget_get_preferred_size(popup, nullptr, &size);

  GdkMonitor* monitor = gdk_display_get_monitor_at_point(
      gdk_window_get_display(client_window), x, y);
  GdkRectangle area;
  gdk_monitor_get_workarea(monitor, &area);
  int top = y + cursor.height;
  if (top + size.height > area.y + area.height) {
    top = y - size.height;  // No room below the cursor.
  }
  const int left =
      std::max(area.x, std::min(x, area.x + area.width - size.width));
  gtk_window_move(GTK_WINDOW(popup), left, std::max(area.y, top));
  gtk_widget_show(popup);
}

}  // namespace mozc::gtk3
