#include "ui/views/homeassistant_view.h"

#include "domain/text.h"
#include "ui/format.h"
#include "ui/theme.h"

namespace ui {
namespace views {

HomeAssistantView::HomeAssistantView(const char* utility, const ScreenSink& sink)
    : sink_(sink), entity_(nullptr), state_(nullptr), toggle_(nullptr), note_(nullptr) {
  domain::copyText(utility_, utility);
  target_[0] = '\0';
}

void HomeAssistantView::build(lv_obj_t* parent) {
  entity_ = lv_label_create(parent);
  lv_obj_set_style_text_color(entity_, theme::muted(), 0);
  lv_obj_align(entity_, LV_ALIGN_TOP_LEFT, 0, 4);

  state_ = lv_label_create(parent);
  lv_obj_set_style_text_color(state_, theme::text(), 0);
  lv_obj_set_style_text_font(state_, &lv_font_montserrat_24, 0);
  lv_obj_align(state_, LV_ALIGN_TOP_LEFT, 0, 28);

  // One control, as wide as the body, because a finger on a 2.8" panel misses
  // anything smaller.
  toggle_ = lv_btn_create(parent);
  lv_obj_set_size(toggle_, theme::kScreenWidth - 60, 56);
  lv_obj_align(toggle_, LV_ALIGN_BOTTOM_LEFT, 0, -8);
  lv_obj_set_style_bg_color(toggle_, theme::panel(), 0);
  lv_obj_set_style_shadow_width(toggle_, 0, 0);
  lv_obj_add_event_cb(toggle_, &HomeAssistantView::onToggleClicked, LV_EVENT_CLICKED, this);
  lv_obj_t* label = lv_label_create(toggle_);
  lv_label_set_text(label, "Toggle");
  lv_obj_set_style_text_color(label, theme::text(), 0);
  lv_obj_center(label);

  note_ = lv_label_create(parent);
  lv_obj_set_style_text_color(note_, theme::warning(), 0);
  lv_obj_align(note_, LV_ALIGN_TOP_RIGHT, 0, 4);
}

void HomeAssistantView::paint(const domain::TileView& tile) {
  // The tap addresses the entity the value named, or the utility when it named
  // none, which is the same rule the tile used.
  target_[0] = '\0';
  if (tile.value != nullptr && tile.value->kind == domain::ValueKind::homeassistant) {
    domain::copyText(target_, tile.value->homeassistant.entity);
  }
  if (target_[0] == '\0') {
    domain::copyText(target_, tile.name);
  }
  lv_label_set_text(entity_, target_);

  char text[32];
  if (tile.value == nullptr) {
    lv_label_set_text(state_, "--");
  } else {
    writeValue(*tile.value, text, sizeof(text));
    lv_label_set_text(state_, text);
  }

  if (tile.busy) {
    lv_label_set_text(note_, "Sending...");
    lv_obj_clear_flag(note_, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_label_set_text(note_, statusNote(tile.status));
    if (tile.status == domain::Status::current) {
      lv_obj_add_flag(note_, LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_clear_flag(note_, LV_OBJ_FLAG_HIDDEN);
    }
  }
}

void HomeAssistantView::onToggleClicked(lv_event_t* event) {
  HomeAssistantView* view = static_cast<HomeAssistantView*>(lv_event_get_user_data(event));
  if (view == nullptr || view->sink_.intent == nullptr) {
    return;
  }
  view->sink_.intent(view->sink_.context, view->utility_, view->target_, "toggle");
}

}  // namespace views
}  // namespace ui
