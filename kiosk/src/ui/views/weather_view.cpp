#include "ui/views/weather_view.h"

#include "ui/format.h"
#include "ui/theme.h"

namespace ui {
namespace views {
namespace {

lv_obj_t* makeLabel(lv_obj_t* parent, lv_color_t color, const lv_font_t* font,
                    lv_coord_t y) {
  lv_obj_t* label = lv_label_create(parent);
  lv_obj_set_style_text_color(label, color, 0);
  lv_obj_set_style_text_font(label, font, 0);
  lv_obj_align(label, LV_ALIGN_TOP_LEFT, 0, y);
  return label;
}

}  // namespace

void WeatherView::build(lv_obj_t* parent) {
  value_ = makeLabel(parent, theme::text(), &lv_font_montserrat_24, 8);
  condition_ = makeLabel(parent, theme::accent(), &lv_font_montserrat_14, 44);
  range_ = makeLabel(parent, theme::muted(), &lv_font_montserrat_14, 66);
  note_ = lv_label_create(parent);
  lv_obj_set_style_text_color(note_, theme::warning(), 0);
  lv_obj_align(note_, LV_ALIGN_BOTTOM_LEFT, 0, 0);
}

void WeatherView::paint(const domain::TileView& tile) {
  char text[48];

  if (tile.value == nullptr || tile.value->kind != domain::ValueKind::weather) {
    lv_label_set_text(value_, "--");
    lv_label_set_text(condition_, "Waiting for a reading");
    lv_label_set_text(range_, "");
  } else {
    // The scale is a build setting, so both calls take the same one and the value
    // and the range cannot end up in different units.
    writeValue(*tile.value, text, sizeof(text), domain::kDefaultUnits);
    lv_label_set_text(value_, text);
    writeCondition(tile.value->weather, text, sizeof(text));
    lv_label_set_text(condition_, text);
    writeRange(tile.value->weather, text, sizeof(text), domain::kDefaultUnits);
    lv_label_set_text(range_, text);
  }

  lv_label_set_text(note_, statusNote(tile.status));
  if (tile.status == domain::Status::current) {
    lv_obj_add_flag(note_, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_clear_flag(note_, LV_OBJ_FLAG_HIDDEN);
  }
}

}  // namespace views
}  // namespace ui
