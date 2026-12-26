// Copyright 2026 okajimamas
// SPDX-License-Identifier: BSD-3-Clause

#ifndef MOZC_UNIX_GTK3_CANDIDATE_WINDOW_H_
#define MOZC_UNIX_GTK3_CANDIDATE_WINDOW_H_

#include <gtk/gtk.h>

#include <cstdint>
#include <functional>
#include <vector>

#include "protocol/candidate_window.pb.h"

namespace mozc::gtk3 {

// A popup window that lists the candidates.
class CandidateWindow {
 public:
  // `on_click` is called with the ID of the clicked candidate.
  explicit CandidateWindow(std::function<void(int32_t)> on_click);
  CandidateWindow(const CandidateWindow&) = delete;
  CandidateWindow& operator=(const CandidateWindow&) = delete;
  ~CandidateWindow();

  void Update(const commands::CandidateWindow& candidates);
  // Shows the window near `cursor`, which is relative to `client_window`.
  void MoveTo(GdkWindow* client_window, const GdkRectangle& cursor);

 private:
  static gboolean OnButtonRelease(GtkWidget* widget, GdkEventButton* event,
                                  gpointer self);
  static gboolean OnIdle(gpointer self);

  std::function<void(int32_t)> on_click_;
  GtkWidget* window_;
  GtkWidget* grid_ = nullptr;
  std::vector<GtkWidget*> rows_;
  std::vector<int32_t> ids_;
  int32_t clicked_id_ = 0;
  guint idle_source_ = 0;
};

}  // namespace mozc::gtk3

#endif  // MOZC_UNIX_GTK3_CANDIDATE_WINDOW_H_
