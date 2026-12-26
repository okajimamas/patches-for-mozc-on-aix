// Copyright 2026 okajimamas
// SPDX-License-Identifier: BSD-3-Clause

#include <gtk/gtk.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "client/client.h"
#include "client/client_interface.h"
#include "config/config_handler.h"
#include "protocol/config.pb.h"
#include "unix/gtk3/mozc_tool.h"

namespace mozc::gtk3 {
namespace {

using ::mozc::config::Config;

struct Option {
  int value;
  const char* label;
};

// A setting, which is a check box if it has no options.
struct Setting {
  const char* field;  // The name in config.proto.
  const char* label;
  std::vector<Option> options;
};

const std::vector<Setting>& GetInputSettings() {
  static const auto* const kSettings = new std::vector<Setting>{
      {"preedit_method",
       "入力方式",
       {{Config::ROMAN, "ローマ字入力"}, {Config::KANA, "かな入力"}}},
      {"session_keymap",
       "キー設定",
       {{Config::MSIME, "MS-IME"},
        {Config::ATOK, "ATOK"},
        {Config::KOTOERI, "ことえり"},
        {Config::CUSTOM, "カスタム"}}},
      {"punctuation_method",
       "句読点",
       {{Config::TOUTEN_KUTEN, "、。"},
        {Config::COMMA_PERIOD, "，．"},
        {Config::TOUTEN_PERIOD, "、．"},
        {Config::COMMA_KUTEN, "，。"}}},
      {"symbol_method",
       "記号",
       {{Config::CORNER_BRACKET_MIDDLE_DOT, "「」・"},
        {Config::SQUARE_BRACKET_SLASH, "［］／"},
        {Config::CORNER_BRACKET_SLASH, "「」／"},
        {Config::SQUARE_BRACKET_MIDDLE_DOT, "［］・"}}},
      {"space_character_form",
       "スペース",
       {{Config::FUNDAMENTAL_INPUT_MODE, "入力モードに合わせる"},
        {Config::FUNDAMENTAL_FULL_WIDTH, "全角"},
        {Config::FUNDAMENTAL_HALF_WIDTH, "半角"}}},
      {"numpad_character_form",
       "テンキー",
       {{Config::NUMPAD_INPUT_MODE, "入力モードに合わせる"},
        {Config::NUMPAD_FULL_WIDTH, "全角"},
        {Config::NUMPAD_HALF_WIDTH, "半角"},
        {Config::NUMPAD_DIRECT_INPUT, "直接入力"}}},
      {"shift_key_mode_switch",
       "シフトキーでの切り替え",
       {{Config::OFF, "しない"},
        {Config::ASCII_INPUT_MODE, "英数字"},
        {Config::KATAKANA_INPUT_MODE, "カタカナ"}}},
      {"selection_shortcut",
       "候補を選ぶキー",
       {{Config::NO_SHORTCUT, "なし"},
        {Config::SHORTCUT_123456789, "1 から 9"},
        {Config::SHORTCUT_ASDFGHJKL, "A から L"}}},
      {"use_mode_indicator", "切り替えたときに入力モードを表示する", {}},
  };
  return *kSettings;
}

const std::vector<Setting>& GetConversionSettings() {
  static const auto* const kSettings = new std::vector<Setting>{
      {"use_single_kanji_conversion", "単漢字変換", {}},
      {"use_symbol_conversion", "記号変換", {}},
      {"use_emoticon_conversion", "顔文字変換", {}},
      {"use_emoji_conversion", "絵文字変換", {}},
      {"use_date_conversion", "日付と時刻の変換", {}},
      {"use_number_conversion", "数字の変換", {}},
      {"use_calculator", "計算機", {}},
      {"use_t13n_conversion", "カタカナ語から英語への変換", {}},
      {"use_zip_code_conversion", "郵便番号から住所への変換", {}},
      {"use_spelling_correction", "もしかして機能（読みの間違いを直す）", {}},
  };
  return *kSettings;
}

const std::vector<Setting>& GetSuggestionSettings() {
  static const auto* const kSettings = new std::vector<Setting>{
      {"use_history_suggest", "入力履歴から予測する", {}},
      {"use_dictionary_suggest", "辞書から予測する", {}},
      {"use_realtime_conversion", "入力中に変換候補を出す", {}},
      {"suggestions_size",
       "予測候補の数",
       {{1, "1"},
        {2, "2"},
        {3, "3"},
        {4, "4"},
        {5, "5"},
        {6, "6"},
        {7, "7"},
        {8, "8"},
        {9, "9"}}},
      {"history_learning_level",
       "学習",
       {{Config::DEFAULT_HISTORY, "学習し、結果を使う"},
        {Config::READ_ONLY, "新しく学習しない"},
        {Config::NO_HISTORY, "学習しない（結果も使わない）"}}},
      {"incognito_mode", "シークレットモード（学習と予測を一時的に止める）", {}},
  };
  return *kSettings;
}

int GetValue(const Config& config, const char* name) {
  const google::protobuf::FieldDescriptor* field =
      Config::descriptor()->FindFieldByName(name);
  const google::protobuf::Reflection* reflection = config.GetReflection();
  switch (field->cpp_type()) {
    case google::protobuf::FieldDescriptor::CPPTYPE_BOOL:
      return reflection->GetBool(config, field);
    case google::protobuf::FieldDescriptor::CPPTYPE_ENUM:
      return reflection->GetEnumValue(config, field);
    default:
      return static_cast<int>(reflection->GetUInt32(config, field));
  }
}

void SetValue(const char* name, int value, Config* config) {
  const google::protobuf::FieldDescriptor* field =
      Config::descriptor()->FindFieldByName(name);
  const google::protobuf::Reflection* reflection = config->GetReflection();
  switch (field->cpp_type()) {
    case google::protobuf::FieldDescriptor::CPPTYPE_BOOL:
      reflection->SetBool(config, field, value != 0);
      break;
    case google::protobuf::FieldDescriptor::CPPTYPE_ENUM:
      reflection->SetEnumValue(config, field, value);
      break;
    default:
      reflection->SetUInt32(config, field, static_cast<uint32_t>(value));
      break;
  }
}

class ConfigDialog {
 public:
  ConfigDialog() : client_(client::ClientFactory::NewClient()) {
    client_->set_suppress_error_dialog(true);
  }

  void Run() {
    // Starts the server if it is not running.
    if (!client_->CheckVersionOrRestartServer() ||
        !client_->GetConfig(&config_)) {
      ShowMessage(nullptr, GTK_MESSAGE_ERROR,
                  "Mozcの変換サーバーに接続できませんでした。");
      return;
    }
    dialog_ = gtk_dialog_new();
    gtk_window_set_title(GTK_WINDOW(dialog_), "Mozc の設定");
    gtk_dialog_add_buttons(GTK_DIALOG(dialog_), "初期値に戻す", kReset,
                           "キャンセル", GTK_RESPONSE_CANCEL, "適用",
                           GTK_RESPONSE_APPLY, "OK", GTK_RESPONSE_OK, nullptr);
    gtk_dialog_set_default_response(GTK_DIALOG(dialog_), GTK_RESPONSE_OK);
    GtkWidget* notebook = gtk_notebook_new();
    gtk_container_add(
        GTK_CONTAINER(gtk_dialog_get_content_area(GTK_DIALOG(dialog_))),
        notebook);
    AddPage(notebook, "入力", GetInputSettings());
    AddPage(notebook, "変換", GetConversionSettings());
    GtkWidget* page = AddPage(notebook, "予測と学習", GetSuggestionSettings());
    AddButton(page, "学習した内容を消す...", G_CALLBACK(OnClearHistory));
    page = AddPage(notebook, "辞書", {});
    AddButton(page, "単語の登録...", G_CALLBACK(OnRegisterWord));
    AddButton(page, "辞書の編集...", G_CALLBACK(OnEditDictionary));
    Show(config_);
    gtk_widget_show_all(dialog_);

    while (true) {
      const int response = gtk_dialog_run(GTK_DIALOG(dialog_));
      if (response == kReset) {
        Config config;
        config::ConfigHandler::GetDefaultConfig(&config);
        Show(config);  // Not saved until the user presses OK.
      } else if (response == GTK_RESPONSE_APPLY) {
        Save();
      } else if (response != GTK_RESPONSE_OK || Save()) {
        break;
      }
    }
    gtk_widget_destroy(dialog_);
  }

 private:
  static constexpr int kReset = 1;

  struct Control {
    const Setting* setting;
    GtkWidget* widget;
  };

  GtkWidget* AddPage(GtkWidget* notebook, const char* title,
                     const std::vector<Setting>& settings) {
    GtkWidget* grid = gtk_grid_new();
    gtk_container_set_border_width(GTK_CONTAINER(grid), 16);
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 16);
    int row = 0;
    for (const Setting& setting : settings) {
      GtkWidget* widget;
      if (setting.options.empty()) {
        widget = gtk_check_button_new_with_label(setting.label);
        gtk_grid_attach(GTK_GRID(grid), widget, 0, row, 2, 1);
      } else {
        GtkWidget* label = gtk_label_new(setting.label);
        gtk_label_set_xalign(GTK_LABEL(label), 0);
        gtk_grid_attach(GTK_GRID(grid), label, 0, row, 1, 1);
        widget = gtk_combo_box_text_new();
        for (const Option& option : setting.options) {
          gtk_combo_box_text_append(GTK_COMBO_BOX_TEXT(widget),
                                    std::to_string(option.value).c_str(),
                                    option.label);
        }
        gtk_widget_set_hexpand(widget, TRUE);
        gtk_grid_attach(GTK_GRID(grid), widget, 1, row, 1, 1);
      }
      controls_.push_back({&setting, widget});
      ++row;
    }
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), grid,
                             gtk_label_new(title));
    return grid;
  }

  void AddButton(GtkWidget* grid, const char* label, GCallback callback) {
    GtkWidget* button = gtk_button_new_with_label(label);
    gtk_widget_set_halign(button, GTK_ALIGN_START);
    g_signal_connect(button, "clicked", callback, this);
    gtk_grid_attach_next_to(GTK_GRID(grid), button, nullptr, GTK_POS_BOTTOM, 2,
                            1);
  }

  void Show(const Config& config) {
    for (const Control& control : controls_) {
      const int value = GetValue(config, control.setting->field);
      if (control.setting->options.empty()) {
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(control.widget),
                                     value != 0);
      } else {
        gtk_combo_box_set_active_id(GTK_COMBO_BOX(control.widget),
                                    std::to_string(value).c_str());
      }
    }
  }

  bool Save() {
    Config config = config_;
    for (const Control& control : controls_) {
      if (control.setting->options.empty()) {
        SetValue(control.setting->field,
                 gtk_toggle_button_get_active(
                     GTK_TOGGLE_BUTTON(control.widget)),
                 &config);
        continue;
      }
      const int index = gtk_combo_box_get_active(GTK_COMBO_BOX(control.widget));
      if (index >= 0) {  // Keeps the values that are not in the list.
        SetValue(control.setting->field,
                 control.setting->options[index].value, &config);
      }
    }
    if (config.session_keymap() == Config::CUSTOM &&
        config.custom_keymap_table().empty()) {
      ShowMessage(GTK_WINDOW(dialog_), GTK_MESSAGE_WARNING,
                  "カスタムのキー設定がありません。ほかのキー設定を選んで"
                  "ください。");
      return false;
    }
    if (!client_->CheckVersionOrRestartServer() ||
        !client_->SetConfig(config)) {
      ShowMessage(GTK_WINDOW(dialog_), GTK_MESSAGE_ERROR,
                  "設定を保存できませんでした。");
      return false;
    }
    config_ = config;
    return true;
  }

  static void OnClearHistory(GtkButton* button, gpointer data) {
    auto* self = static_cast<ConfigDialog*>(data);
    GtkWindow* window = GTK_WINDOW(self->dialog_);
    if (!Confirm(window,
                 "学習した内容と予測の履歴をすべて消します。元に戻せません。",
                 "消す")) {
      return;
    }
    const bool connected = self->client_->CheckVersionOrRestartServer();
    const bool history = connected && self->client_->ClearUserHistory();
    const bool prediction = connected && self->client_->ClearUserPrediction();
    if (history && prediction) {
      ShowMessage(window, GTK_MESSAGE_INFO, "学習した内容を消しました。");
    } else {
      ShowMessage(window, GTK_MESSAGE_ERROR,
                  "学習した内容を消せませんでした。");
    }
  }

  static void OnRegisterWord(GtkButton* button, gpointer data) {
    LaunchTool("word_register_dialog");
  }

  static void OnEditDictionary(GtkButton* button, gpointer data) {
    LaunchTool("dictionary_tool");
  }

  std::unique_ptr<client::ClientInterface> client_;
  Config config_;
  GtkWidget* dialog_ = nullptr;
  std::vector<Control> controls_;
};

}  // namespace

void RunConfigDialog() { ConfigDialog().Run(); }

}  // namespace mozc::gtk3
