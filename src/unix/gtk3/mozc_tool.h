// Copyright 2026 okajimamas
// SPDX-License-Identifier: BSD-3-Clause

#ifndef MOZC_UNIX_GTK3_MOZC_TOOL_H_
#define MOZC_UNIX_GTK3_MOZC_TOOL_H_

#include <gtk/gtk.h>

#include <string>

namespace mozc::gtk3 {

// Each function shows the dialog and returns when it is closed.
void RunConfigDialog();
void RunDictionaryTool();
void RunWordRegisterDialog();

// Shows a message. `parent` may be null.
void ShowMessage(GtkWindow* parent, GtkMessageType type,
                 const std::string& message);
// Returns true if the user agrees. `action` is the label of the button.
bool Confirm(GtkWindow* parent, const std::string& message, const char* action);

// Launches another dialog, such as "dictionary_tool".
void LaunchTool(const std::string& mode);

}  // namespace mozc::gtk3

#endif  // MOZC_UNIX_GTK3_MOZC_TOOL_H_
