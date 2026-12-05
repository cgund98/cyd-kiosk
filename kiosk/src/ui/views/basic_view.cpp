#include "ui/views/basic_view.h"

#include "ui/format.h"
#include "ui/theme.h"

namespace ui {
namespace views {

void BasicView::build(lv_obj_t* parent) {
  value_ = lv_label_create(parent);
  lv_obj_set_style_text_color(value_, theme::text(), 0);
  lv_obj_set_style_text_font(value_, &lv_font_montserrat_24, 0);
  lv_obj_align(value_, LV_ALIGN_TOP_LEFT, 0, 8);

  note_ = lv_label_create(parent);
  lv_label_set_long_mode(note_, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(note_, theme::kScreenWidth - 40);
  lv_obj_set_style_text_color(note_, theme::muted(), 0);
  lv_obj_align(note_, LV_ALIGN_TOP_LEFT, 0, 44);
  lv_label_set_text(note_, "This kiosk has no layout for this utility yet.");
}

void BasicView::paint(const domain::TileView& tile) {
  char text[32];
  if (tile.value == nullptr) {
    lv_label_set_text(value_, "--");
    return;
  }
  writeValue(*tile.value, text, sizeof(text));
  lv_label_set_text(value_, text);
}

}  // namespace views
}  // namespace ui
