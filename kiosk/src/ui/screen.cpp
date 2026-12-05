#include "ui/screen.h"

#include "domain/text.h"
#include "ui/theme.h"

namespace ui {
namespace {

const domain::TileView* findTile(const domain::ViewModel& model, const char* name) {
  for (uint8_t i = 0; i < model.count; ++i) {
    if (domain::equalText(model.tiles[i].name, name)) {
      return &model.tiles[i];
    }
  }
  return nullptr;
}

}  // namespace

Screen::Screen()
    : sink_{nullptr, nullptr, nullptr},
      nav_(),
      root_(nullptr),
      status_(nullptr),
      statusTitle_(nullptr),
      statusBody_(nullptr),
      overlay_(nullptr),
      overlayTitle_(nullptr),
      overlayBody_(nullptr),
      overlayClose_(nullptr) {
  statusTitleText_[0] = '\0';
  statusBodyText_[0] = '\0';
  overlayTitleText_[0] = '\0';
  overlayBodyText_[0] = '\0';
}

void Screen::bind(const ScreenSink& sink) {
  sink_ = sink;
  utility_.bindIntents(sink_);
}

void Screen::begin() {
  root_ = lv_scr_act();
  lv_obj_set_style_bg_color(root_, theme::background(), 0);
  lv_obj_set_style_text_color(root_, theme::text(), 0);

  // Creation order is draw order: status at the bottom, then the grid, then the
  // utility view, then the overlay. Only one of the first three is ever shown.
  status_ = lv_obj_create(root_);
  lv_obj_remove_style_all(status_);
  lv_obj_set_size(status_, theme::kScreenWidth, theme::kScreenHeight);
  lv_obj_set_pos(status_, 0, 0);
  lv_obj_set_style_bg_color(status_, theme::background(), 0);
  lv_obj_set_style_bg_opa(status_, LV_OPA_COVER, 0);
  lv_obj_add_flag(status_, LV_OBJ_FLAG_HIDDEN);

  statusTitle_ = lv_label_create(status_);
  lv_obj_set_style_text_color(statusTitle_, theme::warning(), 0);
  lv_obj_set_style_text_font(statusTitle_, &lv_font_montserrat_24, 0);
  lv_obj_align(statusTitle_, LV_ALIGN_CENTER, 0, -28);

  statusBody_ = lv_label_create(status_);
  lv_label_set_long_mode(statusBody_, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(statusBody_, theme::kScreenWidth - 40);
  lv_obj_set_style_text_color(statusBody_, theme::muted(), 0);
  lv_obj_align(statusBody_, LV_ALIGN_CENTER, 0, 16);

  grid_.begin(root_);
  grid_.bind(Grid::Sink{this, &Screen::onOpenRequested});

  utility_.begin(root_);
  utility_.bind(UtilityView::Sink{this, &Screen::onBackRequested});
  utility_.bindIntents(sink_);

  // The overlay is built last so it sits above both levels. It is not a level of
  // its own: closing it returns to whichever view is behind it.
  overlay_ = lv_obj_create(root_);
  lv_obj_set_size(overlay_, theme::kScreenWidth - 40, theme::kScreenHeight - 60);
  lv_obj_center(overlay_);
  lv_obj_set_style_bg_color(overlay_, theme::panel(), 0);
  lv_obj_set_style_radius(overlay_, 8, 0);
  lv_obj_set_style_pad_all(overlay_, theme::kTilePadding, 0);
  lv_obj_set_user_data(overlay_, this);
  lv_obj_add_flag(overlay_, LV_OBJ_FLAG_HIDDEN);

  overlayTitle_ = lv_label_create(overlay_);
  lv_obj_set_style_text_color(overlayTitle_, theme::warning(), 0);
  lv_obj_align(overlayTitle_, LV_ALIGN_TOP_LEFT, 0, 0);

  overlayBody_ = lv_label_create(overlay_);
  lv_label_set_long_mode(overlayBody_, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(overlayBody_, theme::kScreenWidth - 40 - theme::kTilePadding * 2);
  lv_obj_align(overlayBody_, LV_ALIGN_TOP_LEFT, 0, 22);
  lv_obj_set_style_text_color(overlayBody_, theme::text(), 0);

  overlayClose_ = lv_btn_create(overlay_);
  lv_obj_align(overlayClose_, LV_ALIGN_BOTTOM_RIGHT, 0, 0);
  lv_obj_add_event_cb(overlayClose_, &Screen::onOverlayCloseClicked, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* closeLabel = lv_label_create(overlayClose_);
  lv_label_set_text(closeLabel, "Close");
  lv_obj_center(closeLabel);
}

void Screen::apply(const domain::ViewModel& model) {
  if (root_ == nullptr) {
    return;
  }

  // A body built on the previous frame carries the previous sink, so it is
  // refreshed here rather than only in bind().
  utility_.bindIntents(sink_);

  if (model.count == 0) {
    // No config, so there is nothing to be inside of. The next config lands on the
    // grid rather than reopening whatever was showing before the config emptied.
    nav_.back();
    grid_.show(false);
    utility_.hide();
    paintStatus(model);
    paintOverlay(model);
    return;
  }

  if (!lv_obj_has_flag(status_, LV_OBJ_FLAG_HIDDEN)) {
    lv_obj_add_flag(status_, LV_OBJ_FLAG_HIDDEN);
  }

  grid_.apply(model);

  // Config can drop the open utility between two frames. Its record is gone, so
  // the view would be a blank screen with a back button, and the grid is the
  // better answer.
  const char* names[domain::kMaxTiles];
  for (uint8_t i = 0; i < model.count; ++i) {
    names[i] = model.tiles[i].name;
  }
  nav_.configChanged(names, model.count);

  if (nav_.level() == Level::utility) {
    const domain::TileView* tile = findTile(model, nav_.utility());
    if (tile != nullptr) {
      utility_.apply(*tile);
    } else {
      nav_.back();
    }
  }

  grid_.show(nav_.level() == Level::grid);
  if (nav_.level() == Level::grid) {
    utility_.hide();
  }

  paintOverlay(model);
}

void Screen::paintStatus(const domain::ViewModel& model) {
  const char* title = nullptr;
  const char* body = nullptr;

  switch (model.link) {
    case domain::Link::offline:
      title = "Starting";
      body = "Bringing up the panel and the network.";
      break;
    case domain::Link::noNetwork:
      title = "No Wi-Fi";
      body = "This board has no network. Check the Wi-Fi credentials saved on the device.";
      break;
    case domain::Link::noBroker:
      title = "Broker unreachable";
      body = "Wi-Fi is up but the broker did not answer. Check broker_host in platformio.ini.";
      break;
    case domain::Link::ready:
      title = "Waiting for the hub";
      body = "Connected to the broker. No config has arrived, so there are no utilities.";
      break;
    default:
      title = "Starting";
      body = "";
      break;
  }

  // Only rewrite text when it changed, so a frame that says the same thing costs
  // no relayout.
  if (!domain::equalText(statusTitleText_, title)) {
    domain::copyText(statusTitleText_, title);
    lv_label_set_text(statusTitle_, statusTitleText_);
  }
  if (!domain::equalText(statusBodyText_, body)) {
    domain::copyText(statusBodyText_, body);
    lv_label_set_text(statusBody_, statusBodyText_);
  }

  if (lv_obj_has_flag(status_, LV_OBJ_FLAG_HIDDEN)) {
    lv_obj_clear_flag(status_, LV_OBJ_FLAG_HIDDEN);
  }
}

void Screen::paintOverlay(const domain::ViewModel& model) {
  if (overlay_ == nullptr) {
    return;
  }
  if (model.overlay == nullptr) {
    if (!lv_obj_has_flag(overlay_, LV_OBJ_FLAG_HIDDEN)) {
      lv_obj_add_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
    }
    return;
  }

  // Setting a label's text invalidates it, so the same overlay across many frames
  // costs nothing.
  if (!domain::equalText(overlayTitleText_, model.overlay->title)) {
    domain::copyText(overlayTitleText_, model.overlay->title);
    lv_label_set_text(overlayTitle_, overlayTitleText_);
  }
  if (!domain::equalText(overlayBodyText_, model.overlay->body)) {
    domain::copyText(overlayBodyText_, model.overlay->body);
    lv_label_set_text(overlayBody_, overlayBodyText_);
  }
  if (lv_obj_has_flag(overlay_, LV_OBJ_FLAG_HIDDEN)) {
    lv_obj_clear_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
  }
}

void Screen::onOpenRequested(void* context, const char* utility) {
  if (context == nullptr) {
    return;
  }
  // Only a grid cell calls this, and only config entries become cells, so a name
  // that is not in the store cannot arrive here.
  static_cast<Screen*>(context)->nav_.open(utility);
}

void Screen::onBackRequested(void* context) {
  if (context == nullptr) {
    return;
  }
  static_cast<Screen*>(context)->nav_.back();
}

void Screen::onOverlayCloseClicked(lv_event_t* event) {
  (void)event;
  // The overlay's own button carries no screen, so the screen is found through the
  // user data the overlay was created with.
  lv_obj_t* button = lv_event_get_target(event);
  lv_obj_t* overlay = lv_obj_get_parent(button);
  Screen* screen = static_cast<Screen*>(lv_obj_get_user_data(overlay));
  if (screen == nullptr || screen->sink_.closeOverlay == nullptr) {
    return;
  }
  screen->sink_.closeOverlay(screen->sink_.context);
}

}  // namespace ui
