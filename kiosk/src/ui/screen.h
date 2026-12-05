#pragma once

#include <lvgl.h>

#include "domain/model.h"
#include "ports/view.h"

namespace ui {

// ScreenSink is how taps leave the screen. The view never sees the transport: it
// calls these and the application decides what to publish or close.
struct ScreenSink {
  void* context;
  void (*intent)(void* context, const char* utility, const char* target, const char* verb);
  void (*closeOverlay)(void* context);
};

// Screen owns the widget tree. Rendering (the panel, the draw buffers, the flush)
// belongs to board/display; this file only knows widgets.
class Screen : public ports::View {
 public:
  Screen();

  // A Screen is built before the Runtime that answers its taps, so the sink is
  // bound in setup() rather than at construction.
  void bind(const ScreenSink& sink);

  void begin();

  void apply(const domain::ViewModel& model) override;

 private:
  struct Slot {
    Screen* owner;
    bool used;
    char name[domain::kNameSize];
    domain::ValueKind kind;
    uint32_t revision;
    char target[domain::kTargetSize];
    lv_obj_t* container;
    lv_obj_t* title;
    lv_obj_t* value;
    lv_obj_t* warning;
    lv_obj_t* busy;
  };

  void rebuild(const domain::ViewModel& model);
  void paintTile(Slot& slot, const domain::TileView& tile);
  void paintOverlay(const domain::ViewModel& model);

  // paintStatus replaces the tiles with one message while there are none. A
  // kiosk with no config and a kiosk whose broker is unreachable both draw
  // nothing, and they need different answers from whoever is looking at it.
  void paintStatus(const domain::ViewModel& model);
  void clearStatus();

  static void onTileClicked(lv_event_t* event);
  static void onOverlayCloseClicked(lv_event_t* event);

  ScreenSink sink_;
  lv_obj_t* root_;

  // The status view, created the first time a frame has no tiles and destroyed
  // as soon as config arrives.
  lv_obj_t* status_;
  lv_obj_t* statusTitle_;
  lv_obj_t* statusBody_;
  char statusTitleText_[32];
  char statusBodyText_[domain::kMessageSize];

  Slot slots_[domain::kMaxTiles];
  uint8_t slotCount_;

  lv_obj_t* overlay_;
  lv_obj_t* overlayTitle_;
  lv_obj_t* overlayBody_;
  lv_obj_t* overlayClose_;
};

}  // namespace ui
