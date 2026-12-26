// Copyright 2026 okajimamas
// SPDX-License-Identifier: BSD-3-Clause

#include "unix/gtk3/mode_indicator.h"

#include <gtk/gtk.h>

#include "protocol/commands.pb.h"
#include "unix/gtk3/popup.h"

namespace mozc::gtk3 {
namespace {

constexpr guint kTimeoutMsec = 1000;

constexpr char kStyle[] = R"(
window { background-color: #ffffff; border: 1px solid #808080; }
label { color: #000000; font-size: 16pt; padding: 2px 8px; }
)";

const char* GetLabel(commands::CompositionMode mode) {
  switch (mode) {
    case commands::HIRAGANA:
      return "あ";
    case commands::FULL_KATAKANA:
      return "ア";
    case commands::HALF_KATAKANA:
      return "_ｱ";
    case commands::FULL_ASCII:
      return "Ａ";
    case commands::HALF_ASCII:
      return "_A";
    default:
      return "A";
  }
}

}  // namespace

ModeIndicator::ModeIndicator()
    : window_(NewPopup(kStyle)), label_(gtk_label_new("")) {
  SetStyle(label_, kStyle);
  gtk_container_add(GTK_CONTAINER(window_), label_);
  gtk_widget_show(label_);
}

ModeIndicator::~ModeIndicator() {
  Hide();
  gtk_widget_destroy(window_);
}

void ModeIndicator::Show(commands::CompositionMode mode,
                         GdkWindow* client_window, const GdkRectangle& cursor) {
  Hide();
  gtk_label_set_text(GTK_LABEL(label_), GetLabel(mode));
  ShowPopup(window_, client_window, cursor);
  timeout_source_ = g_timeout_add(kTimeoutMsec, OnTimeout, this);
}

void ModeIndicator::Hide() {
  if (timeout_source_ != 0) {
    g_source_remove(timeout_source_);
    timeout_source_ = 0;
  }
  gtk_widget_hide(window_);
}

gboolean ModeIndicator::OnTimeout(gpointer self) {
  auto* indicator = static_cast<ModeIndicator*>(self);
  indicator->timeout_source_ = 0;
  gtk_widget_hide(indicator->window_);
  return G_SOURCE_REMOVE;
}

}  // namespace mozc::gtk3
