#pragma once

#include "ui/views/content.h"

namespace ui {
namespace views {

// WeatherView is read-only: current conditions and the day's range. It has no
// control, so nothing here publishes an intent.
class WeatherView : public Content {
 public:
  WeatherView() = default;

  void build(lv_obj_t* parent) override;
  void paint(const domain::TileView& tile) override;

 private:
  lv_obj_t* value_;
  lv_obj_t* condition_;
  lv_obj_t* range_;
  lv_obj_t* note_;
};

}  // namespace views
}  // namespace ui
