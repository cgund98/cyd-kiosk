#pragma once

#include <lvgl.h>

#include "domain/model.h"
#include "ui/sink.h"

namespace ui {
namespace views {

// Content is the part of a utility view under the title bar. There is one class
// per ValueKind, so a new utility adds a file here and a line in make().
class Content {
 public:
  virtual ~Content() = default;

  // build creates the widgets under parent, which is empty when this is called.
  virtual void build(lv_obj_t* parent) = 0;

  // paint updates them. It runs once on build and again whenever the tile's
  // revision moves.
  virtual void paint(const domain::TileView& tile) = 0;
};

// make returns the body for one utility. The caller owns the result and destroys
// it when the view closes.
Content* make(domain::ValueKind kind, const char* utility, const ScreenSink& sink);

}  // namespace views
}  // namespace ui
