// Copyright 2026 okajimamas
// SPDX-License-Identifier: BSD-3-Clause

#include "unix/gtk3/candidate_window.h"

#include <gtk/gtk.h>

#include <cstdint>
#include <functional>
#include <string>
#include <utility>

#include "protocol/candidate_window.pb.h"
#include "unix/gtk3/popup.h"

namespace mozc::gtk3 {
namespace {

constexpr char kStyle[] = R"(
window { background-color: #ffffff; border: 1px solid #808080; }
label { color: #000000; padding: 2px 6px; }
label.shortcut { color: #616161; background-color: #f3f4ff; }
label.description, label.footer { color: #888888; }
label.focused { color: #000000; background-color: #d1eaff; }
)";

GtkWidget* AddLabel(GtkWidget* grid, const std::string& text,
                    const char* style, bool focused, int column, int row,
                    int width = 1) {
  GtkWidget* label = gtk_label_new(text.c_str());
  gtk_label_set_xalign(GTK_LABEL(label), 0);
  GtkStyleContext* context = gtk_widget_get_style_context(label);
  // The style is not inherited from the parent, so add it to each label.
  static GtkCssProvider* provider = [] {
    GtkCssProvider* p = gtk_css_provider_new();
    gtk_css_provider_load_from_data(p, kStyle, -1, nullptr);
    return p;
  }();
  gtk_style_context_add_provider(context, GTK_STYLE_PROVIDER(provider),
                                 GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  if (style != nullptr) {
    gtk_style_context_add_class(context, style);
  }
  if (focused) {
    gtk_style_context_add_class(context, "focused");
  }
  gtk_grid_attach(GTK_GRID(grid), label, column, row, width, 1);
  return label;
}

}  // namespace

CandidateWindow::CandidateWindow(std::function<void(int32_t)> on_click)
    : on_click_(std::move(on_click)),
      window_(NewPopup(kStyle)) {
  // Selects a candidate when the button is released. If the window disappeared
  // earlier, the application below it would receive the release event.
  gtk_widget_add_events(window_,
                        GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK);
  g_signal_connect(window_, "button-press-event",
                   G_CALLBACK(gtk_true), nullptr);
  g_signal_connect(window_, "button-release-event",
                   G_CALLBACK(OnButtonRelease), this);
}

CandidateWindow::~CandidateWindow() {
  if (idle_source_ != 0) {
    g_source_remove(idle_source_);
  }
  gtk_widget_destroy(window_);
}

void CandidateWindow::Update(const commands::CandidateWindow& candidates) {
  if (grid_ != nullptr) {
    gtk_widget_destroy(grid_);
  }
  grid_ = gtk_grid_new();
  rows_.clear();
  ids_.clear();

  int row = 0;
  for (const auto& candidate : candidates.candidate()) {
    const bool focused = candidates.has_focused_index() &&
                         candidates.focused_index() == candidate.index();
    const auto& annotation = candidate.annotation();
    AddLabel(grid_, annotation.shortcut(), "shortcut", focused, 0, row);
    GtkWidget* value =
        AddLabel(grid_, annotation.prefix() + candidate.value() +
                            annotation.suffix(),
                 nullptr, focused, 1, row);
    gtk_widget_set_hexpand(value, TRUE);
    AddLabel(grid_, annotation.description(), "description", focused, 2, row);
    rows_.push_back(value);
    ids_.push_back(candidate.id());
    ++row;
  }
  std::string footer = candidates.footer().label();
  if (footer.empty()) {
    footer = candidates.footer().sub_label();
  }
  if (candidates.footer().index_visible() && candidates.has_focused_index()) {
    footer += (footer.empty() ? "" : "  ") +
              std::to_string(candidates.focused_index() + 1) + "/" +
              std::to_string(candidates.size());
  }
  if (!footer.empty()) {
    gtk_label_set_xalign(
        GTK_LABEL(AddLabel(grid_, footer, "footer", false, 0, row, 3)), 1);
  }

  gtk_container_add(GTK_CONTAINER(window_), grid_);
  gtk_widget_show_all(grid_);
}

void CandidateWindow::MoveTo(GdkWindow* client_window,
                             const GdkRectangle& cursor) {
  ShowPopup(window_, client_window, cursor);
}

gboolean CandidateWindow::OnButtonRelease(GtkWidget* widget,
                                          GdkEventButton* event,
                                          gpointer data) {
  auto* self = static_cast<CandidateWindow*>(data);
  for (size_t i = 0; i < self->rows_.size(); ++i) {
    GtkAllocation allocation;
    gtk_widget_get_allocation(self->rows_[i], &allocation);
    if (allocation.y <= event->y &&
        event->y < allocation.y + allocation.height) {
      self->clicked_id_ = self->ids_[i];
      // The callback may destroy this window, so call it later.
      if (self->idle_source_ == 0) {
        self->idle_source_ = g_idle_add(OnIdle, self);
      }
      break;
    }
  }
  return TRUE;
}

gboolean CandidateWindow::OnIdle(gpointer data) {
  auto* self = static_cast<CandidateWindow*>(data);
  self->idle_source_ = 0;
  // Copy them since the callback may destroy `self`.
  const std::function<void(int32_t)> on_click = self->on_click_;
  on_click(self->clicked_id_);
  return G_SOURCE_REMOVE;
}

}  // namespace mozc::gtk3
