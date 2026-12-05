#pragma once

#include <lvgl.h>

#include "domain/model.h"
#include "ports/view.h"
#include "ui/grid.h"
#include "ui/nav.h"
#include "ui/sink.h"
#include "ui/utility_view.h"

namespace ui {

// Screen is the whole interface: a utilities grid at the root, one utility view
// above it, an overlay over either, and a status message instead of the grid while
// there is no config.
//
// Which of the two levels shows is the only state it keeps for itself, and ui/nav.h
// holds it. Nothing here publishes: a tap either opens a view, closes one, or goes
// out as an intent through the sink.
class Screen : public ports::View {
 public:
  Screen();

  // A Screen is built before the Runtime that answers its taps, so the sink is
  // bound in setup() rather than at construction.
  void bind(const ScreenSink& sink);

  void begin();

  void apply(const domain::ViewModel& model) override;

 private:
  // paintStatus replaces both levels with one message while there is no config. A
  // kiosk with no config and a kiosk whose broker is unreachable both draw
  // nothing, and they need different answers from whoever is looking at it.
  void paintStatus(const domain::ViewModel& model);
  void paintOverlay(const domain::ViewModel& model);

  static void onOverlayCloseClicked(lv_event_t* event);
  static void onOpenRequested(void* context, const char* utility);
  static void onBackRequested(void* context);

  ScreenSink sink_;
  Nav nav_;

  lv_obj_t* root_;

  lv_obj_t* status_;
  lv_obj_t* statusTitle_;
  lv_obj_t* statusBody_;
  char statusTitleText_[32];
  char statusBodyText_[domain::kMessageSize];

  Grid grid_;
  UtilityView utility_;

  lv_obj_t* overlay_;
  lv_obj_t* overlayTitle_;
  lv_obj_t* overlayBody_;
  lv_obj_t* overlayClose_;
  char overlayTitleText_[domain::kTitleSize];
  char overlayBodyText_[domain::kMessageSize];
};

}  // namespace ui
