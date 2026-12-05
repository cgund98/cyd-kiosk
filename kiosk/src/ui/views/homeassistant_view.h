#pragma once

#include "ui/views/content.h"

namespace ui {
namespace views {

// HomeAssistantView is the one utility view with a control: a toggle for the
// entity the value names. The tap goes out as an intent through the screen sink.
class HomeAssistantView : public Content {
 public:
  HomeAssistantView(const char* utility, const ScreenSink& sink);

  void build(lv_obj_t* parent) override;
  void paint(const domain::TileView& tile) override;

 private:
  static void onToggleClicked(lv_event_t* event);

  ScreenSink sink_;
  char utility_[domain::kNameSize];
  char target_[domain::kTargetSize];
  lv_obj_t* entity_;
  lv_obj_t* state_;
  lv_obj_t* toggle_;
  lv_obj_t* note_;
};

}  // namespace views
}  // namespace ui
