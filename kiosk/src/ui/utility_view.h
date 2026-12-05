#pragma once

#include <lvgl.h>

#include "domain/model.h"
#include "ui/sink.h"
#include "ui/views/content.h"

namespace ui {

// UtilityView is one utility on the whole screen: a title bar with a back icon
// button in the top-right corner, and the body for its type underneath.
//
// The frame belongs to this class, so no per-type body can forget the way out.
// The body is built when the view opens and destroyed when it closes, which keeps
// one utility's widgets in memory at a time.
class UtilityView {
 public:
  struct Sink {
    void* context;
    void (*back)(void* context);
  };

  UtilityView();
  ~UtilityView();

  UtilityView(const UtilityView&) = delete;
  UtilityView& operator=(const UtilityView&) = delete;

  void begin(lv_obj_t* parent);
  void bind(const Sink& sink);
  void bindIntents(const ScreenSink& sink);

  // apply shows the view on one utility, rebuilding the body when the utility or
  // its type changed, then repaints.
  void apply(const domain::TileView& tile);

  // hide closes the view and releases its body.
  void hide();

  bool visible() const;

 private:
  void mount(const domain::TileView& tile);
  void unmount();
  void paintTitle(const char* title);

  static void onBackClicked(lv_event_t* event);

  Sink sink_;
  ScreenSink intents_;
  lv_obj_t* root_;
  lv_obj_t* title_;
  lv_obj_t* back_;
  lv_obj_t* body_;
  views::Content* content_;
  char name_[domain::kNameSize];
  char titleText_[domain::kTitleSize];
  domain::ValueKind kind_;
  uint32_t revision_;
};

}  // namespace ui
