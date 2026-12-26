// Copyright 2026 okajimamas
// SPDX-License-Identifier: BSD-3-Clause

// The settings and the user dictionary, written with GTK 3.
//
// This takes the place of the Qt version of mozc_tool in gui/tool, for the
// platforms where Qt is not available.

#include "unix/gtk3/mozc_tool.h"

#include <gtk/gtk.h>

#include <iostream>
#include <string>

#include "absl/flags/flag.h"
#include "absl/strings/str_cat.h"
#include "base/init_mozc.h"
#include "base/process.h"
#include "base/run_level.h"

ABSL_FLAG(std::string, mode, "config_dialog",
          "config_dialog, dictionary_tool or word_register_dialog");

namespace mozc::gtk3 {

void ShowMessage(GtkWindow* parent, GtkMessageType type,
                 const std::string& message) {
  GtkWidget* dialog =
      gtk_message_dialog_new(parent, GTK_DIALOG_MODAL, type, GTK_BUTTONS_NONE,
                             "%s", message.c_str());
  gtk_window_set_title(GTK_WINDOW(dialog), "Mozc");
  gtk_dialog_add_button(GTK_DIALOG(dialog), "閉じる", GTK_RESPONSE_CLOSE);
  gtk_dialog_run(GTK_DIALOG(dialog));
  gtk_widget_destroy(dialog);
}

bool Confirm(GtkWindow* parent, const std::string& message,
             const char* action) {
  GtkWidget* dialog =
      gtk_message_dialog_new(parent, GTK_DIALOG_MODAL, GTK_MESSAGE_QUESTION,
                             GTK_BUTTONS_NONE, "%s", message.c_str());
  gtk_window_set_title(GTK_WINDOW(dialog), "Mozc");
  gtk_dialog_add_buttons(GTK_DIALOG(dialog), "キャンセル", GTK_RESPONSE_CANCEL,
                         action, GTK_RESPONSE_ACCEPT, nullptr);
  gtk_dialog_set_default_response(GTK_DIALOG(dialog), GTK_RESPONSE_CANCEL);
  const bool accepted =
      gtk_dialog_run(GTK_DIALOG(dialog)) == GTK_RESPONSE_ACCEPT;
  gtk_widget_destroy(dialog);
  return accepted;
}

void LaunchTool(const std::string& mode) {
  if (!Process::SpawnMozcProcess("mozc_tool", "--mode=" + mode)) {
    ShowMessage(nullptr, GTK_MESSAGE_ERROR, "画面を開けませんでした。");
  }
}

}  // namespace mozc::gtk3

namespace {

// GTK may be in a directory where GLib does not look for data. The file chooser
// aborts if its settings are not found. Call this before any function of GLib.
void AddGtkDataDirectory() {
#ifdef MOZC_GTK_DATA_DIR
  const gchar* dirs = g_getenv("XDG_DATA_DIRS");
  if (dirs == nullptr || *dirs == '\0') {
    dirs = "/usr/local/share:/usr/share";  // The default value.
  }
  g_setenv("XDG_DATA_DIRS", absl::StrCat(dirs, ":", MOZC_GTK_DATA_DIR).c_str(),
           TRUE);
#endif  // MOZC_GTK_DATA_DIR
}

}  // namespace

int main(int argc, char** argv) {
  if (!mozc::RunLevel::IsValidClientRunLevel()) {
    std::cerr << "Do not run mozc_tool as root." << std::endl;
    return 1;
  }
  AddGtkDataDirectory();
  if (!gtk_init_check(&argc, &argv)) {
    std::cerr << "Cannot open the display. Check DISPLAY." << std::endl;
    return 1;
  }
  mozc::InitMozc(argv[0], &argc, &argv);

  const std::string mode = absl::GetFlag(FLAGS_mode);
  if (mode == "config_dialog") {
    mozc::gtk3::RunConfigDialog();
  } else if (mode == "dictionary_tool") {
    mozc::gtk3::RunDictionaryTool();
  } else if (mode == "word_register_dialog") {
    mozc::gtk3::RunWordRegisterDialog();
  } else {
    std::cerr << "Unknown mode: " << mode << std::endl;
    return 1;
  }
  return 0;
}
