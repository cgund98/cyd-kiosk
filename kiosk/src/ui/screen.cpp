#include "ui/screen.h"

#include "board/display.h"
#include "domain/text.h"
#include "ui/format.h"
#include "ui/theme.h"

namespace ui {
namespace {

// The 2.8" panel is the design target, so layout is an even grid of two columns.
constexpr lv_coord_t kScreenWidth = 320;
constexpr lv_coord_t kScreenHeight = 240;
constexpr int kColumns = 2;

lv_obj_t* makeLabel(lv_obj_t* parent, const char* text, lv_coord_t y, lv_color_t color) {
  lv_obj_t* label = lv_label_create(parent);
  lv_label_set_text(label, text);
  lv_obj_set_style_text_color(label, color, 0);
  lv_obj_align(label, LV_ALIGN_TOP_LEFT, 0, y);
  return label;
}

}  // namespace

Screen::Screen()
    : sink_{nullptr, nullptr, nullptr},
      root_(nullptr),
      status_(nullptr),
      statusTitle_(nullptr),
      statusBody_(nullptr),
      slotCount_(0),
      overlay_(nullptr),
      overlayTitle_(nullptr),
      overlayBody_(nullptr),
      overlayClose_(nullptr) {
  for (uint8_t i = 0; i < domain::kMaxTiles; ++i) {
    slots_[i] = Slot{};
  }
  statusTitleText_[0] = '\0';
  statusBodyText_[0] = '\0';
}

void Screen::bind(const ScreenSink& sink) { sink_ = sink; }

void Screen::begin() {
  root_ = lv_scr_act();
  lv_obj_set_style_bg_color(root_, theme::background(), 0);
  lv_obj_set_style_text_color(root_, theme::text(), 0);
}

void Screen::apply(const domain::ViewModel& model) {
  if (model.count == 0) {
    paintStatus(model);
    paintOverlay(model);
    return;
  }
  clearStatus();

  // A change of tile count, name, or kind means the widget tree no longer matches
  // the store, so it is rebuilt. Everything else is a repaint of the tiles whose
  // revision moved.
  bool structureChanged = model.count != slotCount_;
  for (uint8_t i = 0; !structureChanged && i < model.count; ++i) {
    if (!slots_[i].used || !domain::equalText(slots_[i].name, model.tiles[i].name) ||
        slots_[i].kind != model.tiles[i].kind) {
      structureChanged = true;
    }
  }

  if (structureChanged) {
    rebuild(model);
  } else {
    for (uint8_t i = 0; i < model.count; ++i) {
      if (slots_[i].revision != model.tiles[i].revision) {
        paintTile(slots_[i], model.tiles[i]);
      }
    }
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
      body = "Connected to the broker. No config has arrived, so there are no tiles.";
      break;
    default:
      title = "Starting";
      body = "";
      break;
  }

  if (status_ == nullptr) {
    lv_obj_clean(root_);

    status_ = lv_obj_create(root_);
    lv_obj_remove_style_all(status_);
    lv_obj_set_size(status_, kScreenWidth, kScreenHeight);
    lv_obj_set_pos(status_, 0, 0);
    lv_obj_set_style_bg_color(status_, theme::background(), 0);

    statusTitle_ = lv_label_create(status_);
    lv_obj_set_style_text_color(statusTitle_, theme::warning(), 0);
    lv_obj_set_style_text_font(statusTitle_, &lv_font_montserrat_24, 0);
    lv_obj_align(statusTitle_, LV_ALIGN_CENTER, 0, -28);

    statusBody_ = lv_label_create(status_);
    lv_label_set_long_mode(statusBody_, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(statusBody_, kScreenWidth - 40);
    lv_obj_set_style_text_color(statusBody_, theme::muted(), 0);
    lv_obj_align(statusBody_, LV_ALIGN_CENTER, 0, 16);

    statusTitleText_[0] = '\0';
    statusBodyText_[0] = '\0';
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
}

void Screen::clearStatus() {
  if (status_ == nullptr) {
    return;
  }
  // The status view covers the screen, so the tiles have to be built from scratch
  // once it goes.
  lv_obj_clean(root_);
  status_ = nullptr;
  statusTitle_ = nullptr;
  statusBody_ = nullptr;
  statusTitleText_[0] = '\0';
  statusBodyText_[0] = '\0';
  slotCount_ = 0;
  overlay_ = nullptr;
  overlayTitle_ = nullptr;
  overlayBody_ = nullptr;
  overlayClose_ = nullptr;
}

void Screen::rebuild(const domain::ViewModel& model) {
  lv_obj_clean(root_);
  overlay_ = nullptr;
  overlayTitle_ = nullptr;
  overlayBody_ = nullptr;
  overlayClose_ = nullptr;

  slotCount_ = model.count;
  const int rows = model.count == 0 ? 1 : (model.count + kColumns - 1) / kColumns;
  const lv_coord_t tileWidth =
      (kScreenWidth - theme::kTileGap * (kColumns + 1)) / kColumns;
  const lv_coord_t tileHeight = (kScreenHeight - theme::kTileGap * (rows + 1)) / rows;

  for (uint8_t i = 0; i < model.count; ++i) {
    const domain::TileView& tile = model.tiles[i];
    Slot& slot = slots_[i];
    slot = Slot{};
    slot.owner = this;
    slot.used = true;
    domain::copyText(slot.name, tile.name);
    slot.kind = tile.kind;

    slot.container = lv_obj_create(root_);
    lv_obj_set_size(slot.container, tileWidth, tileHeight);
    const int column = i % kColumns;
    const int row = i / kColumns;
    lv_obj_set_pos(slot.container, theme::kTileGap + column * (tileWidth + theme::kTileGap),
                   theme::kTileGap + row * (tileHeight + theme::kTileGap));
    lv_obj_set_style_bg_color(slot.container, theme::panel(), 0);
    lv_obj_set_style_radius(slot.container, 6, 0);
    lv_obj_set_style_border_width(slot.container, 0, 0);
    lv_obj_set_style_pad_all(slot.container, theme::kTilePadding, 0);

    slot.title = makeLabel(slot.container, tile.title, 0, theme::muted());
    slot.value = makeLabel(slot.container, "--", 22, theme::text());
    lv_obj_set_style_text_font(slot.value, &lv_font_montserrat_24, 0);

    // The warning has a fixed slot, so its appearance cannot push the value
    // sideways.
    slot.warning = makeLabel(slot.container, "", 2, theme::warning());
    lv_obj_align(slot.warning, LV_ALIGN_TOP_RIGHT, 0, 0);

    slot.busy = makeLabel(slot.container, "...", 2, theme::accent());
    lv_obj_align(slot.busy, LV_ALIGN_BOTTOM_RIGHT, 0, 0);

    // Only a kind with controls takes a tap. A read-only tile stays inert.
    if (tile.kind == domain::ValueKind::homeassistant) {
      lv_obj_add_flag(slot.container, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_add_event_cb(slot.container, &Screen::onTileClicked, LV_EVENT_CLICKED, &slot);
    }

    paintTile(slot, tile);
  }

  // The overlay is built last so it sits above the tiles.
  overlay_ = lv_obj_create(root_);
  lv_obj_set_size(overlay_, kScreenWidth - 40, kScreenHeight - 60);
  lv_obj_center(overlay_);
  lv_obj_set_style_bg_color(overlay_, theme::panel(), 0);
  lv_obj_set_style_radius(overlay_, 8, 0);
  lv_obj_set_style_pad_all(overlay_, theme::kTilePadding, 0);
  lv_obj_set_user_data(overlay_, this);
  lv_obj_add_flag(overlay_, LV_OBJ_FLAG_HIDDEN);

  overlayTitle_ = makeLabel(overlay_, "", 0, theme::warning());
  overlayBody_ = lv_label_create(overlay_);
  lv_label_set_long_mode(overlayBody_, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(overlayBody_, kScreenWidth - 40 - theme::kTilePadding * 2);
  lv_obj_align(overlayBody_, LV_ALIGN_TOP_LEFT, 0, 22);
  lv_obj_set_style_text_color(overlayBody_, theme::text(), 0);

  overlayClose_ = lv_btn_create(overlay_);
  lv_obj_align(overlayClose_, LV_ALIGN_BOTTOM_RIGHT, 0, 0);
  lv_obj_add_event_cb(overlayClose_, &Screen::onOverlayCloseClicked, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* closeLabel = lv_label_create(overlayClose_);
  lv_label_set_text(closeLabel, "Close");
  lv_obj_center(closeLabel);
}

void Screen::paintTile(Slot& slot, const domain::TileView& tile) {
  char text[32];
  if (tile.value == nullptr) {
    lv_label_set_text(slot.value, "--");
  } else {
    writeValue(*tile.value, text, sizeof(text));
    lv_label_set_text(slot.value, text);
  }

  lv_label_set_text(slot.warning, warningGlyph(tile.status));
  if (tile.status == domain::Status::current) {
    lv_obj_add_flag(slot.warning, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_clear_flag(slot.warning, LV_OBJ_FLAG_HIDDEN);
  }

  if (tile.busy) {
    lv_obj_clear_flag(slot.busy, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(slot.busy, LV_OBJ_FLAG_HIDDEN);
  }

  // A tap addresses the entity the value named, or the utility when it named none.
  slot.target[0] = '\0';
  if (tile.value != nullptr && tile.value->kind == domain::ValueKind::homeassistant) {
    domain::copyText(slot.target, tile.value->homeassistant.entity);
  }
  if (slot.target[0] == '\0') {
    domain::copyText(slot.target, tile.name);
  }

  slot.revision = tile.revision;
}

void Screen::paintOverlay(const domain::ViewModel& model) {
  if (overlay_ == nullptr) {
    return;
  }
  if (model.overlay == nullptr) {
    lv_obj_add_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
    return;
  }

  lv_label_set_text(overlayTitle_, model.overlay->title);
  lv_label_set_text(overlayBody_, model.overlay->body);
  lv_obj_clear_flag(overlay_, LV_OBJ_FLAG_HIDDEN);
}

void Screen::onTileClicked(lv_event_t* event) {
  Slot* slot = static_cast<Slot*>(lv_event_get_user_data(event));
  if (slot == nullptr || slot->owner == nullptr) {
    return;
  }
  Screen& screen = *slot->owner;
  if (screen.sink_.intent == nullptr) {
    return;
  }
  screen.sink_.intent(screen.sink_.context, slot->name, slot->target, "toggle");
}

void Screen::onOverlayCloseClicked(lv_event_t* event) {
  (void)event;
  // The overlay's own button carries no slot, so find its screen through the
  // screen-sized user data the overlay was created with.
  lv_obj_t* button = lv_event_get_target(event);
  lv_obj_t* overlay = lv_obj_get_parent(button);
  Screen* screen = static_cast<Screen*>(lv_obj_get_user_data(overlay));
  if (screen == nullptr || screen->sink_.closeOverlay == nullptr) {
    return;
  }
  screen->sink_.closeOverlay(screen->sink_.context);
}

}  // namespace ui
