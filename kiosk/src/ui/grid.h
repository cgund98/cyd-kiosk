#pragma once

#include <lvgl.h>

#include "domain/model.h"

namespace ui {

// Grid is the utilities view: one icon and one label per config entry, in config
// order, scrolled when there are more entries than rows. It publishes nothing. A
// tap is handed to the screen, which opens the view.
class Grid {
 public:
  struct Sink {
    void* context;
    void (*open)(void* context, const char* utility);
  };

  Grid();

  // begin builds the empty page. apply fills it, so a grid exists before config
  // arrives and stays built when the status message covers it.
  void begin(lv_obj_t* parent);
  void bind(const Sink& sink);

  void apply(const domain::ViewModel& model);
  void show(bool visible);

 private:
  struct Cell {
    Grid* owner;
    char name[domain::kNameSize];
    char title[domain::kTitleSize];
    domain::ValueKind kind;
    uint32_t revision;
    lv_obj_t* box;
    lv_obj_t* icon;
    lv_obj_t* label;
    lv_obj_t* warning;
  };

  void rebuild(const domain::ViewModel& model);
  void paintCell(Cell& cell, const domain::TileView& tile);

  static void onCellClicked(lv_event_t* event);

  Sink sink_;
  lv_obj_t* page_;
  Cell cells_[domain::kMaxTiles];
  uint8_t count_;
};

}  // namespace ui
