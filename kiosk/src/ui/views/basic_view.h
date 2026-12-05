#pragma once

#include "ui/views/content.h"

namespace ui {
namespace views {

// BasicView draws a utility whose type has no layout of its own. Nothing reaches
// it today, because the config decoder drops an entry it has no row for, and it
// exists so a new ValueKind can land before its view does without a blank screen.
class BasicView : public Content {
 public:
  BasicView() = default;

  void build(lv_obj_t* parent) override;
  void paint(const domain::TileView& tile) override;

 private:
  lv_obj_t* value_;
  lv_obj_t* note_;
};

}  // namespace views
}  // namespace ui
