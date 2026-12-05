#include "ui/utility_view.h"

#include "domain/text.h"
#include "ui/icons.h"
#include "ui/theme.h"

namespace ui {

UtilityView::UtilityView()
    : sink_{nullptr, nullptr},
      intents_{nullptr, nullptr, nullptr},
      root_(nullptr),
      title_(nullptr),
      back_(nullptr),
      body_(nullptr),
      content_(nullptr),
      kind_(domain::ValueKind::none),
      revision_(0) {
  name_[0] = '\0';
  titleText_[0] = '\0';
}

UtilityView::~UtilityView() { unmount(); }

void UtilityView::begin(lv_obj_t* parent) {
  root_ = lv_obj_create(parent);
  lv_obj_remove_style_all(root_);
  lv_obj_set_size(root_, theme::kScreenWidth, theme::kScreenHeight);
  lv_obj_set_pos(root_, 0, 0);
  lv_obj_set_style_bg_color(root_, theme::background(), 0);
  lv_obj_set_style_bg_opa(root_, LV_OPA_COVER, 0);
  lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);

  // The title bar is the same for every type, back button included.
  lv_obj_t* bar = lv_obj_create(root_);
  lv_obj_remove_style_all(bar);
  lv_obj_set_size(bar, theme::kScreenWidth, theme::kTopBarHeight);
  lv_obj_set_pos(bar, 0, 0);
  lv_obj_set_style_bg_color(bar, theme::panel(), 0);
  lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);

  title_ = lv_label_create(bar);
  lv_obj_set_style_text_color(title_, theme::text(), 0);
  lv_obj_set_style_text_font(title_, &lv_font_montserrat_24, 0);
  lv_obj_align(title_, LV_ALIGN_LEFT_MID, 10, 0);

  back_ = lv_btn_create(bar);
  lv_obj_set_size(back_, 56, 34);
  lv_obj_align(back_, LV_ALIGN_RIGHT_MID, -6, 0);
  lv_obj_set_style_bg_color(back_, theme::background(), 0);
  lv_obj_set_style_shadow_width(back_, 0, 0);
  lv_obj_add_event_cb(back_, &UtilityView::onBackClicked, LV_EVENT_CLICKED, this);
  lv_obj_t* backLabel = lv_label_create(back_);
  lv_label_set_text(backLabel, backGlyph());
  lv_obj_set_style_text_color(backLabel, theme::accent(), 0);
  lv_obj_set_style_text_font(backLabel, &lv_font_montserrat_24, 0);
  lv_obj_center(backLabel);

  body_ = lv_obj_create(root_);
  lv_obj_remove_style_all(body_);
  lv_obj_set_size(body_, theme::kScreenWidth, theme::kScreenHeight - theme::kTopBarHeight);
  lv_obj_set_pos(body_, 0, theme::kTopBarHeight);
  lv_obj_set_style_pad_all(body_, theme::kTilePadding + 4, 0);
}

void UtilityView::bind(const Sink& sink) { sink_ = sink; }

void UtilityView::bindIntents(const ScreenSink& sink) { intents_ = sink; }

void UtilityView::apply(const domain::TileView& tile) {
  if (root_ == nullptr) {
    return;
  }
  lv_obj_clear_flag(root_, LV_OBJ_FLAG_HIDDEN);

  if (content_ == nullptr || kind_ != tile.kind || !domain::equalText(name_, tile.name)) {
    mount(tile);
  }

  paintTitle(tile.title);

  // A repaint is skipped when nothing the body draws has moved. Setting a label's
  // text invalidates it, and the loop calls this once a tick.
  if (content_ != nullptr && revision_ != tile.revision) {
    content_->paint(tile);
    revision_ = tile.revision;
  }
}

void UtilityView::hide() {
  if (root_ == nullptr || !visible()) {
    return;
  }
  lv_obj_add_flag(root_, LV_OBJ_FLAG_HIDDEN);
  unmount();
}

bool UtilityView::visible() const {
  return root_ != nullptr && !lv_obj_has_flag(root_, LV_OBJ_FLAG_HIDDEN);
}

void UtilityView::mount(const domain::TileView& tile) {
  unmount();
  domain::copyText(name_, tile.name);
  kind_ = tile.kind;
  content_ = views::make(kind_, name_, intents_);
  if (content_ != nullptr) {
    content_->build(body_);
    // A fresh body shows the tile it was built for, whatever its revision is.
    content_->paint(tile);
    revision_ = tile.revision;
  }
}

void UtilityView::unmount() {
  if (content_ != nullptr) {
    delete content_;
    content_ = nullptr;
  }
  if (body_ != nullptr) {
    lv_obj_clean(body_);
  }
  name_[0] = '\0';
  titleText_[0] = '\0';
  kind_ = domain::ValueKind::none;
  revision_ = 0;
}

void UtilityView::paintTitle(const char* title) {
  if (title_ == nullptr || domain::equalText(titleText_, title)) {
    return;
  }
  domain::copyText(titleText_, title);
  lv_label_set_text(title_, titleText_);
}

void UtilityView::onBackClicked(lv_event_t* event) {
  UtilityView* view = static_cast<UtilityView*>(lv_event_get_user_data(event));
  if (view == nullptr || view->sink_.back == nullptr) {
    return;
  }
  view->sink_.back(view->sink_.context);
}

}  // namespace ui
